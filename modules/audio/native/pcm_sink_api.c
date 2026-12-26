#include "utils.h"

#ifdef HL_MINIAUDIO_BENCHMARK
#include "playback_probe.h"
#endif

static void pcm_sink_data_callback(ma_device* device, void* output, const void* input, ma_uint32 frameCount) {
#ifdef HL_MINIAUDIO_BENCHMARK
	double start = benchmark_callback_begin(BENCHMARK_SINK);
#endif
	ma_pcm_sink_handle* sink = (ma_pcm_sink_handle*)device->pUserData;
	unsigned char* out = (unsigned char*)output;

	size_t requested = (size_t)frameCount * sink->frameSize;
	size_t copied = 0;

	(void)input;

	if (!pcm_sink_load_flag(&sink->paused)) {
		// a single read spans at most the end and the start of the ring
		for (int span = 0; span < 2 && copied < requested; span++) {
			size_t bytes = requested - copied;
			void* source;

			if (ma_rb_acquire_read(&sink->ring, &bytes, &source) != MA_SUCCESS || bytes == 0)
				break;

			memcpy(out + copied, source, bytes);
			ma_rb_commit_read(&sink->ring, bytes);
			copied += bytes;
		}

		if (copied < requested && !pcm_sink_load_flag(&sink->streamEnded))
			pcm_sink_record_underrun(sink, (ma_uint32)((requested - copied) / sink->frameSize));
	}

	if (copied < requested)
		memset(out + copied, 0, requested - copied);
#ifdef HL_MINIAUDIO_BENCHMARK
	benchmark_callback_end(BENCHMARK_SINK, start, frameCount, device->sampleRate, ma_device_get_context(device)->backend);
#endif
}

static void pcm_sink_release(ma_pcm_sink_handle* sink) {
	if (sink == NULL)
		return;

	am_mutex_lock(&sink->mutex);

	if (sink->initialized) {
		ma_device_uninit(&sink->device);
		ma_rb_uninit(&sink->ring);
		sink->initialized = false;
	}

	am_mutex_unlock(&sink->mutex);
}

static void pcm_sink_finalize(ma_pcm_sink_handle* sink) {
	pcm_sink_release(sink);
	am_mutex_uninit(&sink->mutex);
}

HL_PRIM ma_pcm_sink_handle* HL_NAME(pcm_sink_init)(int sampleRate, int channels, int bufferFrames) {
	if (sampleRate <= 0)
		sampleRate = 48000;

	if (channels <= 0)
		channels = 2;

	size_t capacityFrames = bufferFrames > 0 ? (size_t)bufferFrames : (size_t)sampleRate * 2;
	size_t frameSize = (size_t)channels * sizeof(float);

	if (channels > MA_MAX_CHANNELS || capacityFrames > (INT_MAX - (MA_SIMD_ALIGNMENT - 1)) / frameSize) {
		lastResult = MA_INVALID_ARGS;

		return NULL;
	}

	ma_pcm_sink_handle* sink = (ma_pcm_sink_handle*)hl_gc_alloc_finalizer(sizeof(ma_pcm_sink_handle));
	memset(sink, 0, sizeof(*sink));

	if (!pcm_sink_atomics_are_lock_free(sink)) {
		lastResult = MA_NOT_IMPLEMENTED;

		return NULL;
	}

	if (am_mutex_init(&sink->mutex) != 0) {
		lastResult = MA_ERROR;

		return NULL;
	}

	sink->finalize = pcm_sink_finalize;
	sink->frameSize = frameSize;
	pcm_sink_store_flag(&sink->paused, true);

	lastResult = ma_rb_init(capacityFrames * frameSize, NULL, NULL, &sink->ring);

	if (lastResult != MA_SUCCESS)
		return NULL;

	ma_device_config config = ma_device_config_init(ma_device_type_playback);
	config.playback.format = ma_format_f32;
	config.playback.channels = (ma_uint32)channels;
	config.sampleRate = (ma_uint32)sampleRate;
	config.dataCallback = pcm_sink_data_callback;
	config.pUserData = sink;
	config.performanceProfile = ma_performance_profile_low_latency;
	config.noPreSilencedOutputBuffer = MA_TRUE;

	lastResult = ma_device_init(NULL, &config, &sink->device);

	if (lastResult != MA_SUCCESS) {
		ma_rb_uninit(&sink->ring);

		return NULL;
	}

	sink->initialized = true;

	lastResult = ma_device_start(&sink->device);

	if (lastResult != MA_SUCCESS) {
		pcm_sink_release(sink);

		return NULL;
	}

	return sink;
}
DEFINE_PRIM(_PCM_SINK, pcm_sink_init, _I32 _I32 _I32);

HL_PRIM void HL_NAME(pcm_sink_dispose)(ma_pcm_sink_handle* sink) {
	pcm_sink_release(sink);
}
DEFINE_PRIM(_VOID, pcm_sink_dispose, _PCM_SINK);

HL_PRIM int HL_NAME(pcm_sink_write_float_checked)(ma_pcm_sink_handle* sink, vbyte* input, int byteLength, int frames) {
	if (sink == NULL || input == NULL || byteLength < 0 || frames <= 0)
		return 0;

	if ((size_t)frames > (size_t)byteLength / sink->frameSize) {
		lastResult = MA_INVALID_ARGS;

		return 0;
	}

	size_t written = 0;

	am_mutex_lock(&sink->mutex);

	if (sink->initialized) {
		size_t requested = (size_t)frames * sink->frameSize;
		size_t available = ma_rb_available_write(&sink->ring);

		if (requested > available)
			requested = available;

		for (int span = 0; span < 2 && written < requested; span++) {
			size_t bytes = requested - written;
			void* target;

			if (ma_rb_acquire_write(&sink->ring, &bytes, &target) != MA_SUCCESS || bytes == 0)
				break;

			memcpy(target, input + written, bytes);
			ma_rb_commit_write(&sink->ring, bytes);
			written += bytes;
		}

		sink->writtenFrames += written / sink->frameSize;
	}

	am_mutex_unlock(&sink->mutex);

	return (int)(written / sink->frameSize);
}
DEFINE_PRIM(_I32, pcm_sink_write_float_checked, _PCM_SINK _BYTES _I32 _I32);

HL_PRIM int HL_NAME(pcm_sink_buffered_frames)(ma_pcm_sink_handle* sink) {
	if (sink == NULL)
		return 0;

	am_mutex_lock(&sink->mutex);

	int frames = sink->initialized ? (int)(ma_rb_available_read(&sink->ring) / sink->frameSize) : 0;
	am_mutex_unlock(&sink->mutex);

	return frames;
}
DEFINE_PRIM(_I32, pcm_sink_buffered_frames, _PCM_SINK);

HL_PRIM double HL_NAME(pcm_sink_played_frames)(ma_pcm_sink_handle* sink) {
	if (sink == NULL)
		return 0.0;

	am_mutex_lock(&sink->mutex);

	double frames = sink->initialized ? (double)(sink->writtenFrames - ma_rb_available_read(&sink->ring) / sink->frameSize) : 0.0;
	am_mutex_unlock(&sink->mutex);

	return frames;
}
DEFINE_PRIM(_F64, pcm_sink_played_frames, _PCM_SINK);

HL_PRIM double HL_NAME(pcm_sink_underrun_count)(ma_pcm_sink_handle* sink) {
	return sink == NULL ? 0.0 : (double)pcm_sink_read_counter(&sink->underrunCount);
}
DEFINE_PRIM(_F64, pcm_sink_underrun_count, _PCM_SINK);

HL_PRIM double HL_NAME(pcm_sink_underrun_frames)(ma_pcm_sink_handle* sink) {
	return sink == NULL ? 0.0 : (double)pcm_sink_read_counter(&sink->underrunFrames);
}
DEFINE_PRIM(_F64, pcm_sink_underrun_frames, _PCM_SINK);

HL_PRIM void HL_NAME(pcm_sink_pause)(ma_pcm_sink_handle* sink, bool paused) {
	if (sink == NULL)
		return;

	am_mutex_lock(&sink->mutex);

	if (sink->initialized) {
		pcm_sink_store_flag(&sink->paused, paused);

		if (!paused && !ma_device_is_started(&sink->device))
			lastResult = ma_device_start(&sink->device);
	}

	am_mutex_unlock(&sink->mutex);
}
DEFINE_PRIM(_VOID, pcm_sink_pause, _PCM_SINK _BOOL);

// the buffered stream worker owns writes, resets, and disposal of its sink
HL_PRIM int HL_NAME(pcm_sink_fill_stream)(ma_pcm_sink_handle* sink, ma_stream_decoder* decoder, int start, int maxFrames, int* ended) {
	*ended = start == decoder->frameCount;
	if (*ended) {
		pcm_sink_store_flag(&sink->streamEnded, true);

		return 0;
	}

	size_t bytes = (size_t)maxFrames * sink->frameSize;
	void* target;

	if (ma_rb_acquire_write(&sink->ring, &bytes, &target) != MA_SUCCESS) {
		lastResult = MA_INVALID_OPERATION;

		return -1;
	}

	if (bytes == 0)
		return 0;

	int read = HL_NAME(stream_decode)(decoder, target, (int)bytes, 0, start, (int)(bytes / sink->frameSize));

	if (lastResult != MA_SUCCESS && lastResult != MA_AT_END)
		return -1;

	*ended = read == 0 || lastResult == MA_AT_END || (ma_uint64)start + read == decoder->frameCount;
	if (*ended)
		pcm_sink_store_flag(&sink->streamEnded, true);

	if (read > 0) {
		am_mutex_lock(&sink->mutex);
		ma_rb_commit_write(&sink->ring, (size_t)read * sink->frameSize);
		sink->writtenFrames += read;
		am_mutex_unlock(&sink->mutex);
	}

	return read;
}
DEFINE_PRIM(_I32, pcm_sink_fill_stream, _PCM_SINK _DECODER _I32 _I32 _REF(_I32));

HL_PRIM bool HL_NAME(pcm_sink_reset)(ma_pcm_sink_handle* sink) {
	if (sink == NULL)
		return false;

	bool reset = false;
	am_mutex_lock(&sink->mutex);

	if (sink->initialized) {
		// reset is only safe once the consumer is quiescent
		lastResult = ma_device_stop(&sink->device);

		if (lastResult == MA_SUCCESS) {
			ma_rb_reset(&sink->ring);
			sink->writtenFrames = 0;
			pcm_sink_store_flag(&sink->streamEnded, false);
			lastResult = ma_device_start(&sink->device);
			reset = lastResult == MA_SUCCESS;
		}
	}

	am_mutex_unlock(&sink->mutex);

	return reset;
}
DEFINE_PRIM(_BOOL, pcm_sink_reset, _PCM_SINK);

HL_PRIM void HL_NAME(pcm_sink_flush)(ma_pcm_sink_handle* sink) {
	HL_NAME(pcm_sink_reset)(sink);
}
DEFINE_PRIM(_VOID, pcm_sink_flush, _PCM_SINK);

HL_PRIM void HL_NAME(pcm_sink_set_volume)(ma_pcm_sink_handle* sink, double volume) {
	if (sink == NULL)
		return;

	if (volume < 0.0)
		volume = 0.0;
	else if (volume > 1.0)
		volume = 1.0;

	am_mutex_lock(&sink->mutex);

	if (sink->initialized)
		lastResult = ma_device_set_master_volume(&sink->device, (float)volume);

	am_mutex_unlock(&sink->mutex);
}
DEFINE_PRIM(_VOID, pcm_sink_set_volume, _PCM_SINK _F64);
