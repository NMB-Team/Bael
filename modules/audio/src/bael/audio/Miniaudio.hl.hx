package bael.audio;

import haxe.Int64;
import haxe.io.Bytes;

import bael.audio.types.DecodedAudio;
import bael.audio.types.EngineConfig;
import bael.audio.types.PlaybackDeviceInfo;
import bael.audio.types.PanMode;

// ─── Buffer ──────────────────────────────────────────────────────────────

/**
	A pre-decoded audio buffer that can be shared between multiple sounds.
**/
@:hlNative("bael", "audio_buffer_")
abstract Buffer(BufferImpl) from BufferImpl to BufferImpl {
	/**
		The total number of samples in the buffer.
	**/
	public var lengthSamples(get, never):Int;

	/**
		The duration of the buffer in milliseconds.
	**/
	public var duration(get, never):Float;

	/**
		The duration of the buffer in seconds.
	**/
	public var durationSeconds(get, never):Float;

	/**
		Disposes of the buffer and frees its memory.
	**/
	@:hlNative("bael", "audio_buffer_dispose")
	public function dispose():Void {}

	/**
		Creates a new buffer by decoding the provided audio file bytes.
	**/
	public static inline function fromBytes(bytes:Bytes) {
		return _fromBytes(bytes, bytes.length);
	}

	/**
		Creates a new buffer by decoding the audio file at the provided path.
	**/
	public static inline function fromFile(path:String):Buffer {
		return _fromFile(@:privateAccess path.bytes);
	}

	@:hlNative("bael", "audio_buffer_from_file")
	private static function _fromFile(path:hl.Bytes):Buffer {
		return null;
	}

	/**
		Creates a new buffer from raw floating-point PCM data.
	**/
	public static inline function fromPCMFloat(bytes:Bytes, channels:Int, sampleRate:Int) {
		return _fromPCMFloat(bytes, bytes.length, channels, sampleRate);
	}

	/**
		Creates a new buffer from raw 16-bit integer PCM data.
	**/
	public static inline function fromPCM16(bytes:Bytes, channels:Int, sampleRate:Int) {
		return _fromPCM16(bytes, bytes.length, channels, sampleRate);
	}

	@:hlNative("bael", "audio_buffer_from_bytes")
	private static function _fromBytes(bytes:hl.Bytes, size:Int):Buffer {
		return null;
	}

	@:hlNative("bael", "audio_buffer_from_pcm_float")
	private static function _fromPCMFloat(bytes:hl.Bytes, size:Int, channels:Int, sampleRate:Int):Buffer {
		return null;
	}

	@:hlNative("bael", "audio_buffer_from_pcm_s16")
	private static function _fromPCM16(bytes:hl.Bytes, size:Int, channels:Int, sampleRate:Int):Buffer {
		return null;
	}

	@:hlNative("bael", "audio_buffer_get_length_samples")
	private function get_lengthSamples():Int {
		return 0;
	}

	@:hlNative("bael", "audio_buffer_get_duration")
	private function get_duration():Float {
		return 0;
	}

	@:hlNative("bael", "audio_buffer_get_duration_seconds")
	private function get_durationSeconds():Float {
		return 0;
	}
}

private typedef BufferImpl = hl.Abstract<"ma_buffer_handle">;

// ─── PcmSink ──────────────────────────────────────────────────────────────

/**
	A playback sink for interleaved floating-point PCM audio.
**/
@:hlNative("bael", "audio_pcm_sink_")
abstract PcmSink(PcmSinkImpl) from PcmSinkImpl to PcmSinkImpl {
	/**
		Opens a playback sink for the supplied audio format.
	**/
	public inline function new(sampleRate:Int, channels:Int, bufferFrames = 0) {
		this = _init(sampleRate, channels, bufferFrames);
	}

	/**
		Disposes of the sink and closes its playback device.
	**/
	@:hlNative("bael", "audio_pcm_sink_dispose")
	public function dispose():Void {}

	/**
		Queues interleaved 32-bit float PCM frames.
	**/
	public inline function writeFloat32Interleaved(bytes:Bytes, frames:Int):Int {
		return bytes == null ? 0 : _writeFloat(bytes.getData(), bytes.length, frames);
	}

	@:hlNative("bael", "audio_pcm_sink_init")
	private static function _init(sampleRate:Int, channels:Int, bufferFrames:Int):PcmSink {
		return null;
	}

	@:hlNative("bael", "audio_pcm_sink_write_float_checked")
	private function _writeFloat(bytes:hl.Bytes, byteLength:Int, frames:Int):Int {
		return 0;
	}

	@:hlNative("bael", "audio_pcm_sink_buffered_frames")
	public function getBufferedFrames():Int {
		return 0;
	}

	@:hlNative("bael", "audio_pcm_sink_played_frames")
	public function getPlayedFrames():Float {
		return 0;
	}

	/**
		Returns the number of playback callbacks that needed silence due to an underrun.
		Paused callbacks are excluded. The count is cumulative for the sink's lifetime.
	**/
	@:hlNative("bael", "audio_pcm_sink_underrun_count")
	public function getUnderrunCount():Float {
		return 0;
	}

	/**
		Returns the total number of missing PCM frames replaced with silence during playback.
	**/
	@:hlNative("bael", "audio_pcm_sink_underrun_frames")
	public function getUnderrunFrames():Float {
		return 0;
	}

	/**
		Changes playback state at the next audio callback boundary.
	**/
	@:hlNative("bael", "audio_pcm_sink_pause")
	public function pause(paused:Bool):Void {}

	/**
		Discards queued audio and resets the playback position. This stops and restarts
		the playback device on the calling thread and may wait for the current audio fragment.
	**/
	@:hlNative("bael", "audio_pcm_sink_flush")
	public function flush():Void {}

	@:allow(bael.audio.BufferedStream)
	@:hlNative("bael", "audio_pcm_sink_fill_stream")
	private function fillStream(decoder:StreamDecoder, start:Int, maxFrames:Int, ended:hl.Ref<Int>):Int {
		return -1;
	}

	@:allow(bael.audio.BufferedStream)
	@:hlNative("bael", "audio_pcm_sink_reset")
	private function reset():Bool {
		return false;
	}

	@:hlNative("bael", "audio_pcm_sink_set_volume")
	public function setVolume(volume:Float):Void {}
}

private typedef PcmSinkImpl = hl.Abstract<"ma_pcm_sink_handle">;

// ─── SoundGroup ──────────────────────────────────────────────────────────────

/**
	A group of sounds that can be controlled together.
**/
@:hlNative("bael", "audio_sound_group_")
abstract SoundGroup(SoundGroupImpl) from SoundGroupImpl to SoundGroupImpl {
	/**
		The volume of the sound group (0.0 to 1.0).
	**/
	public var volume(get, set):Float;

	/**
		The pan of the sound group (-1.0 to 1.0).
	**/
	public var pan(get, set):Float;

	/**
		The pan mode of the sound group (Balance or Pan).
	**/
	public var panMode(get, set):PanMode;

	/**
		The pitch of the sound group (1.0 is normal).
	**/
	public var pitch(get, set):Float;

	/**
		Whether spatialization is enabled for the sound group.
	**/
	public var spatializationEnabled(get, set):Bool;

	/**
		Creates a new sound group, optionally attached to a parent group.
	**/
	public inline function new(?parent:SoundGroup) {
		this = _init(parent);
	}

	/**
		Disposes of the sound group.
	**/
	@:hlNative("bael", "audio_sound_group_dispose")
	public function dispose():Void {}

	/**
		Starts playback of all sounds in the group.
	**/
	@:hlNative("bael", "audio_sound_group_start")
	public function start():Bool {
		return false;
	}

	/**
		Stops playback of all sounds in the group.
	**/
	@:hlNative("bael", "audio_sound_group_stop")
	public function stop():Bool {
		return false;
	}

	@:hlNative("bael", "audio_sound_group_init")
	private static function _init(?parent:SoundGroup):SoundGroup {
		return null;
	}

	@:hlNative("bael", "audio_sound_group_get_volume")
	private function get_volume():Float {
		return 0;
	}

	@:hlNative("bael", "audio_sound_group_set_volume")
	private function set_volume(v:Float):Float {
		return 0;
	}

	@:hlNative("bael", "audio_sound_group_get_pan")
	private function get_pan():Float {
		return 0;
	}

	@:hlNative("bael", "audio_sound_group_set_pan")
	private function set_pan(v:Float):Float {
		return 0;
	}

	@:hlNative("bael", "audio_sound_group_get_pan_mode")
	private function get_panMode():PanMode {
		return Balance;
	}

	@:hlNative("bael", "audio_sound_group_set_pan_mode")
	private function set_panMode(v:PanMode):PanMode {
		return v;
	}

	@:hlNative("bael", "audio_sound_group_get_pitch")
	private function get_pitch():Float {
		return 0;
	}

	@:hlNative("bael", "audio_sound_group_set_pitch")
	private function set_pitch(v:Float):Float {
		return 0;
	}

	@:hlNative("bael", "audio_sound_group_get_spatialization_enabled")
	private function get_spatializationEnabled():Bool {
		return false;
	}

	@:hlNative("bael", "audio_sound_group_set_spatialization_enabled")
	private function set_spatializationEnabled(v:Bool):Bool {
		return v;
	}

	/**
		Sets the world position of the sound group.
	**/
	@:hlNative("bael", "audio_sound_group_set_position")
	public function setPosition(x:Float, y:Float, z:Float):Void {}

	/**
		Sets the world velocity of the sound group.
	**/
	@:hlNative("bael", "audio_sound_group_set_velocity")
	public function setVelocity(x:Float, y:Float, z:Float):Void {}
}

private typedef SoundGroupImpl = hl.Abstract<"ma_group_handle">;

// ─── Sound ──────────────────────────────────────────────────────────────

/**
	An instance of a sound that can be played.
**/
@:hlNative("bael", "audio_sound_")
abstract Sound(SoundImpl) from SoundImpl to SoundImpl {
	/**
		The volume of the sound (0.0 to 1.0).
	**/
	public var volume(get, set):Float;

	/**
		The pan of the sound (-1.0 to 1.0).
	**/
	public var pan(get, set):Float;

	/**
		The pan mode of the sound (Balance or Pan).
	**/
	public var panMode(get, set):PanMode;

	/**
		The pitch of the sound (1.0 is normal).
	**/
	public var pitch(get, set):Float;

	/**
		Whether spatialization is enabled for the sound.
	**/
	public var spatializationEnabled(get, set):Bool;

	/**
		Sets the world position of the sound.
	**/
	@:hlNative("bael", "audio_sound_set_position")
	public function setPosition(x:Float, y:Float, z:Float):Void {}

	/**
		Sets the world velocity of the sound.
	**/
	@:hlNative("bael", "audio_sound_set_velocity")
	public function setVelocity(x:Float, y:Float, z:Float):Void {}

	/**
		The estimated audible position in milliseconds. Assigning this value seeks the source.
	**/
	public var time(get, set):Float;

	/**
		The estimated audible position in seconds. Assigning this value seeks the source.
	**/
	public var timeSeconds(get, set):Float;

	/**
		The total duration of the sound in milliseconds.
	**/
	public var duration(get, never):Float;

	/**
		The total duration of the sound in seconds.
	**/
	public var durationSeconds(get, never):Float;

	/**
		The total length of the sound in samples.
	**/
	public var lengthSamples(get, never):Int;

	/**
		Creates a new sound from a buffer, optionally attached to a group.
	**/
	public inline function new(buffer:Buffer, ?parent:SoundGroup) {
		this = _init(buffer, parent);
	}

	/**
		Creates a new sound from a stream decoder, optionally attached to a group.
		A decoder can only be attached to one sound at a time. Dispose that sound before decoding directly from the stream.
	**/
	public static inline function fromStream(stream:StreamDecoder, ?parent:SoundGroup):Sound {
		return _initStream(stream, parent);
	}

	/**
		Disposes of the sound.
	**/
	@:hlNative("bael", "audio_sound_dispose")
	public function dispose():Void {}

	/**
		Starts playback of the sound.
	**/
	@:hlNative("bael", "audio_sound_start")
	public function start():Bool {
		return false;
	}

	/**
		Stops playback of the sound.
	**/
	@:hlNative("bael", "audio_sound_stop")
	public function stop():Bool {
		return false;
	}

	/** Arms playback at an absolute engine frame. The sound must be inactive. **/
	public inline function startAtFrame(frame:Int64):Bool {
		return _scheduleFrame(frame, true);
	}

	/** Stops an armed sound at an absolute engine frame. This does not fire onComplete. **/
	public inline function stopAtFrame(frame:Int64):Bool {
		return _scheduleFrame(frame, false);
	}

	public inline function startAtSeconds(seconds:Float):Bool {
		return _scheduleSeconds(seconds, true);
	}

	public inline function stopAtSeconds(seconds:Float):Bool {
		return _scheduleSeconds(seconds, false);
	}

	public inline function startAtMilliseconds(milliseconds:Float):Bool {
		return startAtSeconds(milliseconds / 1000.0);
	}

	public inline function stopAtMilliseconds(milliseconds:Float):Bool {
		return stopAtSeconds(milliseconds / 1000.0);
	}

	@:hlNative("bael", "audio_sound_schedule_frame")
	private function _scheduleFrame(frame:Int64, start:Bool):Bool {
		return false;
	}

	@:hlNative("bael", "audio_sound_schedule_seconds")
	private function _scheduleSeconds(seconds:Float, start:Bool):Bool {
		return false;
	}

	/** Source PCM position consumed by the mixer, expressed in seconds. **/
	@:hlNative("bael", "audio_sound_get_mixed_time_seconds")
	public function getMixedTimeSeconds():Float {
		return 0.0;
	}

	/** Estimated audible source position in seconds. Equivalent to timeSeconds. **/
	public inline function getEstimatedAudibleTimeSeconds():Float {
		return timeSeconds;
	}

	/**
		Sets a callback to be called by Miniaudio.update() when playback completes.
		Clear the callback or dispose the sound to release a callback that captures this sound.
	**/
	@:hlNative("bael", "audio_sound_set_end_callback")
	public function setOnComplete(callback:Void -> Void):Void {}

	/**
		Clears the completion callback.
	**/
	@:hlNative("bael", "audio_sound_clear_end_callback")
	public function clearOnComplete():Void {}

	/**
		Seeks to a specific sample position.
	**/
	@:hlNative("bael", "audio_sound_seek_samples")
	public function seekSamples(v:Int):Int {
		return v;
	}

	/**
		Seeks to a specific position in milliseconds.
	**/
	@:hlNative("bael", "audio_sound_seek_milliseconds")
	public function seek(v:Float):Float {
		return v;
	}

	/**
		Seeks to a specific position in seconds.
	**/
	@:hlNative("bael", "audio_sound_seek_seconds")
	public function seekSeconds(v:Float):Float {
		return v;
	}

	/**
		Seeks to a specific position in milliseconds.
	**/
	@:hlNative("bael", "audio_sound_seek_milliseconds")
	public function seekMs(v:Float):Float {
		return v;
	}

	@:hlNative("bael", "audio_sound_set_time")
	private function _setTime(v:Float):Float {
		return v;
	}

	@:hlNative("bael", "audio_sound_get_time_seconds")
	private function _getTimeSeconds():Float {
		return 0;
	}

	@:hlNative("bael", "audio_sound_set_time_seconds")
	private function _setTimeSeconds(v:Float):Float {
		return v;
	}

	@:hlNative("bael", "audio_sound_get_cursor_samples")
	public function getCursorSamples():Int {
		return 0;
	}

	@:hlNative("bael", "audio_sound_is_playing")
	public function isPlaying():Bool {
		return false;
	}

	@:hlNative("bael", "audio_sound_init")
	@:noCompletion
	private static function _init(buffer:Buffer, ?parent:SoundGroup):Sound {
		return null;
	}

	@:hlNative("bael", "audio_sound_init_stream")
	@:noCompletion
	private static function _initStream(stream:StreamDecoder, ?parent:SoundGroup):Sound {
		return null;
	}

	@:hlNative("bael", "audio_sound_get_volume")
	@:noCompletion
	private function get_volume():Float {
		return 0;
	}

	@:hlNative("bael", "audio_sound_set_volume")
	@:noCompletion
	private function set_volume(v:Float):Float {
		return 0;
	}

	@:hlNative("bael", "audio_sound_get_pan")
	@:noCompletion
	private function get_pan():Float {
		return 0;
	}

	@:hlNative("bael", "audio_sound_set_pan")
	@:noCompletion
	private function set_pan(v:Float):Float {
		return 0;
	}

	@:hlNative("bael", "audio_sound_get_pan_mode")
	@:noCompletion
	private function get_panMode():PanMode {
		return Balance;
	}

	@:hlNative("bael", "audio_sound_set_pan_mode")
	@:noCompletion
	private function set_panMode(v:PanMode):PanMode {
		return v;
	}

	@:hlNative("bael", "audio_sound_get_pitch")
	@:noCompletion
	private function get_pitch():Float {
		return 0;
	}

	@:hlNative("bael", "audio_sound_set_pitch")
	@:noCompletion
	private function set_pitch(v:Float):Float {
		return 0;
	}

	@:hlNative("bael", "audio_sound_get_spatialization_enabled")
	@:noCompletion
	private function get_spatializationEnabled():Bool {
		return false;
	}

	@:hlNative("bael", "audio_sound_set_spatialization_enabled")
	@:noCompletion
	private function set_spatializationEnabled(v:Bool):Bool {
		return v;
	}

	@:hlNative("bael", "audio_sound_get_time")
	@:noCompletion
	private function get_time():Float {
		return 0;
	}

	@:noCompletion
	private function set_time(v:Float):Float {
		return _setTime(v);
	}

	@:noCompletion
	private function get_timeSeconds():Float {
		return _getTimeSeconds();
	}

	@:noCompletion
	private function set_timeSeconds(v:Float):Float {
		return _setTimeSeconds(v);
	}

	@:hlNative("bael", "audio_sound_get_duration")
	@:noCompletion
	private function get_duration():Float {
		return 0;
	}

	@:hlNative("bael", "audio_sound_get_duration_seconds")
	@:noCompletion
	private function get_durationSeconds():Float {
		return 0;
	}

	@:hlNative("bael", "audio_sound_get_length_samples")
	@:noCompletion
	private function get_lengthSamples():Int {
		return 0;
	}
}

private typedef SoundImpl = hl.Abstract<"ma_sound_handle">;

// ─── StreamDecoder ──────────────────────────────────────────────────────────────

/**
	A decoder for streaming audio from memory.
**/
@:hlNative("bael", "audio_stream_")
abstract StreamDecoder(StreamDecoderImpl) from StreamDecoderImpl to StreamDecoderImpl {
	/**
		The number of audio channels.
	**/
	public var channels(get, never):Int;

	/**
		The sample rate in Hz.
	**/
	public var sampleRate(get, never):Int;

	/**
		The total number of samples in the stream.
	**/
	public var samples(get, never):Int;

	/**
		Opens a new stream decoder from the provided audio file bytes.
	**/
	public static inline function open(bytes:Bytes):StreamDecoder {
		return _open(bytes, bytes.length);
	}

	@:hlNative("bael", "audio_stream_open")
	private static function _open(bytes:hl.Bytes, size:Int):StreamDecoder {
		return null;
	}

	/**
		Opens a new stream decoder using a random-access reader.
	**/
	public static function fromReader(onRead:(Int, Int) -> Bytes, fullSize:Int):StreamDecoder {
		return _fromReader((offset:Int, length:Int, data:hl.Bytes) -> {
			try {
				var bytes = onRead(offset, length);

				if (bytes == null || bytes.length < length)
					return -1;

				data.blit(0, hl.Bytes.fromBytes(bytes), 0, length);

				return 0;
			} catch (_:Dynamic) {
				return -1;
			}
		}, fullSize);
	}

	@:hlNative("bael", "audio_stream_open_reader")
	private static function _fromReader(onRead:(Int, Int, hl.Bytes) -> Int, fullSize:Int):StreamDecoder {
		return null;
	}

	/**
		Opens a new stream decoder from the provided audio file path.
	**/
	public static inline function fromFile(path:String):StreamDecoder {
		return _fromFile(@:privateAccess path.bytes);
	}

	@:hlNative("bael", "audio_stream_open_file")
	private static function _fromFile(path:hl.Bytes):StreamDecoder {
		return null;
	}

	/**
		Disposes of the stream decoder.
	**/
	@:hlNative("bael", "audio_stream_dispose")
	public function dispose():Void {}

	/**
		Decodes interleaved float PCM and returns the number of frames written.
		outPos is a byte offset aligned to four bytes. sampleStart and sampleCount are frame counts.
		Pass the next unread frame to continue without seeking. Requests stop at the end of the stream.
		Invalid arguments and overlapping use return zero.
	**/
	public inline function decode(out:Bytes, outPos:Int, sampleStart:Int, sampleCount:Int):Int {
		return _decode(out == null ? null : out.getData(), out == null ? 0 : out.length, outPos, sampleStart, sampleCount);
	}

	@:hlNative("bael", "audio_stream_decode")
	private function _decode(out:hl.Bytes, outSize:Int, outPos:Int, sampleStart:Int, sampleCount:Int):Int {
		return 0;
	}

	@:hlNative("bael", "audio_stream_channels")
	private function get_channels():Int {
		return 0;
	}

	@:hlNative("bael", "audio_stream_sample_rate")
	private function get_sampleRate():Int {
		return 0;
	}

	@:hlNative("bael", "audio_stream_samples")
	private function get_samples():Int {
		return 0;
	}
}

private typedef StreamDecoderImpl = hl.Abstract<"ma_stream_decoder">;

// ─── Miniaudio ──────────────────────────────────────────────────────────────

/**
	The main interface for the miniaudio library.
**/
@:hlNative("bael", "audio_")
class Miniaudio {
	/** Initializes the miniaudio engine with the default playback settings. **/
	@:hlNative("bael", "audio_init")
	public static function init():Bool {
		return false;
	}

	/**
		Initializes the engine with playback requests. If a request fails,
		the engine retries with its default settings.
	**/
	public static function initWithConfig(config:EngineConfig):Bool {
		if (config == null)
			return init();

		return _initConfig(config.sampleRate == null ? 0 : config.sampleRate, config.channels == null ? 0 : config.channels, config.periodFrames == null ? 0 : config.periodFrames, config.lowLatency != false);
	}

	@:hlNative("bael", "audio_init_config")
	private static function _initConfig(sampleRate:Int, channels:Int, periodFrames:Int, lowLatency:Bool):Bool {
		return false;
	}

	/**
		Uninitializes the miniaudio engine.
	**/
	@:hlNative("bael", "audio_uninit")
	public static function uninit():Void {}

	/**
		Dispatches completion callbacks and returns the number dispatched.
		Call regularly, such as once per frame. A call from a completion callback returns zero.
	**/
	@:hlNative("bael", "audio_update")
	public static function update():Int {
		return 0;
	}

	/**
		Triggers miniaudio garbage collection.
	**/
	@:hlNative("bael", "audio_gc")
	public static function gc():Void {}

	/**
		Sets the position of the listener.
	**/
	@:hlNative("bael", "audio_listener_set_position")
	public static function setListenerPosition(index:Int, x:Float, y:Float, z:Float):Void {}

	/**
		Sets the direction of the listener.
	**/
	@:hlNative("bael", "audio_listener_set_direction")
	public static function setListenerDirection(index:Int, x:Float, y:Float, z:Float):Void {}

	/**
		Sets the world up vector of the listener.
	**/
	@:hlNative("bael", "audio_listener_set_world_up")
	public static function setListenerWorldUp(index:Int, x:Float, y:Float, z:Float):Void {}

	/** Absolute 64-bit frame clock of the engine mixer. Resets when the engine is opened. **/
	@:hlNative("bael", "audio_engine_get_time_frames")
	public static function getEngineTimeFrames():Int64 {
		return 0;
	}

	/** Engine mixing sample rate in frames per second. **/
	@:hlNative("bael", "audio_engine_get_sample_rate")
	public static function getEngineSampleRate():Int {
		return 0;
	}

	/** Engine frame clock expressed in seconds, with sub-millisecond precision. **/
	@:hlNative("bael", "audio_engine_get_time_seconds")
	public static function getEngineTimeSeconds():Float {
		return 0.0;
	}

	/** Sets the measured mix-to-output delay in seconds. Pass null to restore the default estimate. **/
	public static function setOutputLatencyCalibrationSeconds(seconds:Null<Float>):Bool {
		return _setOutputLatencyCalibration(seconds == null ? 0.0 : seconds, seconds != null);
	}

	@:hlNative("bael", "audio_engine_set_output_latency_calibration")
	private static function _setOutputLatencyCalibration(seconds:Float, enabled:Bool):Bool {
		return false;
	}

	/**
		Returns the playback device settings captured at engine initialization.
		Returns null when the engine is uninitialized.
	**/
	public static function getPlaybackDeviceInfo():Null<PlaybackDeviceInfo> {
		final fields = new hl.NativeArray<Int>(8);
		var backend:hl.Bytes = null;
		var name:hl.Bytes = null;

		if (!_getPlaybackDeviceInfo(fields, new hl.Ref(backend), new hl.Ref(name)))
			return null;

		final sampleRate = fields[0];
		final periodFrames = fields[2];
		final periodCount = fields[3];
		final periodMilliseconds = sampleRate > 0 ? 1000.0 * periodFrames / sampleRate : 0.0;
		final isNullBackend = fields[7] != 0;

		return {
			backend: @:privateAccess String.fromUTF8(backend),
			name: name == null ? null : @:privateAccess String.fromUTF8(name),
			sampleRate: sampleRate,
			channels: fields[1],
			engineSampleRate: fields[4],
			engineChannels: fields[5],
			periodFrames: periodFrames,
			periodCount: periodCount,
			periodMilliseconds: periodMilliseconds,
			estimatedOutputLatencyMilliseconds: !isNullBackend
			&& periodCount > 0
			&& periodMilliseconds > 0 ? periodCount * periodMilliseconds : null,
			usedDefaults: fields[6] != 0,
			isNullBackend: isNullBackend,
		};
	}

	@:hlNative("bael", "audio_device_get_playback_info")
	private static function _getPlaybackDeviceInfo(fields:hl.NativeArray<Int>, backend:hl.Ref<hl.Bytes>, name:hl.Ref<hl.Bytes>):Bool {
		return false;
	}

	/**
		Legacy accessor for the backend's audio period duration in milliseconds.
		Use getPlaybackDeviceInfo() for separate period and buffering diagnostics.
	**/
	@:hlNative("bael", "audio_device_get_playback_latency")
	public static function getPlaybackLatency():Float {
		return 0.0;
	}

	/**
		Decodes the provided audio file bytes into floating-point PCM data.
	**/
	public static inline function decodeToPCMFloat(bytes:Bytes):DecodedAudio {
		return decodePCM(bytes, true);
	}

	/**
		Decodes the provided audio file bytes into 16-bit integer PCM data.
	**/
	public static inline function decodeToPCM16(bytes:Bytes):DecodedAudio {
		return decodePCM(bytes, false);
	}

	private static inline function decodePCM(bytes:Bytes, floatFormat:Bool):DecodedAudio {
		var channels = 0;
		var sampleRate = 0;
		var samples = 0;
		final decoded = _decodePCM(bytes == null ? null : bytes.getData(), bytes == null ? 0 : bytes.length, floatFormat, new hl.Ref(channels), new hl.Ref(sampleRate), new hl.Ref(samples));

		if (decoded == null)
			return null;

		return {
			bytes: @:privateAccess new Bytes(decoded, samples * channels * (floatFormat ? 4 : 2)),
			channels: channels,
			sampleRate: sampleRate,
			samples: samples,
			floatFormat: floatFormat,
		};
	}

	/**
		Returns the last miniaudio result reported on the calling thread.
	**/
	public static inline function describeLastError():String {
		return @:privateAccess String.fromUTF8(_describeLastError());
	}

	@:hlNative("bael", "audio_describe_last_error")
	@:noCompletion
	private static function _describeLastError():hl.Bytes {
		return null;
	}

	@:hlNative("bael", "audio_decode_pcm")
	@:noCompletion
	private static function _decodePCM(bytes:hl.Bytes, size:Int, floatFormat:Bool, channels:hl.Ref<Int>, sampleRate:hl.Ref<Int>, samples:hl.Ref<Int>):hl.Bytes {
		return null;
	}
}
