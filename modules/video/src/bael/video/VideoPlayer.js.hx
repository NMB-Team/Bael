package bael.video;

import bael.audio.WebContext;

import haxe.io.Bytes;

import js.Browser;
import js.html.*;
import js.html.audio.*;
import js.lib.ArrayBuffer;

/** Browser playback using the platform decoder and Bael's WebAudio mixer. */
class VideoPlayer {
	public var element(default, null):VideoElement;
	public var ready(default, null) = false;
	public var width(default, null) = 0;
	public var height(default, null) = 0;
	public var duration(default, null) = 0.;
	public var time(get, never):Float;
	public var isPlaying(default, null) = false;
	public var isPaused(default, null) = false;
	public var frameVersion(default, null) = 0;
	public var frameTime(default, null) = 0.;

	public var onReady:Void -> Void;
	public var onStart:Void -> Void;
	public var onFinish:Void -> Void;
	public var onError:String -> Void;
	public var onFrame:VideoFrame -> Void;

	final options:VideoPlayerOptions;
	var context:AudioContext;
	var source:MediaElementAudioSourceNode;
	var gain:GainNode;
	var objectURL:String;
	var loop = false;
	var volume = 1.;
	var playRequest = 0;
	var frameRequest:Null<Int>;
	var deliveredVersion = -1;
	var canvas:CanvasElement;
	var canvasContext:CanvasRenderingContext2D;

	public function new(?options:VideoPlayerOptions) {
		this.options = options == null ? {} : options;
		loop = this.options.loop == true;

		if (this.options.volume != null)
			setVolume(this.options.volume);
	}

	public function open(path:String):Void {
		close();

		if (path == null || path.length == 0) {
			fail("Empty video path");
			return;
		}

		openURL(path);
	}

	public function openBytes(bytes:Bytes, ?mime:String):Void {
		close();

		if (bytes == null || bytes.length == 0) {
			fail("Empty video data");
			return;
		}

		openBlob([bytes.getData()], mime);
	}

	public function openReader(read:(Bytes, Int, Int) -> Int, size:Int, ?mime:String):Void {
		close();

		if (read == null || size <= 0) {
			fail("Invalid video reader");
			return;
		}

		final parts:Array<ArrayBuffer> = [];
		var offset = 0;

		try {
			while (offset < size) {
				final count = Std.int(Math.min(1024 * 1024, size - offset));
				final bytes = Bytes.alloc(count);
				final received = read(bytes, offset, count);
				if (received <= 0 || received > count)
					throw "Invalid video reader response at byte " + offset;

				parts.push((received == count ? bytes : bytes.sub(0, received)).getData());
				offset += received;
			}
		} catch (e:Dynamic) {
			fail("Could not read video: " + e);
			return;
		}

		openBlob(parts, mime);
	}

	function openBlob(parts:Array<ArrayBuffer>, mime:String) {
		try {
			final blob = new Blob(cast parts, {type: mime == null ? "" : mime});
			objectURL = js.Syntax.code("URL.createObjectURL({0})", blob);
		} catch (e:Dynamic) {
			fail("Could not create video Blob: " + e);
			return;
		}

		openURL(objectURL);
	}

	function openURL(path:String) {
		final v = Browser.document.createVideoElement();
		element = v;
		v.crossOrigin = "anonymous";
		v.preload = "auto";
		v.loop = loop;
		v.autoplay = false;
		v.muted = options.audio == false;
		v.setAttribute("playsinline", "");

		if (options.audio != false) {
			try {
				context = WebContext.get();
				source = context.createMediaElementSource(v);
				gain = context.createGain();
				gain.gain.value = volume;
				source.connect(gain);
				gain.connect(WebContext.masterGain);
			} catch (e:Dynamic) {
				close();
				fail("Could not connect video to WebAudio: " + e);
				return;
			}
		}

		v.onloadedmetadata = function(_) {
			if (element == v)
				refreshMetadata(v);
		};
		v.ondurationchange = v.onloadedmetadata;
		v.onloadeddata = function(_) {
			if (element == v)
				markReady(v);
		};
		v.oncanplay = v.onloadeddata;
		v.onresize = function(_) {
			if (element == v)
				refreshMetadata(v);
		};
		v.onseeked = function(_) {
			if (element != v)
				return;

			// a seek can present a different frame at the same timestamp
			markFrame(v.currentTime);
			markReady(v);
		};
		v.onplaying = function(_) {
			if (element != v || v.paused)
				return;

			if (context != null && context.state != RUNNING) {
				// do not play a video silently when WebAudio is blocked
				pause();
				fail("Video audio is blocked by the browser. Play again after user interaction.");
				return;
			}

			final started = !isPlaying;
			isPlaying = true;
			isPaused = false;
			markReady(v);

			if (element == v && isPlaying && started && onStart != null)
				onStart();
		};
		v.onpause = function(_) {
			if (element == v)
				isPlaying = false;
		};
		v.onended = function(_) {
			if (element != v || v.loop)
				return;

			isPlaying = false;
			isPaused = false;

			if (onFinish != null)
				onFinish();
		};
		v.onerror = function(_) {
			if (element != v)
				return;

			isPlaying = false;
			isPaused = false;
			ready = false;
			final error = v.error;
			fail(error == null ? "Video playback failed" : "Video playback failed (" + error.code + "): " + error.message);
		};

		try {
			v.src = path;
			scheduleFrame(v);
			v.load();
		} catch (e:Dynamic) {
			close();
			fail("Could not open video: " + e);
			return;
		}

		if (options.startPaused == true)
			isPaused = true;
		else
			play();
	}

	function refreshMetadata(v:VideoElement) {
		width = v.videoWidth;
		height = v.videoHeight;
		duration = Math.isFinite(v.duration) ? Math.max(0., v.duration) : 0.;
	}

	function markReady(v:VideoElement) {
		refreshMetadata(v);
		if (ready || width <= 0 || height <= 0 || v.readyState < 2)
			return;

		ready = true;
		markFrame(v.currentTime);

		if (onReady != null)
			onReady();
	}

	function markFrame(pts:Float) {
		frameTime = pts;
		frameVersion++;
	}

	function scheduleFrame(v:VideoElement) {
		if (!js.Syntax.code("typeof {0}.requestVideoFrameCallback === 'function'", v))
			return;

		frameRequest = js.Syntax.code("{0}.requestVideoFrameCallback({1})", v, function(_:Float, metadata:Dynamic) {
			if (element != v)
				return;

			frameRequest = null;
			markFrame(metadata.mediaTime);
			scheduleFrame(v);
		});
	}

	public function play():Void {
		final v = element;
		if (v == null)
			return;

		final request = ++playRequest;
		if (context != null && context.state != RUNNING) {
			// invoke both operations inside the user gesture, without waiting
			context.resume().then(function(_) return null, function(e) {
				if (element == v && request == playRequest) {
					pause();
					fail("Could not start video audio: " + e);
				}

				return null;
			});
		}

		v.play().then(function(_) return null, function(e) {
			if (element == v && request == playRequest) {
				isPlaying = false;
				isPaused = true;
				fail("Could not play video: " + e);
			}

			return null;
		});
	}

	public function pause():Void {
		if (element == null)
			return;

		playRequest++;
		element.pause();
		isPlaying = false;
		isPaused = true;
	}

	public function stop():Void {
		if (element == null)
			return;

		pause();
		isPaused = false;

		if (element.readyState >= 1)
			seek(0.);
	}

	public function seek(seconds:Float):Void {
		if (element == null || !Math.isFinite(seconds))
			return;

		try {
			element.currentTime = Math.max(0., duration > 0. ? Math.min(duration, seconds) : seconds);
		} catch (e:Dynamic) {
			fail("Could not seek video: " + e);
		}
	}

	public function setLoop(value:Bool):Void {
		loop = value;
		if (element != null)
			element.loop = value;
	}

	public function setVolume(value:Float):Void {
		volume = Math.isFinite(value) ? Math.max(0., Math.min(1., value)) : 0.;
		if (gain != null)
			gain.gain.value = volume;
	}

	inline function get_time():Float
		return element == null ? 0. : element.currentTime;

	public function update(dt:Float):Void {
		final v = element;
		if (v == null)
			return;

		refreshMetadata(v);
		if (!ready)
			markReady(v);

		if (element != v || !ready || v.readyState < 2)
			return;

		// older browsers do not expose presentation callbacks
		if (!js.Syntax.code("typeof {0}.requestVideoFrameCallback === 'function'", v) && frameTime != v.currentTime)
			markFrame(v.currentTime);

		if (onFrame == null || deliveredVersion == frameVersion)
			return;

		deliveredVersion = frameVersion;
		if (canvas == null) {
			canvas = Browser.document.createCanvasElement();
			canvasContext = canvas.getContext2d({willReadFrequently: true});
		}

		if (canvas.width != width || canvas.height != height) {
			canvas.width = width;
			canvas.height = height;
		}

		var pixels:Bytes;
		try {
			canvasContext.drawImage(v, 0, 0, width, height);
			pixels = Bytes.ofData(canvasContext.getImageData(0, 0, width, height).data.buffer);
		} catch (e:Dynamic) {
			fail("Could not read video frame: " + e);
			return;
		}

		onFrame({
			pts: frameTime, width: width, height: height, format: RGBA, planeCount: 1,
			y: pixels, u: null, v: null, uv: null, yStride: width * 4, uStride: 0, vStride: 0, uvStride: 0,
			planeWidths: [width], planeHeights: [height]
		});
	}

	public function getInfo():VideoInfo {
		if (!ready)
			return null;

		// browsers do not normally expose codec, FPS or audio stream metadata
		final hasAudio:Bool = js.Syntax.code(
			"!!(({0}.audioTracks && {0}.audioTracks.length) || {0}.mozHasAudio || {0}.webkitAudioDecodedByteCount > 0)", element);
		return {
			path: element.currentSrc, duration: duration, width: width, height: height, fps: 0.,
			videoCodec: "Unknown", audioCodec: null, hasAudio: hasAudio,
			sampleRate: 0, channels: 0
		};
	}

	public function getStats():VideoStats {
		var dropped = 0;
		var presented = frameVersion;
		if (element != null && js.Syntax.code("typeof {0}.getVideoPlaybackQuality === 'function'", element)) {
			final quality:Dynamic = js.Syntax.code("{0}.getVideoPlaybackQuality()", element);
			dropped = quality.droppedVideoFrames;
			presented = Std.int(Math.max(0, quality.totalVideoFrames - dropped));
		}

		return {
			decodeModeRequested: options.videoDecodeMode == null ? Software : options.videoDecodeMode,
			actualDecodeBackend: "Browser", hardwareDecodeActive: false, pixelFormat: RGBA,
			decodeMs: 0., uploadMs: 0., droppedFrames: dropped, presentedFrames: presented,
			videoQueueSize: 0, audioBufferedFrames: 0, copiedBytesPerSecond: 0., audioDriftMs: 0.
		};
	}

	public function close():Void {
		final v = element;
		element = null;
		playRequest++;

		if (v != null) {
			if (frameRequest != null && js.Syntax.code("typeof {0}.cancelVideoFrameCallback === 'function'", v))
				js.Syntax.code("{0}.cancelVideoFrameCallback({1})", v, frameRequest);

			v.onloadedmetadata = null;
			v.ondurationchange = null;
			v.onloadeddata = null;
			v.oncanplay = null;
			v.onresize = null;
			v.onseeked = null;
			v.onplaying = null;
			v.onpause = null;
			v.onended = null;
			v.onerror = null;
			v.pause();
			v.removeAttribute("src");
			v.load();
		}

		if (source != null)
			source.disconnect();
		if (gain != null)
			gain.disconnect();

		source = null;
		gain = null;
		context = null;

		if (objectURL != null) {
			URL.revokeObjectURL(objectURL);
			objectURL = null;
		}

		frameRequest = null;
		canvas = null;
		canvasContext = null;
		ready = false;
		isPlaying = false;
		isPaused = false;
		width = height = 0;
		duration = frameTime = 0.;
		frameVersion = 0;
		deliveredVersion = -1;
	}

	public function dispose():Void
		close();

	function fail(message:String) {
		if (onError != null)
			onError(message);
		else
			throw message;
	}
}
