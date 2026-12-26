#include "bael_video.h"
#include "media_decoder.h"

#include <libavutil/avutil.h>
#include <limits.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

static HL_THREAD_VAR char globalLastError[1024];

typedef struct DecoderHandle {
	void (*finalize)(struct DecoderHandle*);
	MediaDecoder* decoder;
	vclosure* reader;
} DecoderHandle;

typedef struct FrameHandle {
	void (*finalize)(struct FrameHandle*);
	BaelVideoFrame* frame;
} FrameHandle;

typedef struct AudioHandle {
	void (*finalize)(struct AudioHandle*);
	BaelVideoAudioChunk* chunk;
} AudioHandle;

static void save_error(MediaDecoder* decoder) {
	snprintf(globalLastError, sizeof(globalLastError), "%s", decoder != NULL ? media_decoder_get_last_error(decoder) : "Media decoder allocation failed");
}

static void decoder_finalize(DecoderHandle* handle) {
	if (handle == NULL || handle->decoder == NULL)
		return;
	media_decoder_destroy(handle->decoder);
	handle->decoder = NULL;
	if (handle->reader != NULL) {
#ifdef hl_gc_write_barrier
		hl_gc_write_barrier(&handle->reader);
#endif
		hl_remove_root(&handle->reader);
		handle->reader = NULL;
	}
}

static DecoderHandle* new_decoder(MediaDecoder* decoder) {
	DecoderHandle* handle = (DecoderHandle*)hl_gc_alloc_finalizer(sizeof(*handle));
	memset(handle, 0, sizeof(*handle));
	handle->decoder = decoder;
	handle->finalize = decoder_finalize;
	return handle;
}

static void frame_finalize(FrameHandle* handle) {
	if (handle != NULL && handle->frame != NULL) {
		bael_video_frame_free(handle->frame);
		free(handle->frame);
		handle->frame = NULL;
	}
}

static void audio_finalize(AudioHandle* handle) {
	if (handle != NULL && handle->chunk != NULL) {
		bael_video_audio_chunk_free(handle->chunk);
		free(handle->chunk);
		handle->chunk = NULL;
	}
}

static int read_resource(void* opaque, int offset, int size, uint8_t* buffer) {
	DecoderHandle* handle = opaque;
	if (hl_get_thread() == NULL)
		return -1;
	return hl_call3(int, handle->reader, int, offset, int, size, vbyte*, buffer);
}


const char* bael_video_get_distribution(void) {
	return BAEL_VIDEO_DISTRIBUTION;
}

bool bael_video_is_ffmpeg_static(void) {
	return BAEL_VIDEO_FFMPEG_STATIC != 0;
}

const char* bael_video_get_ffmpeg_version(void) {
	return av_version_info();
}

const char* bael_video_get_ffmpeg_configuration(void) {
	return avutil_configuration();
}

const char* bael_video_get_ffmpeg_license(void) {
	return avutil_license();
}

static bool size_fits_hl_bytes(size_t size) {
	return size <= INT_MAX;
}

HL_PRIM DecoderHandle* HL_NAME(open)(vbyte* path) {
	MediaDecoder* decoder = media_decoder_create();
	if (decoder == NULL) {
		save_error(NULL);
		return NULL;
	}
	if (!media_decoder_open(decoder, (const char*)path)) {
		save_error(decoder);
		media_decoder_destroy(decoder);
		return NULL;
	}
	return new_decoder(decoder);
}

HL_PRIM DecoderHandle* HL_NAME(open_with_options)(vbyte* path, int decodeMode, bool allowHardwareFallback, bool preferNativePixelFormat) {
	MediaDecoder* decoder = media_decoder_create();
	if (decoder == NULL) {
		save_error(NULL);
		return NULL;
	}
	media_decoder_set_video_options(decoder, (BaelVideoDecodeMode)decodeMode, allowHardwareFallback, preferNativePixelFormat);
	if (!media_decoder_open(decoder, (const char*)path)) {
		save_error(decoder);
		media_decoder_destroy(decoder);
		return NULL;
	}
	return new_decoder(decoder);
}

HL_PRIM DecoderHandle* HL_NAME(open_bytes)(vbyte* path, vbyte* bytes, int size) {
	MediaDecoder* decoder = media_decoder_create();
	if (decoder == NULL) {
		save_error(NULL);
		return NULL;
	}
	if (size < 0 || !media_decoder_open_bytes(decoder, (const char*)path, (const uint8_t*)bytes, (size_t)size)) {
		save_error(decoder);
		media_decoder_destroy(decoder);
		return NULL;
	}
	return new_decoder(decoder);
}

HL_PRIM DecoderHandle* HL_NAME(open_bytes_with_options)(vbyte* path, vbyte* bytes, int size, int decodeMode, bool allowHardwareFallback, bool preferNativePixelFormat) {
	MediaDecoder* decoder = media_decoder_create();
	if (decoder == NULL) {
		save_error(NULL);
		return NULL;
	}
	media_decoder_set_video_options(decoder, (BaelVideoDecodeMode)decodeMode, allowHardwareFallback, preferNativePixelFormat);
	if (size < 0 || !media_decoder_open_bytes(decoder, (const char*)path, (const uint8_t*)bytes, (size_t)size)) {
		save_error(decoder);
		media_decoder_destroy(decoder);
		return NULL;
	}
	return new_decoder(decoder);
}

HL_PRIM DecoderHandle* HL_NAME(open_reader_with_options)(vbyte* path, vclosure* reader, int size, int decodeMode, bool allowHardwareFallback, bool preferNativePixelFormat) {
	if (reader == NULL || size <= 0) {
		snprintf(globalLastError, sizeof(globalLastError), "Empty media resource");
		return NULL;
	}
	MediaDecoder* decoder = media_decoder_create();
	if (decoder == NULL) {
		save_error(NULL);
		return NULL;
	}
	DecoderHandle* handle = new_decoder(decoder);
	handle->reader = reader;
	hl_add_root(&handle->reader);
	media_decoder_set_video_options(decoder, (BaelVideoDecodeMode)decodeMode, allowHardwareFallback, preferNativePixelFormat);
	if (!media_decoder_open_reader(decoder, (const char*)path, read_resource, handle, size)) {
		save_error(decoder);
		decoder_finalize(handle);
		return NULL;
	}
	return handle;
}

HL_PRIM void HL_NAME(close)(DecoderHandle* handle) {
	decoder_finalize(handle);
}

HL_PRIM void HL_NAME(cancel)(DecoderHandle* handle) {
	if (handle != NULL)
		media_decoder_cancel(handle->decoder);
}

HL_PRIM int HL_NAME(decode)(DecoderHandle* handle) {
	MediaDecoder* decoder = handle != NULL ? handle->decoder : NULL;
	if (decoder == NULL)
		return 0;
	const int result = media_decoder_decode(decoder);
	if (result < 0)
		save_error(decoder);
	return result;
}

HL_PRIM void HL_NAME(play)(DecoderHandle* handle) {
	MediaDecoder* decoder = handle != NULL ? handle->decoder : NULL;
	if (decoder != NULL)
		media_decoder_play(decoder);
}

HL_PRIM void HL_NAME(pause)(DecoderHandle* handle, bool paused) {
	MediaDecoder* decoder = handle != NULL ? handle->decoder : NULL;
	if (decoder != NULL)
		media_decoder_pause(decoder, paused);
}

HL_PRIM void HL_NAME(stop)(DecoderHandle* handle) {
	MediaDecoder* decoder = handle != NULL ? handle->decoder : NULL;
	if (decoder != NULL)
		media_decoder_stop(decoder);
}

HL_PRIM bool HL_NAME(seek)(DecoderHandle* handle, double seconds) {
	MediaDecoder* decoder = handle != NULL ? handle->decoder : NULL;
	if (decoder == NULL)
		return false;
	const bool ok = media_decoder_seek(decoder, seconds);
	if (!ok) {
		save_error(decoder);
	}
	return ok;
}

HL_PRIM double HL_NAME(duration)(DecoderHandle* handle) {
	MediaDecoder* decoder = handle != NULL ? handle->decoder : NULL;
	return decoder == NULL ? 0.0 : media_decoder_get_info(decoder)->duration;
}

HL_PRIM int HL_NAME(width)(DecoderHandle* handle) {
	MediaDecoder* decoder = handle != NULL ? handle->decoder : NULL;
	return decoder == NULL ? 0 : media_decoder_get_info(decoder)->width;
}

HL_PRIM int HL_NAME(height)(DecoderHandle* handle) {
	MediaDecoder* decoder = handle != NULL ? handle->decoder : NULL;
	return decoder == NULL ? 0 : media_decoder_get_info(decoder)->height;
}

HL_PRIM double HL_NAME(fps)(DecoderHandle* handle) {
	MediaDecoder* decoder = handle != NULL ? handle->decoder : NULL;
	return decoder == NULL ? 0.0 : media_decoder_get_info(decoder)->fps;
}

HL_PRIM bool HL_NAME(has_audio)(DecoderHandle* handle) {
	MediaDecoder* decoder = handle != NULL ? handle->decoder : NULL;
	return decoder != NULL && media_decoder_get_info(decoder)->hasAudio;
}

HL_PRIM bool HL_NAME(hardware_decode_active)(DecoderHandle* handle) {
	MediaDecoder* decoder = handle != NULL ? handle->decoder : NULL;
	return decoder != NULL && decoder->hwEnabled && decoder->hwAccepted;
}

HL_PRIM int HL_NAME(video_queue_size)(DecoderHandle* handle) {
	MediaDecoder* decoder = handle != NULL ? handle->decoder : NULL;
	return decoder == NULL ? 0 : (int)frame_queue_size(&decoder->videoQueue);
}

HL_PRIM int HL_NAME(audio_queue_frames)(DecoderHandle* handle) {
	MediaDecoder* decoder = handle != NULL ? handle->decoder : NULL;
	return decoder == NULL ? 0 : audio_queue_frame_count(&decoder->audioQueue);
}

HL_PRIM bool HL_NAME(eof)(DecoderHandle* handle) {
	MediaDecoder* decoder = handle != NULL ? handle->decoder : NULL;
	return decoder != NULL && decoder->eof;
}

HL_PRIM int HL_NAME(sample_rate)(DecoderHandle* handle) {
	MediaDecoder* decoder = handle != NULL ? handle->decoder : NULL;
	return decoder == NULL ? 48000 : media_decoder_get_info(decoder)->sampleRate;
}

HL_PRIM int HL_NAME(channels)(DecoderHandle* handle) {
	MediaDecoder* decoder = handle != NULL ? handle->decoder : NULL;
	return decoder == NULL ? 2 : media_decoder_get_info(decoder)->channels;
}

static vbyte* copy_string(const char* value) {
	const char* text = value != NULL ? value : "";
	const size_t size = strlen(text) + 1;
	return size_fits_hl_bytes(size) ? hl_copy_bytes((const vbyte*)text, (int)size) : NULL;
}

HL_PRIM vbyte* HL_NAME(video_codec)(DecoderHandle* handle) {
	MediaDecoder* decoder = handle != NULL ? handle->decoder : NULL;
	return copy_string(decoder == NULL ? "" : media_decoder_get_info(decoder)->videoCodec);
}

HL_PRIM vbyte* HL_NAME(audio_codec)(DecoderHandle* handle) {
	MediaDecoder* decoder = handle != NULL ? handle->decoder : NULL;
	return copy_string(decoder == NULL ? "" : media_decoder_get_info(decoder)->audioCodec);
}

HL_PRIM vbyte* HL_NAME(hardware_decode_backend)(DecoderHandle* handle) {
	MediaDecoder* decoder = handle != NULL ? handle->decoder : NULL;
	if (decoder == NULL || !decoder->hwEnabled || !decoder->hwAccepted)
		return copy_string("");
	return copy_string(av_hwdevice_get_type_name(decoder->hwDeviceType));
}

HL_PRIM vbyte* HL_NAME(decoder_error)(DecoderHandle* handle) {
	return copy_string(handle != NULL && handle->decoder != NULL ? media_decoder_get_last_error(handle->decoder) : "");
}

HL_PRIM vbyte* HL_NAME(last_error)() {
	return copy_string(globalLastError);
}

HL_PRIM vbyte* HL_NAME(build_distribution)() {
	return copy_string(bael_video_get_distribution());
}

HL_PRIM bool HL_NAME(build_ffmpeg_static)() {
	return bael_video_is_ffmpeg_static();
}

HL_PRIM vbyte* HL_NAME(build_ffmpeg_version)() {
	return copy_string(bael_video_get_ffmpeg_version());
}

HL_PRIM vbyte* HL_NAME(build_ffmpeg_configuration)() {
	return copy_string(bael_video_get_ffmpeg_configuration());
}

HL_PRIM vbyte* HL_NAME(build_ffmpeg_license)() {
	return copy_string(bael_video_get_ffmpeg_license());
}

HL_PRIM FrameHandle* HL_NAME(get_video_frame)(DecoderHandle* handle) {
	MediaDecoder* decoder = handle != NULL ? handle->decoder : NULL;
	BaelVideoFrame* frame = decoder == NULL ? NULL : media_decoder_take_video_frame(decoder);
	if (frame == NULL)
		return NULL;
	FrameHandle* result = (FrameHandle*)hl_gc_alloc_finalizer(sizeof(*result));
	result->finalize = frame_finalize;
	result->frame = frame;
	return result;
}

HL_PRIM void HL_NAME(release_video_frame)(DecoderHandle* handle, FrameHandle* frame) {
	(void)handle;
	frame_finalize(frame);
}

HL_PRIM double HL_NAME(frame_pts)(FrameHandle* handle) {
	BaelVideoFrame* frame = handle != NULL ? handle->frame : NULL;
	return frame == NULL ? 0.0 : frame->pts;
}

HL_PRIM int HL_NAME(frame_format)(FrameHandle* handle) {
	BaelVideoFrame* frame = handle != NULL ? handle->frame : NULL;
	return frame == NULL ? 0 : (int)frame->format;
}

HL_PRIM int HL_NAME(frame_color_space)(FrameHandle* handle) {
	return handle != NULL && handle->frame != NULL ? handle->frame->colorSpace : 2;
}

HL_PRIM int HL_NAME(frame_color_range)(FrameHandle* handle) {
	return handle != NULL && handle->frame != NULL ? handle->frame->colorRange : 0;
}

HL_PRIM int HL_NAME(frame_width)(FrameHandle* handle) {
	BaelVideoFrame* frame = handle != NULL ? handle->frame : NULL;
	return frame == NULL ? 0 : frame->width;
}

HL_PRIM int HL_NAME(frame_height)(FrameHandle* handle) {
	BaelVideoFrame* frame = handle != NULL ? handle->frame : NULL;
	return frame == NULL ? 0 : frame->height;
}

HL_PRIM int HL_NAME(frame_plane_count)(FrameHandle* handle) {
	BaelVideoFrame* frame = handle != NULL ? handle->frame : NULL;
	return frame == NULL ? 0 : frame->planeCount;
}

HL_PRIM int HL_NAME(frame_plane_width)(FrameHandle* handle, int plane) {
	BaelVideoFrame* frame = handle != NULL ? handle->frame : NULL;
	return frame == NULL || plane < 0 || plane > 2 ? 0 : frame->planeWidths[plane];
}

HL_PRIM int HL_NAME(frame_plane_height)(FrameHandle* handle, int plane) {
	BaelVideoFrame* frame = handle != NULL ? handle->frame : NULL;
	return frame == NULL || plane < 0 || plane > 2 ? 0 : frame->planeHeights[plane];
}

HL_PRIM int HL_NAME(frame_stride)(FrameHandle* handle, int plane) {
	BaelVideoFrame* frame = handle != NULL ? handle->frame : NULL;
	return frame == NULL || plane < 0 || plane > 2 ? 0 : frame->strides[plane];
}

HL_PRIM int HL_NAME(frame_plane_size)(FrameHandle* handle, int plane) {
	BaelVideoFrame* frame = handle != NULL ? handle->frame : NULL;
	return frame == NULL || plane < 0 || plane > 2 || !size_fits_hl_bytes(frame->planeSizes[plane]) ? 0 : (int)frame->planeSizes[plane];
}

HL_PRIM vbyte* HL_NAME(frame_plane)(FrameHandle* handle, int plane) {
	BaelVideoFrame* frame = handle != NULL ? handle->frame : NULL;
	if (frame == NULL || plane < 0 || plane > 2 || frame->planeSizes[plane] == 0 || !size_fits_hl_bytes(frame->planeSizes[plane]))
		return NULL;
	return (vbyte*)frame->planes[plane];
}

HL_PRIM AudioHandle* HL_NAME(get_audio_samples)(DecoderHandle* handle, int maxFrames) {
	MediaDecoder* decoder = handle != NULL ? handle->decoder : NULL;
	BaelVideoAudioChunk* chunk = decoder == NULL ? NULL : media_decoder_take_audio_chunk(decoder, maxFrames);
	if (chunk == NULL)
		return NULL;
	AudioHandle* result = (AudioHandle*)hl_gc_alloc_finalizer(sizeof(*result));
	result->finalize = audio_finalize;
	result->chunk = chunk;
	return result;
}

HL_PRIM void HL_NAME(release_audio_samples)(DecoderHandle* handle, AudioHandle* chunk) {
	(void)handle;
	audio_finalize(chunk);
}

HL_PRIM int HL_NAME(audio_chunk_frames)(AudioHandle* handle) {
	BaelVideoAudioChunk* chunk = handle != NULL ? handle->chunk : NULL;
	return chunk == NULL ? 0 : chunk->frames;
}

HL_PRIM int HL_NAME(audio_chunk_size)(AudioHandle* handle) {
	BaelVideoAudioChunk* chunk = handle != NULL ? handle->chunk : NULL;
	return chunk == NULL || !size_fits_hl_bytes(chunk->byteSize) ? 0 : (int)chunk->byteSize;
}

HL_PRIM vbyte* HL_NAME(audio_chunk_bytes)(AudioHandle* handle) {
	BaelVideoAudioChunk* chunk = handle != NULL ? handle->chunk : NULL;
	if (chunk == NULL || chunk->byteSize == 0 || !size_fits_hl_bytes(chunk->byteSize))
		return NULL;
	return hl_copy_bytes((const vbyte*)chunk->bytes, (int)chunk->byteSize);
}

DEFINE_PRIM(_DECODER, open, _BYTES);
DEFINE_PRIM(_DECODER, open_with_options, _BYTES _I32 _BOOL _BOOL);
DEFINE_PRIM(_DECODER, open_bytes, _BYTES _BYTES _I32);
DEFINE_PRIM(_DECODER, open_bytes_with_options, _BYTES _BYTES _I32 _I32 _BOOL _BOOL);
DEFINE_PRIM(_DECODER, open_reader_with_options, _BYTES _FUN(_I32, _I32 _I32 _BYTES) _I32 _I32 _BOOL _BOOL);
DEFINE_PRIM(_VOID, close, _DECODER);
DEFINE_PRIM(_VOID, cancel, _DECODER);
DEFINE_PRIM(_I32, decode, _DECODER);
DEFINE_PRIM(_VOID, play, _DECODER);
DEFINE_PRIM(_VOID, pause, _DECODER _BOOL);
DEFINE_PRIM(_VOID, stop, _DECODER);
DEFINE_PRIM(_BOOL, seek, _DECODER _F64);
DEFINE_PRIM(_F64, duration, _DECODER);
DEFINE_PRIM(_I32, width, _DECODER);
DEFINE_PRIM(_I32, height, _DECODER);
DEFINE_PRIM(_F64, fps, _DECODER);
DEFINE_PRIM(_BOOL, has_audio, _DECODER);
DEFINE_PRIM(_BOOL, hardware_decode_active, _DECODER);
DEFINE_PRIM(_I32, video_queue_size, _DECODER);
DEFINE_PRIM(_I32, audio_queue_frames, _DECODER);
DEFINE_PRIM(_BOOL, eof, _DECODER);
DEFINE_PRIM(_I32, sample_rate, _DECODER);
DEFINE_PRIM(_I32, channels, _DECODER);
DEFINE_PRIM(_BYTES, video_codec, _DECODER);
DEFINE_PRIM(_BYTES, audio_codec, _DECODER);
DEFINE_PRIM(_BYTES, hardware_decode_backend, _DECODER);
DEFINE_PRIM(_BYTES, last_error, _NO_ARG);
DEFINE_PRIM(_BYTES, decoder_error, _DECODER);
DEFINE_PRIM(_BYTES, build_distribution, _NO_ARG);
DEFINE_PRIM(_BOOL, build_ffmpeg_static, _NO_ARG);
DEFINE_PRIM(_BYTES, build_ffmpeg_version, _NO_ARG);
DEFINE_PRIM(_BYTES, build_ffmpeg_configuration, _NO_ARG);
DEFINE_PRIM(_BYTES, build_ffmpeg_license, _NO_ARG);
DEFINE_PRIM(_FRAME, get_video_frame, _DECODER);
DEFINE_PRIM(_VOID, release_video_frame, _DECODER _FRAME);
DEFINE_PRIM(_F64, frame_pts, _FRAME);
DEFINE_PRIM(_I32, frame_format, _FRAME);
DEFINE_PRIM(_I32, frame_color_space, _FRAME);
DEFINE_PRIM(_I32, frame_color_range, _FRAME);
DEFINE_PRIM(_I32, frame_width, _FRAME);
DEFINE_PRIM(_I32, frame_height, _FRAME);
DEFINE_PRIM(_I32, frame_plane_count, _FRAME);
DEFINE_PRIM(_I32, frame_plane_width, _FRAME _I32);
DEFINE_PRIM(_I32, frame_plane_height, _FRAME _I32);
DEFINE_PRIM(_I32, frame_stride, _FRAME _I32);
DEFINE_PRIM(_I32, frame_plane_size, _FRAME _I32);
DEFINE_PRIM(_BYTES, frame_plane, _FRAME _I32);
DEFINE_PRIM(_AUDIO_CHUNK, get_audio_samples, _DECODER _I32);
DEFINE_PRIM(_VOID, release_audio_samples, _DECODER _AUDIO_CHUNK);
DEFINE_PRIM(_I32, audio_chunk_frames, _AUDIO_CHUNK);
DEFINE_PRIM(_I32, audio_chunk_size, _AUDIO_CHUNK);
DEFINE_PRIM(_BYTES, audio_chunk_bytes, _AUDIO_CHUNK);
