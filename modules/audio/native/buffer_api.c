#include "utils.h"

// ─── BUFFER ───────────────────────────────────────────────────────────────────────

HL_PRIM void HL_NAME(buffer_dispose)(ma_buffer_handle* buffer) {
	buffer_handle_release(buffer, 0);
}
DEFINE_PRIM(_VOID, buffer_dispose, _BUFFER);

HL_PRIM ma_buffer_handle* HL_NAME(buffer_from_bytes)(vbyte* bytes, int size) {
	ma_decoder decoder;

	if (size <= 0) {
		lastResult = MA_INVALID_ARGS;

		return NULL;
	}

	lastResult = decoder_open_memory(&decoder, bytes, (size_t)size, ma_format_f32);

	return lastResult == MA_SUCCESS ? decode_to_buffer(&decoder) : NULL;
}
DEFINE_PRIM(_BUFFER, buffer_from_bytes, _BYTES _I32);

HL_PRIM ma_buffer_handle* HL_NAME(buffer_from_file)(vbyte* path) {
	ma_decoder decoder;

	if (path == NULL) {
		lastResult = MA_INVALID_ARGS;

		return NULL;
	}

	lastResult = decoder_open_file(&decoder, hl_to_utf8((uchar*)path), ma_format_f32);

	return lastResult == MA_SUCCESS ? decode_to_buffer(&decoder) : NULL;
}
DEFINE_PRIM(_BUFFER, buffer_from_file, _BYTES);

// ===== BUFFER PCM FACTORIES =====
static ma_buffer_handle* buffer_from_pcm_bytes(vbyte* bytes, int size, int channels, int sampleRate, ma_format format) {
	int sampleSize = (int)ma_get_bytes_per_sample(format);

	if (bytes == NULL || size <= 0 || channels <= 0 || channels > MA_MAX_CHANNELS || sampleRate <= 0 || channels > size / sampleSize || size % (channels * sampleSize) != 0) {
		lastResult = MA_INVALID_ARGS;

		return NULL;
	}

	return buffer_from_pcm(bytes, format, (ma_uint64)(size / (channels * sampleSize)), (ma_uint32)channels, (ma_uint32)sampleRate);
}

HL_PRIM ma_buffer_handle* HL_NAME(buffer_from_pcm_float)(vbyte* bytes, int size, int channels, int sampleRate) {
	return buffer_from_pcm_bytes(bytes, size, channels, sampleRate, ma_format_f32);
}
DEFINE_PRIM(_BUFFER, buffer_from_pcm_float, _BYTES _I32 _I32 _I32);

HL_PRIM ma_buffer_handle* HL_NAME(buffer_from_pcm_s16)(vbyte* bytes, int size, int channels, int sampleRate) {
	return buffer_from_pcm_bytes(bytes, size, channels, sampleRate, ma_format_s16);
}
DEFINE_PRIM(_BUFFER, buffer_from_pcm_s16, _BYTES _I32 _I32 _I32);

HL_PRIM int HL_NAME(buffer_get_length_samples)(ma_buffer_handle* buffer) {
	ma_uint64 length = 0;

	if (buffer == NULL || buffer->buffer == NULL) {
		lastResult = MA_INVALID_ARGS;

		return 0;
	}

	lastResult = ma_audio_buffer_get_length_in_pcm_frames(buffer->buffer, &length);

	return lastResult == MA_SUCCESS ? (int)length : 0;
}
DEFINE_PRIM(_I32, buffer_get_length_samples, _BUFFER);

HL_PRIM double HL_NAME(buffer_get_duration)(ma_buffer_handle* buffer) {
	ma_uint64 length = 0;

	if (buffer == NULL || buffer->buffer == NULL) {
		lastResult = MA_INVALID_ARGS;

		return 0;
	}

	lastResult = ma_audio_buffer_get_length_in_pcm_frames(buffer->buffer, &length);

	if (lastResult != MA_SUCCESS || buffer->buffer->ref.sampleRate == 0)
		return 0;

	return ((double)length * 1000.0) / (double)buffer->buffer->ref.sampleRate;
}
DEFINE_PRIM(_F64, buffer_get_duration, _BUFFER);

HL_PRIM double HL_NAME(buffer_get_duration_seconds)(ma_buffer_handle* buffer) {
	ma_uint64 length = 0;

	if (buffer == NULL || buffer->buffer == NULL) {
		lastResult = MA_INVALID_ARGS;

		return 0;
	}

	lastResult = ma_audio_buffer_get_length_in_pcm_frames(buffer->buffer, &length);

	if (lastResult != MA_SUCCESS || buffer->buffer->ref.sampleRate == 0)
		return 0;

	return (double)length / (double)buffer->buffer->ref.sampleRate;
}
DEFINE_PRIM(_F64, buffer_get_duration_seconds, _BUFFER);
