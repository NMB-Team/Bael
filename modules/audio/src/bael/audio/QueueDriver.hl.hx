package bael.audio;

import bael.audio.AudioTypes;

import haxe.io.Bytes;

private typedef DriverHandle = hl.Abstract<"bael_audio_queue_driver">;

/**
	Native queued PCM playback. Shares the Bael miniaudio engine, but has its own
	master gain and source/PCM ownership. No window or graphics backend required.
	Control methods belong to one application thread; the mixer never calls Haxe.

	Queue up to 64 buffers per source. Shared buffers are immutable while queued.
	Pop processed entries in FIFO order. Positions count original-rate frames
	mixed after the first queued sample offset (not device output latency).
	Consecutive chunks at the first buffer's rate share one continuous resampler.
	Pitch must stay in the range [0.001, 32].
**/
class QueueDriver {
	var handle:DriverHandle;

	public function new() {
		handle = create();

		if (handle == null)
			fail("Could not initialize Bael audio");
	}

	static function fail(operation:String):Dynamic {
		throw operation + ": " + Miniaudio.describeLastError();
	}

	inline function check() {
		if (handle == null)
			throw "Audio driver is disposed";
	}

	public function getSampleRate():Int {
		check();

		return sampleRate(handle);
	}

	public inline function hasLowPass():Bool
		return true;

	/** True when a stereo engine can initialize the optional Steam Audio runtime. */
	public function hasHrtf():Bool {
		check();

		return hrtfAvailable(handle);
	}

	/** Configure HRTF on a stopped source. Returns false if unavailable or a
		live source would need its processing topology changed. */
	public function setSourceHrtf(source:SourceHandle, enabled:Bool):Bool {
		check();

		return setHrtf(handle, source, enabled);
	}

	public function setMasterVolume(value:Float):Void {
		check();
		setMaster(handle, value);
	}

	public function setListenerParams(px:Float, py:Float, pz:Float, dx:Float, dy:Float, dz:Float, ux:Float, uy:Float, uz:Float, vx:Float = 0., vy:Float = 0., vz:Float = 0.):Void {
		check();
		setListener(handle, px, py, pz, dx, dy, dz, ux, uy, uz, vx, vy, vz);
	}

	public function createSource():SourceHandle {
		check();

		final source = makeSource(handle);

		if (source == null)
			fail("Could not create audio source");

		return source;
	}

	public function playSource(source:SourceHandle):Void {
		check();

		if (!play(handle, source))
			fail("Could not play audio source");
	}

	public function stopSource(source:SourceHandle):Void {
		check();
		stop(handle, source);
	}

	public function setSourceVolume(source:SourceHandle, value:Float):Void {
		check();
		setVolume(handle, source, value);
	}

	public function destroySource(source:SourceHandle):Void {
		if (handle != null && source != null)
			dropSource(handle, source);
	}

	public function createBuffer():BufferHandle {
		check();

		final buffer = makeBuffer(handle);

		if (buffer == null)
			fail("Could not create audio buffer");

		return buffer;
	}

	public function setBufferData(buffer:BufferHandle, data:Bytes, size:Int, format:SampleFormat, channelCount:Int, samplingRate:Int):Void {
		check();

		if (data == null)
			throw "Missing PCM buffer";

		final encoding = switch format {
			case UI8: 0;
			case I16: 1;
			case F32: 2;
		};

		if (!upload(handle, buffer, data, data.length, size, encoding, channelCount, samplingRate))
			fail("Invalid PCM buffer");
	}

	public function destroyBuffer(buffer:BufferHandle):Void {
		if (handle != null && buffer != null && !dropBuffer(handle, buffer))
			fail("Could not destroy queued audio buffer");
	}

	public function queueBuffer(source:SourceHandle, buffer:BufferHandle, sampleStart:Int, endOfStream:Bool):Void {
		check();

		if (!push(handle, source, buffer, sampleStart, endOfStream))
			fail("Could not queue audio buffer");
	}

	public function unqueueBuffer(source:SourceHandle, buffer:BufferHandle):Void {
		check();

		if (!pop(handle, source, buffer))
			fail("Could not unqueue audio buffer");
	}

	public function getProcessedBuffers(source:SourceHandle):Int {
		check();

		return processed(handle, source);
	}

	public function getPlayedSampleCount(source:SourceHandle):Int {
		check();

		return played(handle, source);
	}

	public function setSourcePitch(source:SourceHandle, value:Float):Void {
		check();

		if (!setPitch(handle, source, value))
			fail("Invalid audio pitch");
	}

	public function setSourceSpatialization(source:SourceHandle, enabled:Bool, px:Float, py:Float, pz:Float, dx:Float, dy:Float, dz:Float, rolloff:Float, refDist:Float, maxDist:Float, vx:Float = 0., vy:Float = 0., vz:Float = 0.):Void {
		check();
		setSpatial(handle, source, enabled, px, py, pz, dx, dy, dz, rolloff, refDist, maxDist, vx, vy, vz);
	}

	public function setSourceLowPass(source:SourceHandle, enabled:Bool, gainHF:Float):Void {
		check();
		setLowPass(handle, source, enabled, gainHF);
	}

	/** Cut frequencies below cutoffHz. Q controls resonance. */
	public function setSourceHighPass(source:SourceHandle, enabled:Bool, cutoffHz:Float, q:Float):Void {
		check();

		if (!setHighPass(handle, source, enabled, cutoffHz, q))
			fail("Could not configure high-pass filter");
	}

	/** Low/high shelves and a parametric mid band. Gains in dB. */
	public function setSourceEqualizer(source:SourceHandle, enabled:Bool, lowGainDb:Float, midGainDb:Float, highGainDb:Float, lowHz:Float, midHz:Float, highHz:Float, midQ:Float):Void {
		check();

		if (!setEqualizer(handle, source, enabled, lowGainDb, midGainDb, highGainDb, lowHz, midHz, highHz, midQ))
			fail("Could not configure equalizer");
	}

	/** Feedback delay, time .001..2 seconds, feedback 0..0.95, wet 0..1. */
	public function setSourceDelay(source:SourceHandle, enabled:Bool, seconds:Float, feedback:Float, wet:Float):Void {
		check();

		if (!setDelay(handle, source, enabled, seconds, feedback, wet))
			fail("Could not configure delay");
	}

	/**
		Algorithmic room reverb. wet/damping/roomSize 0..1, decaySeconds
		.1..20, preDelaySeconds 0..0.3. Tail remains audible during queued
		silence or underrun; disabling the effect or stopping a source clears it.
	**/
	public function setSourceReverb(source:SourceHandle, enabled:Bool, wet:Float, decaySeconds:Float, damping:Float, preDelaySeconds:Float, roomSize:Float):Void {
		check();

		if (!setReverb(handle, source, enabled, wet, decaySeconds, damping, preDelaySeconds, roomSize))
			fail("Could not configure reverb");
	}

	public function update():Void {}

	public function dispose():Void {
		if (handle != null) {
			release(handle);
			handle = null;
		}
	}

	@:hlNative("bael", "audio_queue_create")
	static function create():DriverHandle
		return null;

	@:hlNative("bael", "audio_queue_dispose")
	static function release(driver:DriverHandle):Void {}

	@:hlNative("bael", "audio_queue_sample_rate")
	static function sampleRate(driver:DriverHandle):Int
		return 0;

	@:hlNative("bael", "audio_queue_set_master_volume")
	static function setMaster(driver:DriverHandle, value:Float):Void {}

	@:hlNative("bael", "audio_queue_set_listener")
	static function setListener(driver:DriverHandle, px:Float, py:Float, pz:Float, dx:Float, dy:Float, dz:Float, ux:Float, uy:Float, uz:Float, vx:Float, vy:Float, vz:Float):Void {}

	@:hlNative("bael", "audio_queue_create_source")
	static function makeSource(driver:DriverHandle):SourceHandle
		return null;

	@:hlNative("bael", "audio_queue_destroy_source")
	static function dropSource(driver:DriverHandle, source:SourceHandle):Void {}

	@:hlNative("bael", "audio_queue_play_source")
	static function play(driver:DriverHandle, source:SourceHandle):Bool
		return false;

	@:hlNative("bael", "audio_queue_stop_source")
	static function stop(driver:DriverHandle, source:SourceHandle):Void {}

	@:hlNative("bael", "audio_queue_set_volume")
	static function setVolume(driver:DriverHandle, source:SourceHandle, volume:Float):Void {}

	@:hlNative("bael", "audio_queue_set_pitch")
	static function setPitch(driver:DriverHandle, source:SourceHandle, pitch:Float):Bool
		return false;

	@:hlNative("bael", "audio_queue_set_spatial")
	static function setSpatial(driver:DriverHandle, source:SourceHandle, enabled:Bool, px:Float, py:Float, pz:Float, dx:Float, dy:Float, dz:Float, rolloff:Float, refDist:Float, maxDist:Float, vx:Float, vy:Float, vz:Float):Void {}

	@:hlNative("bael", "audio_queue_has_hrtf")
	static function hrtfAvailable(driver:DriverHandle):Bool
		return false;

	@:hlNative("bael", "audio_queue_set_hrtf")
	static function setHrtf(driver:DriverHandle, source:SourceHandle, enabled:Bool):Bool
		return false;

	@:hlNative("bael", "audio_queue_set_lowpass")
	static function setLowPass(driver:DriverHandle, source:SourceHandle, enabled:Bool, gainHF:Float):Void {}

	@:hlNative("bael", "audio_queue_set_highpass")
	static function setHighPass(driver:DriverHandle, source:SourceHandle, enabled:Bool, cutoffHz:Float, q:Float):Bool
		return false;

	@:hlNative("bael", "audio_queue_set_equalizer")
	static function setEqualizer(driver:DriverHandle, source:SourceHandle, enabled:Bool, lowGainDb:Float, midGainDb:Float, highGainDb:Float, lowHz:Float, midHz:Float, highHz:Float, midQ:Float):Bool
		return false;

	@:hlNative("bael", "audio_queue_set_delay")
	static function setDelay(driver:DriverHandle, source:SourceHandle, enabled:Bool, seconds:Float, feedback:Float, wet:Float):Bool
		return false;

	@:hlNative("bael", "audio_queue_set_reverb")
	static function setReverb(driver:DriverHandle, source:SourceHandle, enabled:Bool, wet:Float, decaySeconds:Float, damping:Float, preDelaySeconds:Float, roomSize:Float):Bool
		return false;

	@:hlNative("bael", "audio_queue_create_buffer")
	static function makeBuffer(driver:DriverHandle):BufferHandle
		return null;

	@:hlNative("bael", "audio_queue_destroy_buffer")
	static function dropBuffer(driver:DriverHandle, buffer:BufferHandle):Bool
		return false;

	@:hlNative("bael", "audio_queue_set_buffer")
	static function upload(driver:DriverHandle, buffer:BufferHandle, data:hl.Bytes, length:Int, size:Int, format:Int, channels:Int, sampleRate:Int):Bool
		return false;

	@:hlNative("bael", "audio_queue_push")
	static function push(driver:DriverHandle, source:SourceHandle, buffer:BufferHandle, start:Int, end:Bool):Bool
		return false;

	@:hlNative("bael", "audio_queue_pop")
	static function pop(driver:DriverHandle, source:SourceHandle, buffer:BufferHandle):Bool
		return false;

	@:hlNative("bael", "audio_queue_processed")
	static function processed(driver:DriverHandle, source:SourceHandle):Int
		return 0;

	@:hlNative("bael", "audio_queue_played")
	static function played(driver:DriverHandle, source:SourceHandle):Int
		return 0;
}
