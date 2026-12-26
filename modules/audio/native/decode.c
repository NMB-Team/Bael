#include "utils.h"
#include <opusfile.h>
#include <vorbis/vorbisfile.h>

ma_result decoder_validate_layout(ma_data_source* backend, const ma_decoding_backend_vtable* vtable) {
	if (vtable == ma_decoding_backend_libvorbis) {
		// the backend only reports a frame count for single-link streams
		if (ov_streams(((ma_libvorbis*)backend)->vf) != 1)
			return MA_INVALID_FILE;
	} else if (vtable == ma_decoding_backend_libopus) {
		// miniaudio decodes opus into a fixed interleaved layout
		OggOpusFile* file = ((ma_libopus*)backend)->of;
		int channels = op_channel_count(file, 0);
		int links = op_link_count(file);

		if (channels <= 0 || links <= 0)
			return MA_INVALID_FILE;

		for (int i = 1; i < links; i++)
			if (op_channel_count(file, i) != channels)
				return MA_INVALID_FILE;
	}

	return MA_SUCCESS;
}

static ma_result decoder_check_open(ma_decoder* decoder, ma_result result) {
	if (result != MA_SUCCESS)
		return result;

	result = decoder_validate_layout(decoder->pBackend, decoder->pBackendVTable);

	if (result != MA_SUCCESS)
		ma_decoder_uninit(decoder);

	return result;
}

ma_result decoder_open_memory(ma_decoder* decoder, const void* bytes, size_t size, ma_format format) {
	ma_decoding_backend_vtable* backends[] = { ma_decoding_backend_libvorbis, ma_decoding_backend_libopus };

	ma_decoder_config config = ma_decoder_config_init(format, 0, 0);

	if (bytes != NULL && size >= 4 && memcmp(bytes, "OggS", 4) == 0) {
		config.ppCustomBackendVTables = backends;
		config.customBackendCount = sizeof(backends) / sizeof(backends[0]);
	}

	return decoder_check_open(decoder, ma_decoder_init_memory(bytes, size, &config, decoder));
}

ma_result decoder_open_file(ma_decoder* decoder, const char* path, ma_format format) {
	ma_decoding_backend_vtable* backends[] = { ma_decoding_backend_libvorbis, ma_decoding_backend_libopus };

	ma_decoder_config config = ma_decoder_config_init(format, 0, 0);
	config.ppCustomBackendVTables = backends;
	config.customBackendCount = sizeof(backends) / sizeof(backends[0]);

	return decoder_check_open(decoder, ma_decoder_init_file(path, &config, decoder));
}

ma_result decoder_get_format(ma_data_source* source, ma_uint32* channels, ma_uint32* sampleRate, ma_uint64* frames) {
	ma_result result = ma_data_source_get_data_format(source, NULL, channels, sampleRate, NULL, 0);

	if (result != MA_SUCCESS)
		return result;

	if (*channels == 0 || *channels > MA_MAX_CHANNELS || *sampleRate == 0 || *sampleRate > INT_MAX)
		return MA_INVALID_FILE;

	result = ma_data_source_get_length_in_pcm_frames(source, frames);

	if (result != MA_SUCCESS)
		return result;

	if (*frames == 0)
		return MA_INVALID_FILE;

	return *frames <= INT_MAX ? MA_SUCCESS : MA_TOO_BIG;
}

static ma_result decoder_get_pcm_size(ma_decoder* decoder, ma_uint64* frames, int* byteCount) {
	ma_uint32 channels;
	ma_uint32 sampleRate;

	ma_result result = decoder_get_format(decoder, &channels, &sampleRate, frames);

	if (result != MA_SUCCESS)
		return result;

	unsigned int frameSize = channels * ma_get_bytes_per_sample(decoder->outputFormat);

	// leave room for hashlink's large-allocation page rounding
	if (*frames > (INT_MAX - 65536) / frameSize)
		return MA_TOO_BIG;

	*byteCount = (int)(*frames * frameSize);
	return MA_SUCCESS;
}

static ma_result decoder_read_all(ma_decoder* decoder, void* out, ma_uint64 frames, ma_uint64* framesRead) {
	ma_result result = ma_decoder_read_pcm_frames(decoder, out, frames, framesRead);

	if (result != MA_SUCCESS && result != MA_AT_END)
		return result;

	return *framesRead > 0 && *framesRead <= frames ? MA_SUCCESS : MA_INVALID_FILE;
}

ma_buffer_handle* decode_to_buffer(ma_decoder* decoder) {
	ma_audio_buffer* buffer = NULL;
	ma_uint64 frames;

	ma_uint64 framesRead = 0;
	int byteCount;

	lastResult = decoder_get_pcm_size(decoder, &frames, &byteCount);

	if (lastResult == MA_SUCCESS) {
		// the decoder fills PCM before the buffer is published
		buffer = ma_malloc(sizeof(*buffer) + (size_t)byteCount, NULL);

		if (buffer == NULL)
			lastResult = MA_OUT_OF_MEMORY;
	}

	if (lastResult == MA_SUCCESS) {
		void* pcm = buffer + 1;
		lastResult = decoder_read_all(decoder, pcm, frames, &framesRead);

		if (lastResult == MA_SUCCESS) {
			ma_audio_buffer_config config = ma_audio_buffer_config_init(ma_format_f32, decoder->outputChannels, framesRead, pcm, NULL);
			config.sampleRate = decoder->outputSampleRate;
			lastResult = ma_audio_buffer_init(&config, buffer);
		}
	}

	ma_decoder_uninit(decoder);

	if (lastResult != MA_SUCCESS) {
		ma_free(buffer, NULL);

		return NULL;
	}

	return buffer_handle_alloc(buffer);
}

HL_PRIM vbyte* HL_NAME(decode_pcm)(vbyte* bytes, int size, bool floatFormat, int* channels, int* sampleRate, int* samples) {
	if (size <= 0 || channels == NULL || sampleRate == NULL || samples == NULL) {
		lastResult = MA_INVALID_ARGS;

		return NULL;
	}

	ma_decoder decoder;
	lastResult = decoder_open_memory(&decoder, bytes, (size_t)size, floatFormat ? ma_format_f32 : ma_format_s16);

	if (lastResult != MA_SUCCESS)
		return NULL;

	ma_uint64 frames;
	ma_uint64 framesRead;
	int byteCount;

	vbyte* pcm = NULL;

	lastResult = decoder_get_pcm_size(&decoder, &frames, &byteCount);

	if (lastResult == MA_SUCCESS) {
		pcm = hl_gc_alloc_noptr(byteCount);
		lastResult = decoder_read_all(&decoder, pcm, frames, &framesRead);
	}

	if (lastResult == MA_SUCCESS) {
		*channels = (int)decoder.outputChannels;
		*sampleRate = (int)decoder.outputSampleRate;
		*samples = (int)framesRead;
	}

	ma_decoder_uninit(&decoder);

	return lastResult == MA_SUCCESS ? pcm : NULL;
}
DEFINE_PRIM(_BYTES, decode_pcm, _BYTES _I32 _BOOL _REF(_I32) _REF(_I32) _REF(_I32));
