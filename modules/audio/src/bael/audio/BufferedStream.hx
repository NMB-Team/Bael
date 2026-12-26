package bael.audio;

#if hl
import haxe.io.Bytes;

import bael.audio.Miniaudio.PcmSink;
import bael.audio.Miniaudio.StreamDecoder;

import sys.thread.Lock;
import sys.thread.Mutex;
import sys.thread.Thread;

typedef BufferedStreamStatus = {
	final sampleRate:Int;
	final channels:Int;
	final totalFrames:Int;
	final positionFrames:Int;
	final bufferedFrames:Int;
	final underrunCount:Float;
	final underrunFrames:Float;
	final ready:Bool;
	final playing:Bool;
	final ended:Bool;
	final closed:Bool;
	final error:Null<String>;
}

/**
	Plays a stream on a dedicated PCM sink with decoding on a worker thread.
	Starts paused and prebuffers automatically. Call dispose() when finished.
**/
class BufferedStream {
	public final bufferFrames:Int;
	public final prebufferFrames:Int;

	final mutex = new Mutex();
	final signal = new Lock();
	var notified = false;
	var sink:PcmSink;
	var sampleRate = 0;
	var channels = 0;
	var totalFrames = 0;
	var baseFrame = 0;
	var pendingFrame:Null<Int>;
	var seekRevision = 0;
	var wantsPlayback = false;
	var playing = false;
	var prebuffering = true;
	var sourceEnded = false;
	var closing = false;
	var closed = false;
	var error:Null<String>;
	var volume = 1.0;

	public static function fromFile(path:String, bufferFrames = 16384, ?prebufferFrames:Int):BufferedStream {
		return new BufferedStream(() -> StreamDecoder.fromFile(path), bufferFrames, prebufferFrames);
	}

	/** The encoded bytes must stay unchanged until the stream closes. **/
	public static function fromBytes(bytes:Bytes, bufferFrames = 16384, ?prebufferFrames:Int):BufferedStream {
		return new BufferedStream(() -> StreamDecoder.open(bytes), bufferFrames, prebufferFrames);
	}

	/** The reader runs on this stream's decoding worker, including during opening. **/
	public static function fromReader(reader:(Int, Int) -> Bytes, fullSize:Int, bufferFrames = 16384, ?prebufferFrames:Int):BufferedStream {
		return new BufferedStream(() -> StreamDecoder.fromReader(reader, fullSize), bufferFrames, prebufferFrames);
	}

	function new(open:Void -> StreamDecoder, bufferFrames:Int, prebufferFrames:Null<Int>) {
		if (prebufferFrames == null)
			prebufferFrames = bufferFrames < 4096 ? bufferFrames : 4096;

		if (bufferFrames <= 0 || prebufferFrames <= 0 || prebufferFrames > bufferFrames)
			throw "Prebuffer size must be between one frame and the buffer capacity.";

		this.bufferFrames = bufferFrames;
		this.prebufferFrames = prebufferFrames;
		Thread.create(() -> run(open));
	}

	public function resume():Void {
		mutex.acquire();

		if (!closing) {
			wantsPlayback = true;
			notifyWorker();
		}

		mutex.release();
	}

	public function pause():Void {
		mutex.acquire();

		if (!closing) {
			wantsPlayback = false;
			pauseOutput();
			notifyWorker();
		}

		mutex.release();
	}

	/** Pauses and rewinds to frame zero. **/
	public function stop():Void {
		mutex.acquire();
		wantsPlayback = false;
		requestSeek(0);
		mutex.release();
	}

	/** Requests a seek and preserves the current play or pause intent. **/
	public function seekFrames(frame:Int):Void {
		mutex.acquire();
		requestSeek(frame < 0 ? 0 : frame);
		mutex.release();
	}

	public function setVolume(value:Float):Void {
		mutex.acquire();
		volume = value;

		if (!closing && sink != null)
			sink.setVolume(value);

		mutex.release();
	}

	/** Requests shutdown. An in-flight reader call can finish before the worker closes. **/
	public function dispose():Void {
		mutex.acquire();

		if (!closing) {
			closing = true;
			wantsPlayback = false;
			pauseOutput();
			notifyWorker();
		}

		mutex.release();
	}

	public function status():BufferedStreamStatus {
		mutex.acquire();

		final device = sink;
		final queued = !closing && pendingFrame == null && device != null ? device.getBufferedFrames() : 0;
		final ended = sourceEnded && pendingFrame == null && queued == 0;
		final position = pendingFrame != null ? pendingFrame : baseFrame + (!closing
			&& device != null ? Std.int(device.getPlayedFrames()) : 0);

		final result:BufferedStreamStatus = {
			sampleRate: sampleRate,
			channels: channels,
			totalFrames: totalFrames,
			positionFrames: position,
			bufferedFrames: queued,
			underrunCount: device == null ? 0 : device.getUnderrunCount(),
			underrunFrames: device == null ? 0 : device.getUnderrunFrames(),
			ready: !closing && device != null,
			playing: playing && !ended,
			ended: ended,
			closed: closed,
			error: error,
		};
		mutex.release();

		return result;
	}

	function requestSeek(frame:Int):Void {
		if (closing)
			return;

		pendingFrame = totalFrames > 0 && frame > totalFrames ? totalFrames : frame;
		seekRevision++;
		pauseOutput();
		notifyWorker();
	}

	function pauseOutput():Void {
		if (playing && sink != null)
			sink.pause(true);

		playing = false;
	}

	function notifyWorker():Void {
		if (!notified) {
			notified = true;
			signal.release();
		}
	}

	function waitForWork(?timeout:Float):Void {
		if (signal.wait(timeout)) {
			mutex.acquire();
			notified = false;
			mutex.release();
		}
	}

	function isClosing():Bool {
		mutex.acquire();

		final requested = closing;
		mutex.release();

		return requested;
	}

	function run(open:Void -> StreamDecoder):Void {
		var decoder:StreamDecoder = null;
		var device:PcmSink = null;
		var failure:Null<String> = null;

		try {
			if (!isClosing()) {
				decoder = open();

				if (decoder == null)
					throw Miniaudio.describeLastError();

				if (!isClosing()) {
					device = new PcmSink(decoder.sampleRate, decoder.channels, bufferFrames);

					if (device == null)
						throw Miniaudio.describeLastError();

					mutex.acquire();
					sampleRate = decoder.sampleRate;
					channels = decoder.channels;
					totalFrames = decoder.samples;
					sink = device;
					device.setVolume(volume);
					mutex.release();

					decode(decoder, device);
				}
			}
		} catch (e:Dynamic) {
			failure = Std.string(e);
		}

		mutex.acquire();
		closing = true;
		pauseOutput();
		mutex.release();

		if (device != null)
			device.dispose();

		if (decoder != null)
			decoder.dispose();

		mutex.acquire();
		closed = true;
		error = failure;
		mutex.release();
	}

	function decode(decoder:StreamDecoder, device:PcmSink):Void {
		var nextFrame = 0;
		final refillDelay = Math.max(0.001, Math.min(0.02, bufferFrames / (4.0 * decoder.sampleRate)));
		final chunkFrames = bufferFrames < 2048 ? bufferFrames : 2048;

		while (true) {
			mutex.acquire();

			if (closing) {
				mutex.release();
				return;
			}

			if (pendingFrame != null) {
				final revision = seekRevision;
				final target = pendingFrame > totalFrames ? totalFrames : pendingFrame;
				mutex.release();

				if (!device.reset())
					throw Miniaudio.describeLastError();

				mutex.acquire();

				if (revision == seekRevision) {
					pendingFrame = null;
					baseFrame = target;
					sourceEnded = false;
					prebuffering = true;
					nextFrame = target;
				}

				mutex.release();
				continue;
			}

			final queued = device.getBufferedFrames();

			if (wantsPlayback && !playing && queued > 0 && (!prebuffering || queued >= prebufferFrames || sourceEnded)) {
				device.pause(false);
				playing = true;
				prebuffering = false;
			}

			final atEnd = sourceEnded;
			final activelyPlaying = playing;
			mutex.release();

			if (atEnd || queued == bufferFrames) {
				waitForWork(!atEnd && activelyPlaying ? refillDelay : null);
				continue;
			}

			var reachedEnd = 0;
			final read = device.fillStream(decoder, nextFrame, chunkFrames, new hl.Ref(reachedEnd));
			final message = read < 0 ? Miniaudio.describeLastError() : null;

			mutex.acquire();

			final current = !closing && pendingFrame == null;

			if (current && read >= 0) {
				nextFrame += read;
				sourceEnded = reachedEnd != 0;
			}

			mutex.release();

			if (current && message != null)
				throw message;
		}
	}
}
#end
