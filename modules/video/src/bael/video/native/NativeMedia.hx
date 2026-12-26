package bael.video.native;

import haxe.io.Bytes;
import bael.video.VideoDecodeMode;
import bael.video.MediaBuildInfo;
import bael.video.VideoPixelFormat;
import bael.video.VideoColorSpace;
import bael.video.VideoColorRange;

private typedef NativeHandleData = hl.Abstract<"bael_video_decoder">;
private typedef NativeFrameData = hl.Abstract<"bael_video_frame">;
private typedef NativeAudioChunkData = hl.Abstract<"bael_video_audio_chunk">;

@:noDoc
abstract NativeHandle(NativeHandleData) from NativeHandleData to NativeHandleData {}

@:noDoc
abstract NativeFrame(NativeFrameData) from NativeFrameData to NativeFrameData {}

@:noDoc
abstract NativeAudioChunk(NativeAudioChunkData) from NativeAudioChunkData to NativeAudioChunkData {}

@:hlNative("bael", "video_")
@:noDoc
class NativeMedia {
	public static function buildInfo():MediaBuildInfo {
		return {
			distribution: @:privateAccess String.fromUTF8(_buildDistribution()),
			staticFFmpeg: _buildFFmpegStatic(),
			ffmpegVersion: @:privateAccess String.fromUTF8(_buildFFmpegVersion()),
			ffmpegConfiguration: @:privateAccess String.fromUTF8(_buildFFmpegConfiguration()),
			ffmpegLicense: @:privateAccess String.fromUTF8(_buildFFmpegLicense())
		};
	}

	@:hlNative("bael", "video_build_distribution")
	static function _buildDistribution():hl.Bytes {
		return null;
	}

	@:hlNative("bael", "video_build_ffmpeg_static")
	static function _buildFFmpegStatic():Bool {
		return false;
	}

	@:hlNative("bael", "video_build_ffmpeg_version")
	static function _buildFFmpegVersion():hl.Bytes {
		return null;
	}

	@:hlNative("bael", "video_build_ffmpeg_configuration")
	static function _buildFFmpegConfiguration():hl.Bytes {
		return null;
	}

	@:hlNative("bael", "video_build_ffmpeg_license")
	static function _buildFFmpegLicense():hl.Bytes {
		return null;
	}

	public static inline function open(path:String, decodeMode:VideoDecodeMode = Software, allowHardwareFallback = true, preferNativePixelFormat = true):NativeHandle {
		final bytes = Bytes.ofString(path + "\x00");
		return decodeMode == Software
			&& allowHardwareFallback
			&& preferNativePixelFormat ? _open(@:privateAccess bytes.b) : _openWithOptions(@:privateAccess bytes.b, decodeMode, allowHardwareFallback, preferNativePixelFormat);
	}

	public static inline function openBytes(path:String, bytes:Bytes, decodeMode:VideoDecodeMode = Software, allowHardwareFallback = true, preferNativePixelFormat = true):NativeHandle {
		final pathBytes = Bytes.ofString(path + "\x00");
		return decodeMode == Software
			&& allowHardwareFallback
			&& preferNativePixelFormat ? _openBytes(@:privateAccess pathBytes.b, @:privateAccess bytes.b, bytes.length) : _openBytesWithOptions(@:privateAccess pathBytes.b, @:privateAccess bytes.b, bytes.length, decodeMode, allowHardwareFallback,
				preferNativePixelFormat);
	}

	public static function openReader(read:(Bytes, Int, Int)->Int, size:Int, decodeMode:VideoDecodeMode, allowHardwareFallback:Bool, preferNativePixelFormat:Bool):NativeHandle {
		final name = Bytes.ofString("resource\x00");

		return _openReaderWithOptions(name.getData(), (offset, length, out) -> {
			try {
				final count = read(@:privateAccess new Bytes(out, length), offset, length);
				return count > length ? -1 : count;
			} catch (error) {
				return -1;
			}
		}, size, decodeMode, allowHardwareFallback, preferNativePixelFormat);
	}

	@:hlNative("bael", "video_open_reader_with_options")
	static function _openReaderWithOptions(path:hl.Bytes, reader:(Int, Int, hl.Bytes)->Int, size:Int, decodeMode:Int, allowHardwareFallback:Bool, preferNativePixelFormat:Bool):NativeHandle {
		return null;
	}

	@:hlNative("bael", "video_open")
	static function _open(path:hl.Bytes):NativeHandle {
		return null;
	}

	@:hlNative("bael", "video_open_with_options")
	static function _openWithOptions(path:hl.Bytes, decodeMode:Int, allowHardwareFallback:Bool, preferNativePixelFormat:Bool):NativeHandle {
		return null;
	}

	@:hlNative("bael", "video_open_bytes")
	static function _openBytes(path:hl.Bytes, bytes:hl.Bytes, size:Int):NativeHandle {
		return null;
	}

	@:hlNative("bael", "video_open_bytes_with_options")
	static function _openBytesWithOptions(path:hl.Bytes, bytes:hl.Bytes, size:Int, decodeMode:Int, allowHardwareFallback:Bool, preferNativePixelFormat:Bool):NativeHandle {
		return null;
	}

	@:hlNative("bael", "video_close")
	public static function close(handle:NativeHandle):Void {}

	@:hlNative("bael", "video_cancel")
	public static function cancel(handle:NativeHandle):Void {}

	public static inline function decoderError(handle:NativeHandle):String {
		return @:privateAccess String.fromUTF8(_decoderError(handle));
	}

	@:hlNative("bael", "video_decoder_error")
	static function _decoderError(handle:NativeHandle):hl.Bytes {
		return null;
	}

	@:hlNative("bael", "video_decode")
	public static function decode(handle:NativeHandle):Int {
		return 0;
	}

	@:hlNative("bael", "video_play")
	public static function play(handle:NativeHandle):Void {}

	@:hlNative("bael", "video_pause")
	public static function pause(handle:NativeHandle, paused:Bool):Void {}

	@:hlNative("bael", "video_stop")
	public static function stop(handle:NativeHandle):Void {}

	@:hlNative("bael", "video_seek")
	public static function seek(handle:NativeHandle, seconds:Float):Bool {
		return false;
	}

	@:hlNative("bael", "video_duration")
	public static function duration(handle:NativeHandle):Float {
		return 0;
	}

	@:hlNative("bael", "video_width")
	public static function width(handle:NativeHandle):Int {
		return 0;
	}

	@:hlNative("bael", "video_height")
	public static function height(handle:NativeHandle):Int {
		return 0;
	}

	@:hlNative("bael", "video_fps")
	public static function fps(handle:NativeHandle):Float {
		return 0;
	}

	@:hlNative("bael", "video_has_audio")
	public static function hasAudio(handle:NativeHandle):Bool {
		return false;
	}

	@:hlNative("bael", "video_hardware_decode_active")
	public static function hardwareDecodeActive(handle:NativeHandle):Bool {
		return false;
	}

	@:hlNative("bael", "video_video_queue_size")
	public static function videoQueueSize(handle:NativeHandle):Int {
		return 0;
	}

	@:hlNative("bael", "video_audio_queue_frames")
	public static function audioQueueFrames(handle:NativeHandle):Int {
		return 0;
	}

	@:hlNative("bael", "video_eof")
	public static function eof(handle:NativeHandle):Bool {
		return false;
	}

	public static inline function hardwareDecodeBackend(handle:NativeHandle):String {
		return @:privateAccess String.fromUTF8(_hardwareDecodeBackend(handle));
	}

	@:hlNative("bael", "video_hardware_decode_backend")
	static function _hardwareDecodeBackend(handle:NativeHandle):hl.Bytes {
		return null;
	}

	@:hlNative("bael", "video_sample_rate")
	public static function sampleRate(handle:NativeHandle):Int {
		return 0;
	}

	@:hlNative("bael", "video_channels")
	public static function channels(handle:NativeHandle):Int {
		return 0;
	}

	public static inline function videoCodec(handle:NativeHandle):String {
		return @:privateAccess String.fromUTF8(_videoCodec(handle));
	}

	public static inline function audioCodec(handle:NativeHandle):String {
		return @:privateAccess String.fromUTF8(_audioCodec(handle));
	}

	public static inline function lastError():String {
		return @:privateAccess String.fromUTF8(_lastError());
	}

	@:hlNative("bael", "video_video_codec")
	static function _videoCodec(handle:NativeHandle):hl.Bytes {
		return null;
	}

	@:hlNative("bael", "video_audio_codec")
	static function _audioCodec(handle:NativeHandle):hl.Bytes {
		return null;
	}

	@:hlNative("bael", "video_last_error")
	static function _lastError():hl.Bytes {
		return null;
	}

	@:hlNative("bael", "video_get_video_frame")
	public static function getVideoFrame(handle:NativeHandle):NativeFrame {
		return null;
	}

	@:hlNative("bael", "video_release_video_frame")
	public static function releaseVideoFrame(handle:NativeHandle, frame:NativeFrame):Void {}

	@:hlNative("bael", "video_frame_pts")
	public static function framePts(frame:NativeFrame):Float {
		return 0;
	}

	@:hlNative("bael", "video_frame_format")
	static function frameFormatIndex(frame:NativeFrame):Int {
		return 0;
	}

	public static function frameFormat(frame:NativeFrame):VideoPixelFormat {
		return switch frameFormatIndex(frame) {
			case 1: YUV420P;
			case 2: NV12;
			case 3: P010;
			default: RGBA;
		}
	}

	@:hlNative("bael", "video_frame_color_space")
	public static function frameColorSpace(frame:NativeFrame):VideoColorSpace {
		return Unspecified;
	}

	@:hlNative("bael", "video_frame_color_range")
	public static function frameColorRange(frame:NativeFrame):VideoColorRange {
		return Unspecified;
	}

	@:hlNative("bael", "video_frame_width")
	public static function frameWidth(frame:NativeFrame):Int {
		return 0;
	}

	@:hlNative("bael", "video_frame_height")
	public static function frameHeight(frame:NativeFrame):Int {
		return 0;
	}

	@:hlNative("bael", "video_frame_plane_count")
	public static function framePlaneCount(frame:NativeFrame):Int {
		return 0;
	}

	@:hlNative("bael", "video_frame_plane_width")
	public static function framePlaneWidth(frame:NativeFrame, plane:Int):Int {
		return 0;
	}

	@:hlNative("bael", "video_frame_plane_height")
	public static function framePlaneHeight(frame:NativeFrame, plane:Int):Int {
		return 0;
	}

	@:hlNative("bael", "video_frame_stride")
	public static function frameStride(frame:NativeFrame, plane:Int):Int {
		return 0;
	}

	@:hlNative("bael", "video_frame_plane_size")
	public static function framePlaneSize(frame:NativeFrame, plane:Int):Int {
		return 0;
	}

	@:hlNative("bael", "video_frame_plane")
	static function _framePlane(frame:NativeFrame, plane:Int):hl.Bytes {
		return null;
	}

	public static function framePlane(frame:NativeFrame, plane:Int):Bytes {
		final size = framePlaneSize(frame, plane);
		final bytes = _framePlane(frame, plane);
		return bytes == null ? null : @:privateAccess new Bytes(bytes, size);
	}

	@:hlNative("bael", "video_get_audio_samples")
	public static function getAudioSamples(handle:NativeHandle, maxFrames:Int):NativeAudioChunk {
		return null;
	}

	@:hlNative("bael", "video_release_audio_samples")
	public static function releaseAudioSamples(handle:NativeHandle, chunk:NativeAudioChunk):Void {}

	@:hlNative("bael", "video_audio_chunk_frames")
	public static function audioChunkFrames(chunk:NativeAudioChunk):Int {
		return 0;
	}

	@:hlNative("bael", "video_audio_chunk_size")
	public static function audioChunkSize(chunk:NativeAudioChunk):Int {
		return 0;
	}

	@:hlNative("bael", "video_audio_chunk_bytes")
	static function _audioChunkBytes(chunk:NativeAudioChunk):hl.Bytes {
		return null;
	}

	public static function audioChunkBytes(chunk:NativeAudioChunk):Bytes {
		final size = audioChunkSize(chunk);
		final bytes = _audioChunkBytes(chunk);
		return bytes == null ? null : @:privateAccess new Bytes(bytes, size);
	}
}
