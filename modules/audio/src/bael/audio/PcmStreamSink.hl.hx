package bael.audio;

import haxe.io.Bytes;

private typedef StreamHandle = hl.Abstract<"bael_pcm_stream_sink">;

/**
	Interleaved Float32 PCM playback through the shared Bael mixer.

	Control and write methods belong to one application thread. Positions count
	source-rate frames mixed since start or flush, not physical device latency.
	The mixer produces silence on underrun without advancing the stream clock.
**/
class PcmStreamSink {
	var handle:StreamHandle;
	var bufferFrames:Int;
	var volume = 1.;

	public function new(?bufferFrames:Int) {
		this.bufferFrames = bufferFrames == null ? 0 : bufferFrames;
	}

	public function start(sampleRate:Int, channels:Int):Void {
		stop();

		handle = open(sampleRate, channels, bufferFrames);

		if (handle == null)
			throw "Could not open PCM stream: " + Miniaudio.describeLastError();

		setVolume(volume);
	}

	public function stop():Void {
		if (handle != null) {
			close(handle);
			handle = null;
		}
	}

	public function pause(paused:Bool):Void {
		if (handle != null && !setPaused(handle, paused))
			throw "Could not change PCM stream pause state: " + Miniaudio.describeLastError();
	}

	public function flush():Void {
		if (handle != null && !reset(handle))
			throw "Could not flush PCM stream: " + Miniaudio.describeLastError();
	}

	public function writeFloat32Interleaved(samples:Bytes, frames:Int):Int {
		return handle != null && samples != null ? write(handle, samples, samples.length, frames) : 0;
	}

	public function getBufferedFrames():Int {
		return handle == null ? 0 : buffered(handle);
	}

	public function getPlayedFrames():Float {
		return handle == null ? 0. : played(handle);
	}

	public function setVolume(volume:Float):Void {
		this.volume = Math.max(0, Math.min(1, volume));

		if (handle != null)
			setGain(handle, this.volume);
	}

	@:hlNative("bael", "audio_pcm_stream_start")
	static function open(rate:Int, channels:Int, capacity:Int):StreamHandle return null;

	@:hlNative("bael", "audio_pcm_stream_stop")
	static function close(handle:StreamHandle):Void {}

	@:hlNative("bael", "audio_pcm_stream_pause")
	static function setPaused(handle:StreamHandle, paused:Bool):Bool return false;

	@:hlNative("bael", "audio_pcm_stream_flush")
	static function reset(handle:StreamHandle):Bool return false;

	@:hlNative("bael", "audio_pcm_stream_write")
	static function write(handle:StreamHandle, data:hl.Bytes, length:Int, frames:Int):Int return 0;

	@:hlNative("bael", "audio_pcm_stream_buffered")
	static function buffered(handle:StreamHandle):Int return 0;

	@:hlNative("bael", "audio_pcm_stream_played")
	static function played(handle:StreamHandle):Float return 0.;

	@:hlNative("bael", "audio_pcm_stream_volume")
	static function setGain(handle:StreamHandle, volume:Float):Void {}
}
