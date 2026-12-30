#include "allocator.h"
#include "utils.h"
#include <stdlib.h>
#include <stdint.h>
#include <math.h>

#define _STREAM_SINK _ABSTRACT(bael_pcm_stream_sink)

#ifdef _MSC_VER
typedef volatile LONG64 stream_counter;
static uint64_t counter_load(stream_counter* value) {
	return (uint64_t)InterlockedCompareExchange64(value, 0, 0);
}
static void counter_store(stream_counter* value, uint64_t count) {
	InterlockedExchange64(value, (LONG64)count);
}
#else
typedef uint64_t stream_counter;
static uint64_t counter_load(stream_counter* value) {
	return __atomic_load_n(value, __ATOMIC_ACQUIRE);
}
static void counter_store(stream_counter* value, uint64_t count) {
	__atomic_store_n(value, count, __ATOMIC_RELEASE);
}
#endif

typedef struct pcm_stream {
	ma_node_base node;
	ma_channel_converter converter;
	ma_lpf antialias;
	float* samples;
	uint32_t capacity;
	uint32_t input_channels;
	uint32_t output_channels;
	uint32_t input_rate;
	uint32_t output_rate;
	uint32_t phase;
	stream_counter written;
	stream_counter played;
	bool converter_ready;
	bool filter_ready;
	bool node_ready;
	bool attached;
	bool leased;
} pcm_stream;

typedef struct bael_pcm_stream_sink {
	void (*finalize)(struct bael_pcm_stream_sink*);
	pcm_stream* stream;
} bael_pcm_stream_sink;

// a source node mixes directly into the engine without ma_sound read-ahead
static void stream_process(ma_node* node, const float** input, ma_uint32* input_count, float** output, ma_uint32* output_count) {
	pcm_stream* stream = (pcm_stream*)node;
	uint64_t read = counter_load(&stream->played);
	uint64_t end = counter_load(&stream->written);
	uint32_t channels = stream->output_channels;
	uint32_t frames = *output_count;
	float* out = output[0];

	(void)input;
	(void)input_count;

	// same-rate playback is an exact PCM copy
	if (stream->input_rate == stream->output_rate) {
		uint32_t count = (uint32_t)(end - read < frames ? end - read : frames);
		uint32_t offset = (uint32_t)(read % stream->capacity);
		uint32_t first = stream->capacity - offset;

		if (first > count)
			first = count;

		memcpy(out, stream->samples + (size_t)offset * channels, (size_t)first * channels * sizeof(float));
		memcpy(out + (size_t)first * channels, stream->samples, (size_t)(count - first) * channels * sizeof(float));
		memset(out + (size_t)count * channels, 0, (size_t)(frames - count) * channels * sizeof(float));

		counter_store(&stream->played, read + count);
		return;
	}

	// retain a rational source-frame phase across mixer blocks and ring wraps
	uint32_t i = 0;

	for (; i < frames && read < end; ++i) {
		float* a = stream->samples + (size_t)(read % stream->capacity) * channels;
		float* b = read + 1 < end ? stream->samples + (size_t)((read + 1) % stream->capacity) * channels : a;
		float fraction = (float)stream->phase / stream->output_rate;

		for (uint32_t c = 0; c < channels; ++c)
			out[(size_t)i * channels + c] = a[c] + (b[c] - a[c]) * fraction;

		uint64_t next = (uint64_t)stream->phase + stream->input_rate;
		uint64_t advance = next / stream->output_rate;

		stream->phase = (uint32_t)(next % stream->output_rate);
		read += advance;

		if (read >= end) {
			read = end;
			stream->phase = 0;
		}
	}

	memset(out + (size_t)i * channels, 0, (size_t)(frames - i) * channels * sizeof(float));

	// silence caused by underruns never advances the media clock
	counter_store(&stream->played, read);
}

static const ma_node_vtable stream_vtable = { stream_process, NULL, 0, 1, 0 };

static void stream_release(pcm_stream* stream) {
	if (stream == NULL)
		return;

	if (stream->node_ready)
		ma_node_uninit(&stream->node, NULL);
	if (stream->filter_ready)
		ma_lpf_uninit(&stream->antialias, NULL);
	if (stream->converter_ready)
		ma_channel_converter_uninit(&stream->converter, NULL);

	bael_free(stream->samples);

	if (stream->leased)
		queue_engine_release();

	bael_free(stream);
}

static void stream_finalize(bael_pcm_stream_sink* handle) {
	stream_release(handle->stream);
	handle->stream = NULL;
	handle->finalize = NULL;
}

static ma_result stream_attach(pcm_stream* stream) {
	ma_result result = ma_node_attach_output_bus(&stream->node, 0, ma_engine_get_endpoint(&engine), 0);
	stream->attached = result == MA_SUCCESS;
	return result;
}

HL_PRIM bael_pcm_stream_sink* HL_NAME(pcm_stream_start)(int rate, int channels, int capacity) {
	if (rate <= 0 || rate > ma_standard_sample_rate_max || channels <= 0 || channels > MA_MAX_CHANNELS || capacity < 0) {
		lastResult = MA_INVALID_ARGS;
		return NULL;
	}

	bael_pcm_stream_sink* handle = (bael_pcm_stream_sink*)hl_gc_alloc_finalizer(sizeof(*handle));
	memset(handle, 0, sizeof(*handle));

	pcm_stream* stream = (pcm_stream*)bael_calloc(1, sizeof(*stream));

	if (stream == NULL) {
		lastResult = MA_OUT_OF_MEMORY;
		return NULL;
	}

	if (!queue_engine_acquire()) {
		bael_free(stream);
		return NULL;
	}

	stream->leased = true;
	stream->input_rate = (uint32_t)rate;
	stream->input_channels = (uint32_t)channels;
	stream->output_rate = ma_engine_get_sample_rate(&engine);
	stream->output_channels = ma_engine_get_channels(&engine);
	stream->capacity = capacity == 0 ? (uint32_t)rate * 2 : (uint32_t)capacity;

	if (stream->capacity > (64u * 1024u * 1024u) / sizeof(float) / stream->output_channels) {
		lastResult = MA_TOO_BIG;
		goto fail;
	}

	stream->samples = (float*)bael_calloc((size_t)stream->capacity * stream->output_channels, sizeof(float));

	if (stream->samples == NULL) {
		lastResult = MA_OUT_OF_MEMORY;
		goto fail;
	}

	// touch the delay-free ring on the control thread before playback
	size_t bytes = (size_t)stream->capacity * stream->output_channels * sizeof(float);

	for (size_t i = 0; i < bytes; i += 4096)
		((volatile unsigned char*)stream->samples)[i] = 0;

	ma_channel_converter_config conversion = ma_channel_converter_config_init(
		ma_format_f32, stream->input_channels, NULL, stream->output_channels, NULL, ma_channel_mix_mode_default
	);
	lastResult = ma_channel_converter_init(&conversion, NULL, &stream->converter);

	if (lastResult != MA_SUCCESS)
		goto fail;

	stream->converter_ready = true;

	// band-limit on the producer before downsampling
	if (stream->input_rate > stream->output_rate) {
		ma_lpf_config filter = ma_lpf_config_init(ma_format_f32, stream->output_channels,
			stream->input_rate, stream->output_rate * .45, 4);
		lastResult = ma_lpf_init(&filter, NULL, &stream->antialias);

		if (lastResult != MA_SUCCESS)
			goto fail;

		stream->filter_ready = true;
	}

	ma_node_config cfg = ma_node_config_init();
	cfg.vtable = &stream_vtable;
	cfg.pOutputChannels = &stream->output_channels;
	lastResult = ma_node_init(ma_engine_get_node_graph(&engine), &cfg, NULL, &stream->node);

	if (lastResult != MA_SUCCESS)
		goto fail;

	stream->node_ready = true;
	lastResult = stream_attach(stream);

	if (lastResult != MA_SUCCESS)
		goto fail;

	handle->stream = stream;
	handle->finalize = stream_finalize;

	return handle;
fail:
	stream_release(stream);
	return NULL;
}
DEFINE_PRIM(_STREAM_SINK, pcm_stream_start, _I32 _I32 _I32);

HL_PRIM void HL_NAME(pcm_stream_stop)(bael_pcm_stream_sink* handle) {
	if (handle != NULL)
		stream_finalize(handle);
}
DEFINE_PRIM(_VOID, pcm_stream_stop, _STREAM_SINK);

HL_PRIM bool HL_NAME(pcm_stream_pause)(bael_pcm_stream_sink* handle, bool paused) {
	pcm_stream* stream = handle->stream;

	if (paused == !stream->attached)
		return true;

	if (!paused) {
		lastResult = stream_attach(stream);
		return lastResult == MA_SUCCESS;
	}

	// detachment waits for in-flight mixer reads without clearing the ring
	lastResult = ma_node_detach_output_bus(&stream->node, 0);

	if (lastResult == MA_SUCCESS)
		stream->attached = false;

	return lastResult == MA_SUCCESS;
}
DEFINE_PRIM(_BOOL, pcm_stream_pause, _STREAM_SINK _BOOL);

HL_PRIM bool HL_NAME(pcm_stream_flush)(bael_pcm_stream_sink* handle) {
	pcm_stream* stream = handle->stream;
	bool resume = stream->attached;

	if (resume && !HL_NAME(pcm_stream_pause)(handle, true))
		return false;

	counter_store(&stream->written, 0);
	counter_store(&stream->played, 0);
	stream->phase = 0;

	if (stream->filter_ready) {
		lastResult = ma_lpf_clear_cache(&stream->antialias);

		if (lastResult != MA_SUCCESS)
			return false;
	}

	return !resume || HL_NAME(pcm_stream_pause)(handle, false);
}
DEFINE_PRIM(_BOOL, pcm_stream_flush, _STREAM_SINK);

HL_PRIM int HL_NAME(pcm_stream_write)(bael_pcm_stream_sink* handle, vbyte* data, int length, int frames) {
	pcm_stream* stream = handle->stream;

	if (frames <= 0)
		return 0;

	if (length < 0 || (size_t)frames > (size_t)length / sizeof(float) / stream->input_channels) {
		lastResult = MA_INVALID_ARGS;
		return 0;
	}

	uint64_t written = counter_load(&stream->written);
	uint64_t free_frames = stream->capacity - (written - counter_load(&stream->played));
	uint32_t count = (uint32_t)((uint64_t)frames < free_frames ? frames : free_frames);
	uint32_t done = 0;

	// channel conversion writes the contiguous spans of the ring on the producer
	while (done < count) {
		uint32_t offset = (uint32_t)((written + done) % stream->capacity);
		uint32_t span = stream->capacity - offset;

		if (span > count - done)
			span = count - done;

		float* target = stream->samples + (size_t)offset * stream->output_channels;
		const float* source = (const float*)data + (size_t)done * stream->input_channels;
		lastResult = ma_channel_converter_process_pcm_frames(&stream->converter, target, source, span);

		if (lastResult != MA_SUCCESS)
			break;

		if (stream->filter_ready) {
			lastResult = ma_lpf_process_pcm_frames(&stream->antialias, target, target, span);

			if (lastResult != MA_SUCCESS)
				break;
		}

		done += span;
	}

	counter_store(&stream->written, written + done);

	return (int)done;
}
DEFINE_PRIM(_I32, pcm_stream_write, _STREAM_SINK _BYTES _I32 _I32);

HL_PRIM int HL_NAME(pcm_stream_buffered)(bael_pcm_stream_sink* handle) {
	pcm_stream* stream = handle->stream;
	return (int)(counter_load(&stream->written) - counter_load(&stream->played));
}
DEFINE_PRIM(_I32, pcm_stream_buffered, _STREAM_SINK);

HL_PRIM double HL_NAME(pcm_stream_played)(bael_pcm_stream_sink* handle) {
	return (double)counter_load(&handle->stream->played);
}
DEFINE_PRIM(_F64, pcm_stream_played, _STREAM_SINK);

HL_PRIM void HL_NAME(pcm_stream_volume)(bael_pcm_stream_sink* handle, double volume) {
	ma_node_set_output_bus_volume(&handle->stream->node, 0, (float)volume);
}
DEFINE_PRIM(_VOID, pcm_stream_volume, _STREAM_SINK _F64);
