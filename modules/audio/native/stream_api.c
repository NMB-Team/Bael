#include "utils.h"
#include <stdint.h>

static ma_result reader_stream_read(void* userData, void* bufferOut, size_t bytesToRead, size_t* bytesRead) {
	ma_stream_decoder* decoder = (ma_stream_decoder*)userData;
	size_t remaining;
	size_t bytesToCopy;
	void* stackTop;
	bool registerThread;
	int result;

	if (bytesRead != NULL)
		*bytesRead = 0;

	if (decoder == NULL || decoder->reader == NULL || bufferOut == NULL)
		return MA_INVALID_ARGS;

	remaining = decoder->readerSize - decoder->readerOffset;
	bytesToCopy = bytesToRead;

	if (bytesToCopy > remaining)
		bytesToCopy = remaining;

	if (bytesToCopy == 0)
		return MA_AT_END;

	if (bytesToCopy > INT_MAX)
		return MA_ERROR;

	registerThread = hl_get_thread() == NULL;

	if (registerThread)
		hl_register_thread(&stackTop);

	result = hl_call3(int, decoder->reader, int, (int)decoder->readerOffset, int, (int)bytesToCopy, vbyte*, bufferOut);

	if (registerThread)
		hl_unregister_thread();

	if (result != 0)
		return MA_ERROR;

	decoder->readerOffset += bytesToCopy;

	if (bytesRead != NULL)
		*bytesRead = bytesToCopy;

	return MA_SUCCESS;
}

static ma_result reader_stream_seek(void* userData, ma_int64 byteOffset, ma_seek_origin origin) {
	ma_stream_decoder* decoder = (ma_stream_decoder*)userData;
	size_t base;

	switch (origin) {
		case ma_seek_origin_start:
			base = 0;
			break;
		case ma_seek_origin_current:
			base = decoder->readerOffset;
			break;
		case ma_seek_origin_end:
			base = decoder->readerSize;
			break;
		default:
			return MA_INVALID_ARGS;
	}

	if (byteOffset < -(ma_int64)base || byteOffset > (ma_int64)(decoder->readerSize - base))
		return MA_INVALID_ARGS;

	decoder->readerOffset = (size_t)((ma_int64)base + byteOffset);

	return MA_SUCCESS;
}

static ma_result reader_stream_tell(void* userData, ma_int64* cursor) {
	ma_stream_decoder* decoder = (ma_stream_decoder*)userData;

	if (decoder == NULL || cursor == NULL)
		return MA_INVALID_ARGS;

	*cursor = (ma_int64)decoder->readerOffset;
	return MA_SUCCESS;
}

static ma_result reader_decoder_read(ma_decoder* pDecoder, void* bufferOut, size_t bytesToRead, size_t* bytesRead) {
	if (pDecoder == NULL)
		return MA_INVALID_ARGS;

	return reader_stream_read(pDecoder->pUserData, bufferOut, bytesToRead, bytesRead);
}

static ma_result reader_decoder_seek(ma_decoder* pDecoder, ma_int64 byteOffset, ma_seek_origin origin) {
	if (pDecoder == NULL)
		return MA_INVALID_ARGS;

	return reader_stream_seek(pDecoder->pUserData, byteOffset, origin);
}

// ─── STREAM DECODER ──────────────────────────────────────

static void stream_decoder_uninit(ma_stream_decoder* decoder, ma_data_source* source) {
	if (source != NULL) {
		if (decoder->readerBackend == ma_decoding_backend_libvorbis)
			ma_libvorbis_uninit(&decoder->backend.vorbis, NULL);
		else if (decoder->readerBackend == ma_decoding_backend_libopus)
			ma_libopus_uninit(&decoder->backend.opus, NULL);
		else
			ma_decoder_uninit(&decoder->backend.builtin);
	}

	decoder->finalize = NULL;

	if (decoder->bytes != NULL) {
		audio_write_barrier(&decoder->bytes);
		hl_remove_root(&decoder->bytes);
		decoder->bytes = NULL;
	}

	if (decoder->reader != NULL) {
		audio_write_barrier(&decoder->reader);
		hl_remove_root(&decoder->reader);
		decoder->reader = NULL;
	}
}

static void stream_decoder_dispose(ma_stream_decoder* decoder) {
	if (decoder == NULL)
		return;

	ma_data_source* source = NULL;

	ma_spinlock_lock(&decoder->lock);

	if (decoder->source != NULL) {
		decoder->disposeRequested = true;

		if (!decoder->inUse) {
			source = decoder->source;
			decoder->source = NULL;
		}
	}

	ma_spinlock_unlock(&decoder->lock);

	if (source != NULL)
		stream_decoder_uninit(decoder, source);
}

static ma_data_source* stream_decoder_acquire(ma_stream_decoder* decoder) {
	if (decoder == NULL) {
		lastResult = MA_INVALID_ARGS;

		return NULL;
	}

	ma_data_source* source = NULL;

	ma_spinlock_lock(&decoder->lock);

	if (!decoder->inUse && !decoder->disposeRequested) {
		source = decoder->source;
		decoder->inUse = source != NULL;
	}

	ma_spinlock_unlock(&decoder->lock);

	if (source == NULL)
		lastResult = MA_INVALID_OPERATION;

	return source;
}

ma_data_source* stream_decoder_attach(ma_stream_decoder* decoder) {
	ma_data_source* source = stream_decoder_acquire(decoder);

	// playback advances the backend cursor independently
	if (source != NULL)
		decoder->nextReadFrame = -1;

	return source;
}

void stream_decoder_release_use(ma_stream_decoder* decoder) {
	ma_data_source* source = NULL;

	ma_spinlock_lock(&decoder->lock);
	decoder->inUse = false;

	if (decoder->disposeRequested) {
		source = decoder->source;
		decoder->source = NULL;
	}

	ma_spinlock_unlock(&decoder->lock);

	if (source != NULL)
		stream_decoder_uninit(decoder, source);
}

static ma_stream_decoder* stream_decoder_alloc(void) {
	ma_stream_decoder* decoder = hl_gc_alloc_finalizer(sizeof(ma_stream_decoder));
	memset(decoder, 0, sizeof(*decoder));

	return decoder;
}

static ma_stream_decoder* stream_decoder_finish_open(ma_stream_decoder* decoder, ma_data_source* source) {
	if (lastResult == MA_SUCCESS)
		lastResult = decoder_get_format(source, &decoder->channels, &decoder->sampleRate, &decoder->frameCount);

	if (lastResult != MA_SUCCESS) {
		stream_decoder_uninit(decoder, source);

		return NULL;
	}

	decoder->source = source;
	decoder->nextReadFrame = -1;
	decoder->finalize = stream_decoder_dispose;

	return decoder;
}

HL_PRIM ma_stream_decoder* HL_NAME(stream_open)(vbyte* bytes, int size) {
	if (bytes == NULL || size <= 0) {
		lastResult = MA_INVALID_ARGS;

		return NULL;
	}

	ma_stream_decoder* decoder = stream_decoder_alloc();
	audio_write_barrier(&decoder->bytes);
	decoder->bytes = bytes;
	hl_add_root(&decoder->bytes);

	lastResult = decoder_open_memory(&decoder->backend.builtin, bytes, (size_t)size, ma_format_f32);

	return stream_decoder_finish_open(decoder, lastResult == MA_SUCCESS ? &decoder->backend.builtin : NULL);
}
DEFINE_PRIM(_DECODER, stream_open, _BYTES _I32);

HL_PRIM ma_stream_decoder* HL_NAME(stream_open_reader)(vclosure* reader, int fullSize) {
	if (reader == NULL || fullSize <= 0) {
		lastResult = MA_INVALID_ARGS;

		return NULL;
	}

	ma_stream_decoder* decoder = stream_decoder_alloc();
	audio_write_barrier(&decoder->reader);
	decoder->reader = reader;
	decoder->readerSize = (size_t)fullSize;
	hl_add_root(&decoder->reader);

	unsigned char header[290];

	size_t headerSize = decoder->readerSize < sizeof(header) ? decoder->readerSize : sizeof(header);
	size_t bytesRead;
	lastResult = reader_stream_read(decoder, header, headerSize, &bytesRead);

	if (lastResult != MA_SUCCESS)
		return stream_decoder_finish_open(decoder, NULL);

	decoder->readerOffset = 0;

	ma_decoding_backend_config config = ma_decoding_backend_config_init(ma_format_f32, 0);
	ma_data_source* source;

	if (is_opus_stream(header, bytesRead)) {
		decoder->readerBackend = ma_decoding_backend_libopus;
		source = &decoder->backend.opus;
		lastResult = ma_libopus_init(reader_stream_read, reader_stream_seek, reader_stream_tell, decoder, &config, NULL, source);
	} else if (is_vorbis_stream(header, bytesRead)) {
		decoder->readerBackend = ma_decoding_backend_libvorbis;
		source = &decoder->backend.vorbis;
		lastResult = ma_libvorbis_init(reader_stream_read, reader_stream_seek, reader_stream_tell, decoder, &config, NULL, source);
	} else {
		ma_decoder_config decoderConfig = ma_decoder_config_init(ma_format_f32, 0, 0);
		source = &decoder->backend.builtin;
		lastResult = ma_decoder_init(reader_decoder_read, reader_decoder_seek, decoder, &decoderConfig, source);
	}

	if (lastResult != MA_SUCCESS)
		return stream_decoder_finish_open(decoder, NULL);

	lastResult = decoder_validate_layout(source, decoder->readerBackend);

	return stream_decoder_finish_open(decoder, source);
}
DEFINE_PRIM(_DECODER, stream_open_reader, _FUN(_I32, _I32 _I32 _BYTES) _I32);

HL_PRIM ma_stream_decoder* HL_NAME(stream_open_file)(vbyte* path) {
	if (path == NULL) {
		lastResult = MA_INVALID_ARGS;

		return NULL;
	}

	ma_stream_decoder* decoder = stream_decoder_alloc();
	lastResult = decoder_open_file(&decoder->backend.builtin, hl_to_utf8((uchar*)path), ma_format_f32);

	return stream_decoder_finish_open(decoder, lastResult == MA_SUCCESS ? &decoder->backend.builtin : NULL);
}
DEFINE_PRIM(_DECODER, stream_open_file, _BYTES);

HL_PRIM void HL_NAME(stream_dispose)(ma_stream_decoder* decoder) {
	stream_decoder_dispose(decoder);
}
DEFINE_PRIM(_VOID, stream_dispose, _DECODER);

HL_PRIM int HL_NAME(stream_channels)(ma_stream_decoder* decoder) {
	return decoder == NULL ? 0 : (int)decoder->channels;
}
DEFINE_PRIM(_I32, stream_channels, _DECODER);

HL_PRIM int HL_NAME(stream_sample_rate)(ma_stream_decoder* decoder) {
	return decoder == NULL ? 0 : (int)decoder->sampleRate;
}
DEFINE_PRIM(_I32, stream_sample_rate, _DECODER);

HL_PRIM int HL_NAME(stream_samples)(ma_stream_decoder* decoder) {
	return decoder == NULL ? 0 : (int)decoder->frameCount;
}
DEFINE_PRIM(_I32, stream_samples, _DECODER);

static ma_result stream_decode_frames(ma_stream_decoder* decoder, ma_data_source* source, vbyte* out, int outSize, int outPos, int sampleStart, int sampleCount, ma_uint64* framesRead) {
	ma_uint64 start = (ma_uint64)sampleStart;

	if (start > decoder->frameCount)
		return MA_OUT_OF_RANGE;

	ma_uint64 remaining = decoder->frameCount - start;
	ma_uint64 frames = (ma_uint64)sampleCount < remaining ? (ma_uint64)sampleCount : remaining;

	if (frames == 0)
		return sampleCount == 0 ? MA_SUCCESS : MA_AT_END;

	size_t frameSize = decoder->channels * sizeof(float);

	if (frames > (size_t)(outSize - outPos) / frameSize || (uintptr_t)(out + outPos) % sizeof(float) != 0)
		return MA_INVALID_ARGS;

	if (sampleStart != decoder->nextReadFrame) {
		decoder->nextReadFrame = -1;

		ma_result result = ma_data_source_seek_to_pcm_frame(source, start);

		if (result != MA_SUCCESS)
			return result;
	}

	ma_result result = ma_data_source_read_pcm_frames(source, out + outPos, frames, framesRead);
	decoder->nextReadFrame = (result == MA_SUCCESS || result == MA_AT_END) ? (int)(start + *framesRead) : -1;

	return result;
}

HL_PRIM int HL_NAME(stream_decode)(ma_stream_decoder* decoder, vbyte* out, int outSize, int outPos, int sampleStart, int sampleCount) {
	if (out == NULL || outSize < 0 || outPos < 0 || outPos > outSize || sampleStart < 0 || sampleCount < 0) {
		lastResult = MA_INVALID_ARGS;

		return 0;
	}

	ma_data_source* source = stream_decoder_acquire(decoder);

	if (source == NULL)
		return 0;

	ma_uint64 framesRead = 0;
	ma_result result = stream_decode_frames(decoder, source, out, outSize, outPos, sampleStart, sampleCount, &framesRead);

	stream_decoder_release_use(decoder);
	lastResult = result;

	return (int)framesRead;
}
DEFINE_PRIM(_I32, stream_decode, _DECODER _BYTES _I32 _I32 _I32 _I32);

HL_PRIM void HL_NAME(gc)() {
	hl_gc_major();
}
DEFINE_PRIM(_VOID, gc, _NO_ARG);
