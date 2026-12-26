package bael.video;

import haxe.io.Bytes;
import sys.thread.Lock;
import sys.thread.Mutex;
import sys.thread.Thread;
import bael.audio.PcmStreamSink;
import bael.video.native.NativeMedia;

/**
	Opens, decodes, and presents one video file.
**/
class VideoPlayer {
	static inline var AUDIO_TARGET_FRAMES = 12000;
	static inline var AUDIO_MAX_PULL_FRAMES = 4096;

	/**
		True while playback is running.
	**/
	public var isPlaying(default, null) = false;

	/**
		True after `pause()` is called on an open file.
	**/
	public var isPaused(default, null) = false;

	/**
		Duration in seconds, or zero before `open()`.
	**/
	public var duration(default, null) = 0.0;

	/**
		Current playback position in seconds.
	**/
	public var time(default, null) = 0.0;

	public var width(default, null) = 0;
	public var height(default, null) = 0;
	public var ready(default, null) = false;
	public var frameVersion(default, null) = 0;
	public var frameTime(default, null) = 0.0;

	/** Called once metadata and playback state are available. **/
	public var onReady:Void->Void;

	/** Frame planes are borrowed for the duration of this callback. **/
	public var onFrame:VideoFrame->Void;

	/** Reports playback errors on the application thread. Throws when unset. **/
	public var onError:String->Void;

	/**
		Decoded frames skipped because playback had already passed them.
	**/
	public var droppedFrames(default, null) = 0;

	/**
		Frames delivered for presentation.
	**/
	public var presentedFrames(default, null) = 0;

	/**
		Average time spent in native decode calls, in milliseconds.
	**/
	public var averageDecodeTimeMs(default, null) = 0.0;

	/**
		Average time spent in the frame callback, in milliseconds.
	**/
	public var averageUploadTimeMs(default, null) = 0.0;

	/**
		Current native video frame queue size.
	**/
	public var currentVideoQueueSize(default, null) = 0;

	/**
		True when the native decoder initialized a hardware device.
	**/
	public var hardwareDecodeActive(default, null) = false;

	/**
		Actual hardware backend accepted by FFmpeg, or `Software`.
	**/
	public var actualDecodeBackend(default, null) = "Software";

	/**
		Called when playback starts or resumes.
	**/
	public var onStart:Void->Void;

	/**
		Called once when playback reaches the end without looping.
	**/
	public var onFinish:Void->Void;

	var options:VideoPlayerOptions;
	var handle:NativeHandle;
	var info:VideoInfo;
	var audioSink:PcmStreamSink;
	var pixelFormat:VideoPixelFormat = RGBA;
	var generation = 0;
	var decodeError:String;
	var pendingAudioChunk:NativeAudioChunk;
	var clock = new MediaClock();
	var loop = false;
	var volume = 1.0;
	var playbackBaseTime = 0.0;
	var pendingFrame:QueuedVideoFrame;
	var timeCallbacks:Array<VideoTimeCallback> = [];
	var finished = false;
	var copiedBytesWindow = 0.0;
	var copiedBytesWindowStart = haxe.Timer.stamp();
	var copiedBytesPerSecond = 0.0;
	var hasCopiedBytesRate = false;
	var audioDriftMs = 0.0;
	var nativeMutex = new Mutex();
	var decodeWake = new Lock();
	var decodeStopped:Lock;
	var decodeThread:Thread;
	var stopDecodeThread = false;
	var prebuffering = false;
	var notifyAfterPrebuffer = false;
	var audioBufferedForDecode = 0;
	var pendingAudioBytes:Bytes;
	var pendingAudioFrames = 0;

	/**
		Creates a player. Use `open()` before playback.
	**/
	public function new(?options:VideoPlayerOptions) {
		this.options = options == null ? {} : options;
		loop = this.options.loop == true;
		if (this.options.volume != null)
			volume = Math.max(0, Math.min(1, this.options.volume));
	}

	/** Opens a filesystem path. **/
	public function open(path:String):Void {
		close();
		openHandle(path, NativeMedia.open(path, decodeMode(), allowHardwareFallback(), preferNativePixelFormat()));
	}

	/** Opens an in-memory media file. **/
	public function openBytes(bytes:Bytes, ?mime:String):Void {
		close();
		openHandle("memory", NativeMedia.openBytes("memory", bytes, decodeMode(), allowHardwareFallback(), preferNativePixelFormat()));
	}

	/**
		Opens a seekable resource. The callback receives borrowed writable bytes,
		a source offset and a requested length, and returns bytes read (zero at EOF,
		negative on failure). Do not retain the bytes. The decoder may call the
		reader from a worker thread.
	**/
	public function openReader(read:(Bytes, Int, Int)->Int, size:Int, ?mime:String):Void {
		close();
		openHandle("resource", NativeMedia.openReader(read, size, decodeMode(), allowHardwareFallback(), preferNativePixelFormat()));
	}

	function openHandle(path:String, nativeHandle:NativeHandle):Void {
		handle = nativeHandle;
		if (handle == null) {
			fail(NativeMedia.lastError());
			return;
		}

		info = {
			path: path,
			duration: NativeMedia.duration(handle),
			width: NativeMedia.width(handle),
			height: NativeMedia.height(handle),
			fps: NativeMedia.fps(handle),
			videoCodec: NativeMedia.videoCodec(handle),
			audioCodec: NativeMedia.hasAudio(handle) ? NativeMedia.audioCodec(handle) : null,
			hasAudio: NativeMedia.hasAudio(handle),
			sampleRate: NativeMedia.sampleRate(handle),
			channels: NativeMedia.channels(handle)
		};
		duration = info.duration;
		width = info.width;
		height = info.height;

		if (info.hasAudio && options.audio != false) {
			try {
				audioSink = new PcmStreamSink(targetAudioBufferFrames() + AUDIO_MAX_PULL_FRAMES);
				audioSink.start(info.sampleRate, info.channels);
				audioSink.setVolume(volume);
				pauseAudio(true);
			} catch (error) {
				close();
				fail(Std.string(error));
				return;
			}
		}
		clock.reset();
		playbackBaseTime = 0;
		resetTimeCallbacks(0);
		finished = false;
		isPaused = options.startPaused == true;
		ready = true;
		NativeMedia.pause(handle, true);
		startDecodeThread();

		final opened = generation;
		if (onReady != null)
			onReady();

		if (generation == opened && !isPlaying && !isPaused)
			play();
	}

	/**
		Starts or resumes playback.
	**/
	public function play():Void {
		if (handle == null) {
			fail("No media file is open");
			return;
		}
		if (isPlaying)
			return;
		if (finished) {
			seek(0);
			if (finished || handle == null)
				return;
		}
		lockNative();
		NativeMedia.play(handle);
		unlockNative();
		isPlaying = true;
		isPaused = false;
		prebuffering = prebufferSeconds() > 0 && time == 0;
		notifyAfterPrebuffer = true;
		if (prebuffering)
			pauseAudio(true);
		else
			startPlaybackClock(true);
		if (decodeThread != null)
			decodeWake.release();
	}

	/**
		Pauses playback without closing the file.
	**/
	public function pause():Void {
		if (handle == null) {
			fail("No media file is open");
			return;
		}
		lockNative();
		NativeMedia.pause(handle, true);
		unlockNative();
		pauseAudio(true);
		if (isPlaying && !prebuffering)
			time = Math.max(time, audioSink == null ? clock.getTime() : playbackBaseTime + audioSink.getPlayedFrames() / info.sampleRate);
		clock.pause();
		isPlaying = false;
		isPaused = true;
	}

	/**
		Stops playback and seeks to the start.
	**/
	public function stop():Void {
		if (handle == null)
			return;
		generation++;
		releasePendingFrame();
		lockNative();
		NativeMedia.stop(handle);
		audioBufferedForDecode = 0;
		decodeError = null;
		unlockNative();
		pauseAudio(true);
		if (audioSink != null)
			audioSink.flush();
		clearPendingAudio();
		clock.reset();
		playbackBaseTime = 0;
		time = 0;
		isPlaying = false;
		isPaused = false;
		finished = false;
		prebuffering = false;
		resetTimeCallbacks(0);
	}

	/**
		Closes the current file and releases decoder state. The player can be
		reused by calling `open()` again.
	**/
	public function close():Void {
		generation++;
		if (decodeThread != null)
			NativeMedia.cancel(handle);
		stopDecodeWorker();
		releasePendingFrame();
		clearPendingAudio();
		if (handle != null) {
			NativeMedia.close(handle);
			handle = null;
		}
		if (audioSink != null) {
			audioSink.stop();
			audioSink = null;
		}
		clock.reset();
		playbackBaseTime = 0;
		info = null;
		ready = false;
		width = height = 0;
		frameVersion = 0;
		frameTime = 0;
		pixelFormat = RGBA;
		decodeError = null;
		isPlaying = false;
		isPaused = false;
		time = 0;
		duration = 0;
		droppedFrames = 0;
		presentedFrames = 0;
		averageDecodeTimeMs = 0;
		averageUploadTimeMs = 0;
		currentVideoQueueSize = 0;
		hardwareDecodeActive = false;
		actualDecodeBackend = "Software";
		resetStatsWindow();
		prebuffering = false;
		audioBufferedForDecode = 0;
		finished = false;
		resetTimeCallbacks(0);
	}

	/**
		Closes playback and releases callback references.
	**/
	public function dispose():Void {
		close();
		onFrame = null;
		onReady = null;
		onStart = null;
		onFinish = null;
		onError = null;
		timeCallbacks = [];
	}

	/**
		Seeks to `seconds`, clamped to the media duration.
	**/
	public function seek(seconds:Float):Void {
		if (handle == null) {
			fail("No media file is open");
			return;
		}
		final wasPlaying = isPlaying;
		final target = duration > 0 ? Math.max(0, Math.min(duration, seconds)) : Math.max(0, seconds);
		generation++;
		releasePendingFrame();
		lockNative();
		if (!NativeMedia.seek(handle, target)) {
			unlockNative();
			fail(NativeMedia.decoderError(handle));
			return;
		}
		audioBufferedForDecode = 0;
		decodeError = null;
		unlockNative();
		pauseAudio(true);
		if (audioSink != null)
			audioSink.flush();
		clearPendingAudio();
		playbackBaseTime = target;
		clock.seek(target);
		time = target;
		finished = false;
		resetTimeCallbacks(target);
		if (wasPlaying) {
			prebuffering = prebufferSeconds() > 0;
			notifyAfterPrebuffer = false;
			if (prebuffering) {
				clock.pause();
				pauseAudio(true);
			} else
				startPlaybackClock();
			if (decodeThread != null)
				decodeWake.release();
		} else
			pauseAudio(true);
	}

	/**
		Decodes queued work and presents the frame for the current clock time.
	**/
	public function update(dt:Float):Void {
		if (handle == null || !isPlaying)
			return;

		final updated = generation;
		pullAudio();
		lockNative();
		audioBufferedForDecode = bufferedAudio() + pendingAudioFrames;
		unlockNative();

		if (!threadedDecode()) {
			for (_ in 0...8) {
				final videoFull = NativeMedia.videoQueueSize(handle) >= maxQueuedVideoFrames();
				final audioFull = audioSink == null || NativeMedia.audioQueueFrames(handle) + audioBufferedForDecode >= targetAudioBufferFrames();
				if (videoFull && audioFull)
					break;

				final decodeStart = haxe.Timer.stamp();
				final result = NativeMedia.decode(handle);
				averageDecodeTimeMs = smoothAverage(averageDecodeTimeMs, (haxe.Timer.stamp() - decodeStart) * 1000);

				if (result < 0)
					decodeError = NativeMedia.decoderError(handle);
				if (result <= 0)
					break;
			}
			pullAudio();
		}

		lockNative();
		currentVideoQueueSize = NativeMedia.videoQueueSize(handle);
		final currentAudioQueueFrames = NativeMedia.audioQueueFrames(handle);
		final decoderEof = NativeMedia.eof(handle);
		final error = decodeError;
		hardwareDecodeActive = NativeMedia.hardwareDecodeActive(handle);
		final hardwareBackend = NativeMedia.hardwareDecodeBackend(handle);
		unlockNative();
		actualDecodeBackend = hardwareBackend.length == 0 ? "Software" : hardwareBackend;
		if (error != null) {
			close();
			fail(error.length == 0 ? "Video decoding failed" : error);
			return;
		}

		if (prebuffering) {
			final targetVideoFrames = Math.min(maxQueuedVideoFrames(), Math.ceil(prebufferSeconds() * info.fps));
			final audioReady = audioSink == null || bufferedAudio() >= Math.min(targetAudioBufferFrames(), Math.ceil(prebufferSeconds() * info.sampleRate));
			if (!decoderEof && (currentVideoQueueSize < targetVideoFrames || !audioReady))
				return;
			prebuffering = false;
			startPlaybackClock(notifyAfterPrebuffer);
			if (generation != updated || !isPlaying)
				return;
		}

		final clockTime = clock.getTime();
		if (audioSink != null) {
			time = playbackBaseTime + audioSink.getPlayedFrames() / info.sampleRate;
			audioDriftMs = (time - clockTime) * 1000;
			if (decoderEof && currentAudioQueueFrames == 0 && pendingAudioFrames == 0 && bufferedAudio() == 0)
				time = Math.max(time, clockTime);
		} else {
			time = clockTime;
			audioDriftMs = 0;
		}
		dispatchTimeCallbacks(time);
		if (generation != updated || !isPlaying)
			return;

		presentFrame(time);
		if (generation != updated || !isPlaying)
			return;

		final playbackDrained = decoderEof
			&& currentVideoQueueSize == 0
			&& pendingFrame == null
			&& currentAudioQueueFrames == 0
			&& pendingAudioFrames == 0
			&& bufferedAudio() == 0;
		if (playbackDrained && (duration <= 0 || time >= duration)) {
			if (loop)
				seek(0);
			else
				finish();
		}
	}

	/**
		Runs `callback` once when playback reaches `seconds`.
	**/
	public function onTime(seconds:Float, callback:Void->Void):Void {
		timeCallbacks.push({
			time: Math.max(0, seconds),
			callback: callback,
			fired: false
		});
	}

	/**
		Enables or disables end-of-stream looping.
	**/
	public function setLoop(loop:Bool):Void {
		this.loop = loop;
	}

	/**
		Sets output volume in the `0...1` range.
	**/
	public function setVolume(volume:Float):Void {
		this.volume = Math.max(0, Math.min(1, volume));
		if (audioSink != null)
			audioSink.setVolume(this.volume);
	}

	/**
		Returns metadata for the open file, or null before `open()`.
	**/
	public function getInfo():VideoInfo {
		return info;
	}

	/**
		Returns a snapshot of current playback and performance statistics.
	**/
	public function getStats():VideoStats {
		return {
			decodeModeRequested: decodeMode(),
			actualDecodeBackend: actualDecodeBackend,
			hardwareDecodeActive: hardwareDecodeActive,
			pixelFormat: pixelFormat,
			decodeMs: averageDecodeTimeMs,
			uploadMs: averageUploadTimeMs,
			droppedFrames: droppedFrames,
			presentedFrames: presentedFrames,
			videoQueueSize: currentVideoQueueSize,
			audioBufferedFrames: bufferedAudio(),
			copiedBytesPerSecond: currentCopiedBytesRate(),
			audioDriftMs: audioDriftMs
		};
	}

	private function presentFrame(clockTime:Float):Void {
		var selected:QueuedVideoFrame = null;
		if (pendingFrame != null) {
			if (pendingFrame.frame.pts > clockTime + 0.025)
				return;
			selected = pendingFrame;
			pendingFrame = null;
		}

		while (true) {
			lockNative();
			final nativeFrame = NativeMedia.getVideoFrame(handle);
			if (nativeFrame == null) {
				unlockNative();
				break;
			}

			final queuedFrame = readFrame(nativeFrame);
			unlockNative();
			if (queuedFrame.frame.pts <= clockTime + 0.025) {
				if (selected != null) {
					lockNative();
					NativeMedia.releaseVideoFrame(handle, selected.nativeFrame);
					unlockNative();
					droppedFrames++;
				}
				selected = queuedFrame;
			} else {
				pendingFrame = queuedFrame;
				break;
			}
		}

		if (selected != null) {
			final callbackStart = haxe.Timer.stamp();
			final presented = generation;
			width = selected.frame.width;
			height = selected.frame.height;
			pixelFormat = selected.frame.format;
			frameTime = selected.frame.pts;
			frameVersion++;
			presentedFrames++;

			try {
				if (onFrame != null)
					onFrame(selected.frame);
			} catch (error) {
				NativeMedia.releaseVideoFrame(null, selected.nativeFrame);
				throw error;
			}

			NativeMedia.releaseVideoFrame(null, selected.nativeFrame);
			if (generation == presented)
				averageUploadTimeMs = smoothAverage(averageUploadTimeMs, (haxe.Timer.stamp() - callbackStart) * 1000);
		}
	}

	private function smoothAverage(current:Float, sample:Float):Float {
		return current == 0 ? sample : current * 0.9 + sample * 0.1;
	}

	private function finish():Void {
		if (finished)
			return;
		finished = true;
		isPlaying = false;
		isPaused = false;
		if (duration > 0)
			time = duration;
		lockNative();
		NativeMedia.pause(handle, true);
		unlockNative();
		pauseAudio(true);
		clock.pause();
		if (onFinish != null)
			onFinish();
	}

	private function dispatchTimeCallbacks(time:Float):Void {
		final updated = generation;
		for (item in timeCallbacks) {
			if (!item.fired && time >= item.time) {
				item.fired = true;
				item.callback();
				if (generation != updated || !isPlaying)
					return;
			}
		}
	}

	private function resetTimeCallbacks(time:Float):Void {
		for (item in timeCallbacks)
			item.fired = item.time < time;
	}

	private function readFrame(frame:NativeFrame):QueuedVideoFrame {
		final format = NativeMedia.frameFormat(frame);
		return {
			nativeFrame: frame,
			frame: {
				pts: NativeMedia.framePts(frame),
				width: NativeMedia.frameWidth(frame),
				height: NativeMedia.frameHeight(frame),
				format: format,
				colorSpace: NativeMedia.frameColorSpace(frame),
				colorRange: NativeMedia.frameColorRange(frame),
				planeCount: NativeMedia.framePlaneCount(frame),
				y: NativeMedia.framePlane(frame, 0),
				u: format == YUV420P ? NativeMedia.framePlane(frame, 1) : null,
				v: format == YUV420P ? NativeMedia.framePlane(frame, 2) : null,
				uv: format == NV12 || format == P010 ? NativeMedia.framePlane(frame, 1) : null,
				yStride: NativeMedia.frameStride(frame, 0),
				uStride: NativeMedia.frameStride(frame, 1),
				vStride: NativeMedia.frameStride(frame, 2),
				uvStride: NativeMedia.frameStride(frame, 1),
				planeWidths: [
					for (i in 0...NativeMedia.framePlaneCount(frame))
						NativeMedia.framePlaneWidth(frame, i)
				],
				planeHeights: [
					for (i in 0...NativeMedia.framePlaneCount(frame))
						NativeMedia.framePlaneHeight(frame, i)
				]
			}
		};
	}

	private function releasePendingFrame():Void {
		if (pendingFrame == null)
			return;
		lockNative();
		NativeMedia.releaseVideoFrame(handle, pendingFrame.nativeFrame);
		unlockNative();
		pendingFrame = null;
	}

	private function writePendingAudio():Bool {
		final acceptedFrames = audioSink.writeFloat32Interleaved(pendingAudioBytes, pendingAudioFrames);
		if (acceptedFrames <= 0)
			return false;
		if (acceptedFrames >= pendingAudioFrames) {
			clearPendingAudio();
			return true;
		}

		final byteOffset = acceptedFrames * info.channels * 4;
		pendingAudioBytes = pendingAudioBytes.sub(byteOffset, pendingAudioBytes.length - byteOffset);
		copiedBytesWindow += pendingAudioBytes.length;
		pendingAudioFrames -= acceptedFrames;
		return true;
	}

	private function clearPendingAudio():Void {
		if (pendingAudioChunk != null) {
			NativeMedia.releaseAudioSamples(null, pendingAudioChunk);
			pendingAudioChunk = null;
		}
		pendingAudioBytes = null;
		pendingAudioFrames = 0;
	}

	private function startDecodeThread():Void {
		if (!threadedDecode())
			return;
		stopDecodeThread = false;
		decodeStopped = new Lock();

		final hasAudio = audioSink != null;
		final videoTarget = maxQueuedVideoFrames();
		final audioTarget = targetAudioBufferFrames();
		decodeThread = Thread.create(() -> {
			while (true) {
				nativeMutex.acquire();
				if (stopDecodeThread) {
					nativeMutex.release();
					break;
				}
				if (decodeError != null) {
					nativeMutex.release();
					decodeWake.wait(.01);
					continue;
				}
				final videoFull = NativeMedia.videoQueueSize(handle) >= videoTarget;
				final audioFull = !hasAudio || NativeMedia.audioQueueFrames(handle) + audioBufferedForDecode >= audioTarget;
				if (videoFull && audioFull) {
					nativeMutex.release();
					decodeWake.wait(.005);
					continue;
				}
				final decodeStart = haxe.Timer.stamp();
				final result = NativeMedia.decode(handle);
				averageDecodeTimeMs = smoothAverage(averageDecodeTimeMs, (haxe.Timer.stamp() - decodeStart) * 1000);
				if (result < 0)
					decodeError = NativeMedia.decoderError(handle);
				nativeMutex.release();
				if (result <= 0)
					decodeWake.wait(.01);
			}
			decodeStopped.release();
		});
	}

	private function stopDecodeWorker():Void {
		if (decodeThread == null)
			return;
		nativeMutex.acquire();
		stopDecodeThread = true;
		nativeMutex.release();
		decodeWake.release();
		decodeStopped.wait();
		decodeThread = null;
		decodeStopped = null;
	}

	private function startPlaybackClock(notify = false):Void {
		pauseAudio(false);
		clock.start(time);
		if (notify && onStart != null)
			onStart();
	}

	private inline function lockNative():Void {
		if (decodeThread != null)
			nativeMutex.acquire();
	}

	private inline function unlockNative():Void {
		if (decodeThread != null)
			nativeMutex.release();
	}

	private function currentCopiedBytesRate():Float {
		final now = haxe.Timer.stamp();
		final elapsed = now - copiedBytesWindowStart;
		if (elapsed >= 1) {
			copiedBytesPerSecond = copiedBytesWindow / elapsed;
			copiedBytesWindow = 0;
			copiedBytesWindowStart = now;
			hasCopiedBytesRate = true;
		}
		return hasCopiedBytesRate || elapsed <= 0 ? copiedBytesPerSecond : copiedBytesWindow / elapsed;
	}

	private function resetStatsWindow():Void {
		copiedBytesWindow = 0;
		copiedBytesWindowStart = haxe.Timer.stamp();
		copiedBytesPerSecond = 0;
		hasCopiedBytesRate = false;
		audioDriftMs = 0;
	}

	private function decodeMode():VideoDecodeMode {
		return options.videoDecodeMode ?? Software;
	}

	private function allowHardwareFallback():Bool {
		return options.allowHardwareFallback ?? true;
	}

	private function preferNativePixelFormat():Bool {
		return options.preferNativePixelFormat ?? true;
	}

	private function threadedDecode():Bool {
		return options.threadedDecode ?? false;
	}

	private function maxQueuedVideoFrames():Int {
		return Std.int(Math.max(1, options.maxQueuedVideoFrames ?? 6));
	}

	private function targetAudioBufferFrames():Int {
		return Std.int(Math.max(Math.ceil(info == null ? 0 : prebufferSeconds() * info.sampleRate), Math.max(1, options.targetAudioBufferFrames ?? AUDIO_TARGET_FRAMES)));
	}

	private function prebufferSeconds():Float {
		return Math.max(0, options.prebufferSeconds ?? 0);
	}

	function fail(message:String):Void {
		if (onError != null)
			onError(message);
		else
			throw message;
	}

	inline function pauseAudio(paused:Bool):Void {
		if (audioSink != null)
			audioSink.pause(paused);
	}

	inline function bufferedAudio():Int {
		return audioSink == null ? 0 : audioSink.getBufferedFrames();
	}

	function pullAudio():Void {
		while (audioSink == null || bufferedAudio() < targetAudioBufferFrames()) {
			if (pendingAudioFrames > 0) {
				if (!writePendingAudio())
					break;
				continue;
			}

			lockNative();
			final chunk = NativeMedia.getAudioSamples(handle, AUDIO_MAX_PULL_FRAMES);
			unlockNative();
			if (chunk == null)
				break;

			final frames = NativeMedia.audioChunkFrames(chunk);
			if (audioSink == null || frames <= 0) {
				NativeMedia.releaseAudioSamples(null, chunk);
				continue;
			}

			pendingAudioChunk = chunk;
			pendingAudioBytes = NativeMedia.audioChunkBytes(chunk);
			if (pendingAudioBytes == null) {
				clearPendingAudio();
				continue;
			}
			pendingAudioFrames = frames;
			if (!writePendingAudio())
				break;
		}
	}
}

private typedef VideoTimeCallback = {
	final time:Float;
	final callback:Void->Void;
	var fired:Bool;
}

private typedef QueuedVideoFrame = {
	final nativeFrame:NativeFrame;
	final frame:VideoFrame;
}
