/*
 * Queued PCM playback. Control operations run on the application thread.
 * The mixer owns its read cursor; publishing and retiring FIFO entries are
 * lock-free. All mixer-reachable data is native memory, not HashLink objects.
 */
#include "allocator.h"
#include "utils.h"
#include "dsp.h"
#include "hrtf.h"
#include <stdlib.h>
#include <float.h>
#include <math.h>
#include <stdint.h>

#define queue_min(x, y) ((x) < (y) ? (x) : (y))
#define queue_max(x, y) ((x) > (y) ? (x) : (y))
#define QUEUE_CAPACITY 64u
#define QUEUE_CHANNELS 2u
#define _QUEUE_DRIVER _ABSTRACT(bael_audio_queue_driver)
#define _QUEUE_SOURCE _ABSTRACT(bael_audio_queue_source)
#define _QUEUE_BUFFER _ABSTRACT(bael_audio_queue_buffer)

// sequence numbers can wrap safely because only 64 slots can be live
#ifdef _MSC_VER
typedef volatile LONG queue_atomic;
static uint32_t queue_load(queue_atomic* a) {
	return (uint32_t)InterlockedCompareExchange(a, 0, 0);
}

static void queue_store(queue_atomic* a, uint32_t value) {
	InterlockedExchange(a, (LONG)value);
}
#else
typedef uint32_t queue_atomic;
static uint32_t queue_load(queue_atomic* a) {
	return __atomic_load_n(a, __ATOMIC_ACQUIRE);
}

static void queue_store(queue_atomic* a, uint32_t value) {
	__atomic_store_n(a, value, __ATOMIC_RELEASE);
}
#endif

typedef struct queue_pcm {
	unsigned refs; // control thread only: the audio thread never frees buffers
	uint32_t frames;
	uint32_t rate;
	float samples[];
} queue_pcm;

typedef struct queue_buffer queue_buffer;

typedef struct queue_slot {
	queue_pcm* pcm;
	queue_buffer* buffer;
	uint32_t start; // offset in playback-rate PCM
	uint32_t original_start;
	uint32_t original_frames;
	bool end;

	// audio thread only, except reset before attaching sound
	uint32_t fetched;
	uint64_t timeline_start;
	uint64_t hrtf_eos_frame; // mixer-output frame deadline for final HRTF drain
	bool started;

	// original-rate frames emitted after original_start
	queue_atomic presented;
} queue_slot;

typedef struct queue_context queue_context;
typedef struct queue_source queue_source;
struct queue_buffer {
	queue_context* owner;
	struct queue_buffer* next;
	queue_pcm* pcm;
	unsigned refs; // one handle ref + one for each queued entry
};
typedef struct queue_meter {
	ma_node_base node;
	queue_source* source;
} queue_meter;

struct queue_source {
	ma_data_source_base base;
	ma_sound sound;
	queue_meter meter;
	queue_context* owner;
	queue_source* next;
	queue_slot slots[QUEUE_CAPACITY];
	uint32_t retired; // main/control thread only
	uint32_t written; // main/control thread only
	queue_atomic published;
	queue_atomic processed;
	uint32_t read;           // audio thread only
	uint32_t present;        // audio thread only
	uint64_t fetched_frames; // audio thread timeline, including underrun silence
	uint64_t sample_offset;  // control thread: consumed chunks since the last EOS
	uint32_t rate;
	uint32_t output_channels;
	bool initialized;
	bool stopped;
	float volume;
	float pitch;
	bool spatial;
	float position[3], direction[3], velocity[3];
	float rolloff, ref_distance, max_distance;
	bael_hrtf_source* hrtf;
	uint64_t hrtf_mixed_frames;
	queue_atomic lowpass; // 0 disabled; 1..10001 normalized gainHF
	uint32_t filter_key;  // mixer-only parameters and history
	float filter_b0, filter_b1, filter_b2, filter_a1, filter_a2;
	float filter_z1[MA_MAX_CHANNELS], filter_z2[MA_MAX_CHANNELS];
	bael_audio_dsp* dsp; // atomically published, owned by control thread
};

struct queue_context {
	queue_source* sources;
	queue_buffer* buffers;
	ma_sound_group group;
	bool group_initialized;
	bool leased;
	bool hrtf_checked;
	bael_hrtf_context* hrtf;
	float listener_position[3], listener_forward[3], listener_up[3], listener_velocity[3];
};

typedef struct bael_audio_queue_driver {
	void (*finalize)(struct bael_audio_queue_driver*);
	queue_context* context;
} bael_audio_queue_driver;

typedef struct bael_audio_queue_source {
	void (*finalize)(struct bael_audio_queue_source*);
	queue_source* source;
} bael_audio_queue_source;

typedef struct bael_audio_queue_buffer {
	void (*finalize)(struct bael_audio_queue_buffer*);
	queue_buffer* buffer;
} bael_audio_queue_buffer;

// publish once on first use and free only after the meter detaches
static bael_audio_dsp* queue_dsp_load(queue_source* s) {
#ifdef _MSC_VER
	return (bael_audio_dsp*)InterlockedCompareExchangePointer((PVOID volatile*)&s->dsp, NULL, NULL);
#else
	return __atomic_load_n(&s->dsp, __ATOMIC_ACQUIRE);
#endif
}

static void queue_dsp_store(queue_source* s, bael_audio_dsp* dsp) {
#ifdef _MSC_VER
	InterlockedExchangePointer((PVOID volatile*)&s->dsp, dsp);
#else
	__atomic_store_n(&s->dsp, dsp, __ATOMIC_RELEASE);
#endif
}

static bael_audio_dsp* queue_dsp_get(queue_source* s, bool enabled) {
	bael_audio_dsp* dsp = queue_dsp_load(s);

	if (dsp == NULL && enabled) {
		dsp = bael_dsp_create(ma_engine_get_sample_rate(&engine), ma_engine_get_channels(&engine));

		if (dsp != NULL)
			queue_dsp_store(s, dsp);
		else
			lastResult = MA_OUT_OF_MEMORY;
	}

	return dsp;
}

static bool queue_dsp_check(bael_dsp_result result) {
	switch (result) {
		case BAEL_DSP_SUCCESS:
			lastResult = MA_SUCCESS;
			break;
		case BAEL_DSP_INVALID_ARGUMENT:
			lastResult = MA_INVALID_ARGS;
			break;
		case BAEL_DSP_OUT_OF_MEMORY:
			lastResult = MA_OUT_OF_MEMORY;
			break;
	}

	return result == BAEL_DSP_SUCCESS;
}

static queue_pcm* pcm_alloc(uint64_t frames, uint32_t rate) {
	if (frames > INT_MAX || frames > (SIZE_MAX - sizeof(queue_pcm)) / (QUEUE_CHANNELS * sizeof(float))) {
		lastResult = MA_TOO_BIG;

		return NULL;
	}

	queue_pcm* p = (queue_pcm*)bael_malloc(sizeof(queue_pcm) + (size_t)frames * QUEUE_CHANNELS * sizeof(float));

	if (p == NULL) {
		lastResult = MA_OUT_OF_MEMORY;

		return NULL;
	}

	p->refs = 1;
	p->frames = (uint32_t)frames;
	p->rate = rate;

	return p;
}

static void pcm_release(queue_pcm* p) {
	if (p != NULL && --p->refs == 0)
		bael_free(p);
}

static queue_pcm* pcm_convert(const void* data, uint32_t frames, ma_format format, uint32_t channels, uint32_t in_rate, uint32_t out_rate) {
	uint64_t converted = frames;

	if (frames != 0 && in_rate != out_rate)
		converted = ma_convert_frames(NULL, 0, ma_format_f32, QUEUE_CHANNELS, out_rate, data, frames, format, channels, in_rate);

	if (frames != 0 && converted == 0) {
		lastResult = MA_INVALID_ARGS;

		return NULL;
	}

	queue_pcm* result = pcm_alloc(converted, out_rate);

	if (result == NULL)
		return NULL;

	if (converted != 0) {
		uint64_t n = ma_convert_frames(result->samples, converted, ma_format_f32, QUEUE_CHANNELS, out_rate, data, frames, format, channels, in_rate);

		if (n == 0 || n > converted) {
			pcm_release(result);
			lastResult = MA_INVALID_DATA;

			return NULL;
		}

		result->frames = (uint32_t)n;
	}

	lastResult = MA_SUCCESS;

	return result;
}

static queue_slot* queue_at(queue_source* s, uint32_t i) {
	return &s->slots[i % QUEUE_CAPACITY];
}

// feed silence on underrun to keep the resampler alive for the next buffer
static ma_result queue_read(ma_data_source* raw, void* output, ma_uint64 frames, ma_uint64* frames_read) {
	queue_source* s = (queue_source*)raw;
	float* dest = (float*)output;
	uint64_t done = 0;
	uint32_t end = queue_load(&s->published);

	while (done < frames && s->read != end) {
		queue_slot* entry = queue_at(s, s->read);

		if (!entry->started) {
			entry->timeline_start = s->fetched_frames + done;
			entry->started = true;
		}

		uint32_t left = entry->pcm->frames - entry->start - entry->fetched;
		uint64_t count = queue_min((uint64_t)left, frames - done);

		if (count != 0 && dest != NULL)
			memcpy(dest + done * QUEUE_CHANNELS, entry->pcm->samples + (size_t)(entry->start + entry->fetched) * QUEUE_CHANNELS, (size_t)count * QUEUE_CHANNELS * sizeof(float));

		done += count;
		entry->fetched += (uint32_t)count;

		if (entry->fetched == entry->pcm->frames - entry->start)
			++s->read;
	}

	if (done < frames && dest != NULL)
		memset(dest + done * QUEUE_CHANNELS, 0, (size_t)(frames - done) * QUEUE_CHANNELS * sizeof(float));

	s->fetched_frames += frames;

	if (frames_read != NULL)
		*frames_read = frames;
	return MA_SUCCESS;
}

static ma_result queue_format(ma_data_source* raw, ma_format* format, ma_uint32* channels, ma_uint32* rate, ma_channel* map, size_t map_size) {
	queue_source* s = (queue_source*)raw;

	if (format != NULL)
		*format = ma_format_f32;
	if (channels != NULL)
		*channels = QUEUE_CHANNELS;
	if (rate != NULL)
		*rate = s->rate;
	if (map != NULL)
		ma_channel_map_init_standard(ma_standard_channel_map_default, map, map_size, QUEUE_CHANNELS);

	return MA_SUCCESS;
}

static ma_result queue_cursor(ma_data_source* raw, ma_uint64* cursor) {
	*cursor = ((queue_source*)raw)->fetched_frames;
	return MA_SUCCESS;
}

static ma_result queue_seek(ma_data_source* raw, ma_uint64 frame) {
	(void)raw;
	(void)frame;

	// seek by requeuing the first buffer with a frame offset
	return MA_NOT_IMPLEMENTED;
}

static const ma_data_source_vtable queue_vtable = { queue_read, queue_seek, queue_format, queue_cursor, NULL, NULL, MA_DATA_SOURCE_SELF_MANAGED_RANGE_AND_LOOP_POINT };

// wait for the mixer to consume cached PCM before retiring a buffer
static void queue_publish_position(queue_source* s) {
	uint64_t processed = s->fetched_frames - s->sound.processingCacheFramesRemaining;

	// even at normal speed the resampler holds back one frame
	uint64_t latency = ma_resampler_get_input_latency(&s->sound.engineNode.resampler);
	const uint64_t consumed_before_hrtf = processed > latency ? processed - latency : 0;

	if (s->hrtf) {
		const double ratio = (double)s->rate / ma_engine_get_sample_rate(&engine);
		latency += (uint64_t)ceil(bael_hrtf_latency(s->hrtf) * ratio * ma_sound_get_pitch(&s->sound));
	}

	processed = processed > latency ? processed - latency : 0;

	uint32_t end = queue_load(&s->published);

	while (s->present != end) {
		queue_slot* entry = queue_at(s, s->present);

		if (!entry->started || processed < entry->timeline_start)
			break;

		uint64_t consumed = processed - entry->timeline_start;
		uint32_t length = entry->pcm->frames - entry->start;
		uint32_t original_length = entry->original_frames - entry->original_start;

		// measure the final HRTF tail in output frames since pitch changes input latency
		if (s->hrtf && entry->end && s->present != s->read && consumed_before_hrtf >= entry->timeline_start + length) {
			if (!entry->hrtf_eos_frame)
				entry->hrtf_eos_frame = s->hrtf_mixed_frames + bael_hrtf_latency(s->hrtf);

			if (s->hrtf_mixed_frames < entry->hrtf_eos_frame)
				break;
		}

		if (s->present != s->read && consumed >= length) {
			queue_store(&entry->presented, original_length);
			++s->present;
			queue_store(&s->processed, s->present);

			// the control thread can now reuse this slot
			continue;
		}

		uint32_t elapsed = length == 0 ? 0 : (uint32_t)((queue_min(consumed, (uint64_t)entry->fetched) * original_length) / length);

		// keep the cursor monotonic across pitch changes
		uint32_t previous = queue_load(&entry->presented);

		if (elapsed > previous)
			queue_store(&entry->presented, elapsed);

		break;
	}
}

static void queue_filter(queue_source* s, float* pcm, uint32_t frames) {
	uint32_t key = queue_load(&s->lowpass);

	if (key != s->filter_key) {
		s->filter_key = key;

		if (key == 0 || key == 10001) {
			memset(s->filter_z1, 0, sizeof(s->filter_z1));
			memset(s->filter_z2, 0, sizeof(s->filter_z2));
		} else {
			// match the browser's normalized Butterworth cutoff
			double rate = ma_engine_get_sample_rate(&engine);
			double high = rate * .5;
			double low = queue_min(40.0, high);
			double cutoff = low * pow(high / low, (key - 1) / 10000.0);
			cutoff = queue_min(cutoff, rate * .499);

			double w = (2 * 3.14159265358979323846 * cutoff) / rate;
			double cosine = cos(w), a = sin(w) / 1.414213562373095;
			double norm = 1 / (1 + a);
			s->filter_b0 = (float)((1 - cosine) * .5 * norm);
			s->filter_b1 = (float)((1 - cosine) * norm);
			s->filter_b2 = s->filter_b0;
			s->filter_a1 = (float)(-2 * cosine * norm);
			s->filter_a2 = (float)((1 - a) * norm);
		}
	}

	if (key == 0 || key == 10001)
		return;

	for (uint32_t i = 0; i < frames; ++i) {
		for (uint32_t c = 0; c < s->output_channels; ++c) {
			float x = pcm[(size_t)i * s->output_channels + c];
			float y = s->filter_b0 * x + s->filter_z1[c];
			s->filter_z1[c] = s->filter_b1 * x - s->filter_a1 * y + s->filter_z2[c];
			s->filter_z2[c] = s->filter_b2 * x - s->filter_a2 * y;
			pcm[(size_t)i * s->output_channels + c] = y;
		}
	}

	// avoid denormal stalls when fading into silence
	for (uint32_t c = 0; c < s->output_channels; ++c) {
		if (fabsf(s->filter_z1[c]) < 1e-20f)
			s->filter_z1[c] = 0;

		if (fabsf(s->filter_z2[c]) < 1e-20f)
			s->filter_z2[c] = 0;
	}
}

static void queue_meter_process(ma_node* node, const float** in, ma_uint32* in_count, float** out, ma_uint32* out_count) {
	queue_source* s = ((queue_meter*)node)->source;
	(void)in;
	(void)in_count;

	// the pass-through node shares its input and output buffers
	bael_hrtf_process(s->hrtf, out[0], *out_count);

	if (s->hrtf)
		s->hrtf_mixed_frames += *out_count;

	queue_filter(s, out[0], *out_count);
	bael_dsp_process(queue_dsp_load(s), out[0], *out_count);
	queue_publish_position(s);
}

static const ma_node_vtable meter_vtable = { queue_meter_process, NULL, 1, 1, MA_NODE_FLAG_PASSTHROUGH };

static void queue_apply_spatial(queue_source* s) {
	if (s->hrtf) {
		queue_context* c = s->owner;
		float direction[3];

		float distance = bael_hrtf_relative(s->position, c->listener_position, c->listener_forward, c->listener_up, direction);
		float attenuation = 1.f, doppler = 1.f;

		if (s->spatial) {
			float d = queue_max(s->ref_distance, queue_min(distance, s->max_distance));
			attenuation = s->ref_distance / (s->ref_distance + s->rolloff * (d - s->ref_distance));

			if (distance > 1e-6f) {
				float source_velocity = 0, listener_velocity = 0;

				for (uint32_t i = 0; i < 3; i++) {
					float axis = (s->position[i] - c->listener_position[i]) / distance;
					source_velocity += axis * s->velocity[i];
					listener_velocity += axis * c->listener_velocity[i];
				}

				// keep Doppler active when HRTF bypasses the engine spatializer
				const float speed = 343.3f, limit = speed * .9f;
				source_velocity = queue_max(-limit, queue_min(limit, source_velocity));
				listener_velocity = queue_max(-limit, queue_min(limit, listener_velocity));
				doppler = (speed + listener_velocity) / (speed + source_velocity);
			}
		}

		bael_hrtf_set(s->hrtf, s->spatial, direction[0], direction[1], direction[2], attenuation);

		if (s->initialized) {
			ma_sound_set_spatialization_enabled(&s->sound, false);
			ma_sound_set_pitch(&s->sound, queue_max(.001f, queue_min(32.f, s->pitch * doppler)));
		}

		return;
	}

	if (!s->initialized)
		return;

	ma_sound_set_spatialization_enabled(&s->sound, s->spatial);

	if (!s->spatial)
		return;

	ma_sound_set_positioning(&s->sound, ma_positioning_absolute);
	ma_sound_set_position(&s->sound, s->position[0], s->position[1], s->position[2]);
	ma_sound_set_direction(&s->sound, s->direction[0], s->direction[1], s->direction[2]);
	ma_sound_set_velocity(&s->sound, s->velocity[0], s->velocity[1], s->velocity[2]);
	ma_sound_set_attenuation_model(&s->sound, ma_attenuation_model_inverse);
	ma_sound_set_rolloff(&s->sound, s->rolloff);
	ma_sound_set_min_distance(&s->sound, s->ref_distance);
	ma_sound_set_max_distance(&s->sound, s->max_distance);
}

static void queue_stop(queue_source* s) {
	if (s->initialized) {
		// detach waits for mixer reads and drops cached input before we free PCM
		ma_node_uninit(&s->meter.node, NULL);
		ma_sound_uninit(&s->sound);
		s->initialized = false;
	}

	s->stopped = true;
	s->sample_offset = 0;

	if (s->retired == s->written)
		s->rate = 0;

	queue_store(&s->processed, s->written);
}

static void queue_buffer_release(queue_buffer* b) {
	if (b != NULL && --b->refs == 0)
		bael_free(b);
}

static void queue_entry_release(queue_slot* entry) {
	pcm_release(entry->pcm);
	entry->pcm = NULL;
	queue_buffer_release(entry->buffer);
	entry->buffer = NULL;
}

static void queue_clear(queue_source* s) {
	queue_stop(s);
	bael_dsp_destroy(queue_dsp_load(s));
	queue_dsp_store(s, NULL);

	while (s->retired != s->written) {
		queue_slot* entry = queue_at(s, s->retired++);
		queue_entry_release(entry);
	}

	s->rate = 0;
}

static void queue_source_detach(queue_source* s) {
	if (s == NULL || s->owner == NULL)
		return;

	queue_clear(s);
	bael_hrtf_source_destroy(s->hrtf);
	s->hrtf = NULL;
	queue_source** link = &s->owner->sources;

	while (*link != NULL && *link != s)
		link = &(*link)->next;

	if (*link == s)
		*link = s->next;
	s->owner = NULL;
	s->next = NULL;
}

static void source_finalize(bael_audio_queue_source* handle) {
	if (handle->source != NULL) {
		queue_source_detach(handle->source);
		ma_data_source_uninit(&handle->source->base);
		bael_free(handle->source);
		handle->source = NULL;
	}

	handle->finalize = NULL;
}

static void queue_buffer_detach(queue_buffer* b) {
	if (b == NULL || b->owner == NULL)
		return;

	queue_buffer** link = &b->owner->buffers;

	while (*link != NULL && *link != b)
		link = &(*link)->next;

	if (*link == b)
		*link = b->next;
	b->owner = NULL;
	b->next = NULL;
	pcm_release(b->pcm);
	b->pcm = NULL;
}

static void buffer_finalize(bael_audio_queue_buffer* handle) {
	if (handle->buffer != NULL) {
		queue_buffer_detach(handle->buffer);
		queue_buffer_release(handle->buffer);
		handle->buffer = NULL;
	}

	handle->finalize = NULL;
}

static void driver_finalize(bael_audio_queue_driver* handle) {
	queue_context* c = handle->context;

	if (c != NULL) {
		while (c->sources != NULL)
			queue_source_detach(c->sources); // handles may still be alive
		while (c->buffers != NULL)
			queue_buffer_detach(c->buffers);
		bael_hrtf_destroy(c->hrtf);

		if (c->group_initialized)
			ma_sound_group_uninit(&c->group);

		if (c->leased)
			queue_engine_release();

		bael_free(c);
		handle->context = NULL;
	}

	handle->finalize = NULL;
}

static queue_context* driver_context(bael_audio_queue_driver* handle) {
	return handle == NULL ? NULL : handle->context;
}

static queue_source* valid_source(bael_audio_queue_driver* driver, bael_audio_queue_source* handle) {
	if (driver_context(driver) == NULL || handle == NULL || handle->source == NULL || handle->source->owner != driver->context) {
		lastResult = MA_INVALID_ARGS;

		return NULL;
	}

	return handle->source;
}

static queue_buffer* valid_buffer(bael_audio_queue_driver* driver, bael_audio_queue_buffer* handle) {
	if (driver_context(driver) == NULL || handle == NULL || handle->buffer == NULL || handle->buffer->owner != driver->context) {
		lastResult = MA_INVALID_ARGS;

		return NULL;
	}

	return handle->buffer;
}

// the first buffer sets the rate so adjacent chunks share resampler history
static ma_result queue_start(queue_source* s) {
	if (s->initialized)
		return MA_SUCCESS;

	if (s->rate == 0) {
		s->stopped = false; // play requested before first buffer was supplied
		return MA_SUCCESS;
	}

	bael_hrtf_reset(s->hrtf);
	s->hrtf_mixed_frames = 0;
	s->sample_offset = 0;
	s->read = s->present = s->retired;
	s->fetched_frames = 0;
	s->filter_key = UINT32_MAX;
	memset(s->filter_z1, 0, sizeof(s->filter_z1));
	memset(s->filter_z2, 0, sizeof(s->filter_z2));
	queue_store(&s->processed, s->retired);

	for (uint32_t i = s->retired; i != s->written; ++i) {
		queue_slot* entry = queue_at(s, i);
		entry->started = false;
		entry->hrtf_eos_frame = 0;
		entry->fetched = 0;
		queue_store(&entry->presented, 0);
	}

	s->output_channels = ma_engine_get_channels(&engine);

	ma_node_config cfg = ma_node_config_init();
	cfg.vtable = &meter_vtable;
	cfg.pInputChannels = &s->output_channels;
	cfg.pOutputChannels = &s->output_channels;
	s->meter.source = s;

	ma_result result = ma_node_init(ma_engine_get_node_graph(&engine), &cfg, NULL, &s->meter.node);

	if (result != MA_SUCCESS)
		return result;

	result = ma_sound_init_from_data_source(&engine, &s->base, MA_SOUND_FLAG_NO_DEFAULT_ATTACHMENT, NULL, &s->sound);

	if (result != MA_SUCCESS) {
		ma_node_uninit(&s->meter.node, NULL);

		return result;
	}

	result = ma_node_attach_output_bus(&s->sound, 0, &s->meter.node, 0);

	if (result == MA_SUCCESS)
		result = ma_node_attach_output_bus(&s->meter.node, 0, &s->owner->group, 0);

	if (result != MA_SUCCESS) {
		ma_node_uninit(&s->meter.node, NULL);
		ma_sound_uninit(&s->sound);

		return result;
	}

	s->initialized = true;
	ma_sound_set_volume(&s->sound, s->volume);
	ma_sound_set_pitch(&s->sound, s->pitch);
	queue_apply_spatial(s);
	result = ma_sound_start(&s->sound);

	if (result != MA_SUCCESS)
		queue_stop(s);
	else
		s->stopped = false;

	return result;
}

HL_PRIM bael_audio_queue_driver* HL_NAME(queue_create)(void) {
	bael_audio_queue_driver* handle = (bael_audio_queue_driver*)hl_gc_alloc_finalizer(sizeof(*handle));
	memset(handle, 0, sizeof(*handle));

	queue_context* c = (queue_context*)bael_calloc(1, sizeof(*c));

	if (c == NULL) {
		lastResult = MA_OUT_OF_MEMORY;

		return NULL;
	}

	if (!queue_engine_acquire()) {
		bael_free(c);

		return NULL;
	}

	c->leased = true;
	lastResult = ma_sound_group_init(&engine, MA_SOUND_FLAG_NO_SPATIALIZATION | MA_SOUND_FLAG_NO_PITCH, NULL, &c->group);

	if (lastResult != MA_SUCCESS) {
		queue_engine_release();
		bael_free(c);

		return NULL;
	}

	c->group_initialized = true;
	c->listener_forward[2] = -1;
	c->listener_up[1] = 1;
	handle->context = c;
	handle->finalize = driver_finalize;

	return handle;
}
DEFINE_PRIM(_QUEUE_DRIVER, queue_create, _NO_ARG);

HL_PRIM void HL_NAME(queue_dispose)(bael_audio_queue_driver* driver) {
	if (driver != NULL)
		driver_finalize(driver);
}
DEFINE_PRIM(_VOID, queue_dispose, _QUEUE_DRIVER);

HL_PRIM int HL_NAME(queue_sample_rate)(bael_audio_queue_driver* driver) {
	return driver_context(driver) == NULL ? 0 : (int)ma_engine_get_sample_rate(&engine);
}
DEFINE_PRIM(_I32, queue_sample_rate, _QUEUE_DRIVER);

HL_PRIM void HL_NAME(queue_set_master_volume)(bael_audio_queue_driver* driver, double value) {
	if (driver_context(driver) != NULL && isfinite(value))
		ma_sound_group_set_volume(&driver->context->group, (float)queue_max(0, queue_min(value, FLT_MAX)));
}
DEFINE_PRIM(_VOID, queue_set_master_volume, _QUEUE_DRIVER _F64);

HL_PRIM void HL_NAME(queue_set_listener)(bael_audio_queue_driver* driver, double px, double py, double pz, double dx, double dy, double dz, double ux, double uy, double uz, double vx, double vy, double vz) {
	if (driver_context(driver) == NULL)
		return;

	ma_engine_listener_set_position(&engine, 0, (float)px, (float)py, (float)pz);
	ma_engine_listener_set_direction(&engine, 0, (float)dx, (float)dy, (float)dz);
	ma_engine_listener_set_world_up(&engine, 0, (float)ux, (float)uy, (float)uz);
	ma_engine_listener_set_velocity(&engine, 0, (float)vx, (float)vy, (float)vz);

	queue_context* c = driver->context;
	c->listener_position[0] = (float)px;
	c->listener_position[1] = (float)py;
	c->listener_position[2] = (float)pz;
	c->listener_forward[0] = (float)dx;
	c->listener_forward[1] = (float)dy;
	c->listener_forward[2] = (float)dz;
	c->listener_up[0] = (float)ux;
	c->listener_up[1] = (float)uy;
	c->listener_up[2] = (float)uz;
	c->listener_velocity[0] = (float)vx;
	c->listener_velocity[1] = (float)vy;
	c->listener_velocity[2] = (float)vz;

	for (queue_source* s = c->sources; s; s = s->next)
		if (s->hrtf)
			queue_apply_spatial(s);
}
DEFINE_PRIM(_VOID, queue_set_listener, _QUEUE_DRIVER _F64 _F64 _F64 _F64 _F64 _F64 _F64 _F64 _F64 _F64 _F64 _F64);

HL_PRIM bael_audio_queue_source* HL_NAME(queue_create_source)(bael_audio_queue_driver* driver) {
	queue_context* c = driver_context(driver);

	if (c == NULL) {
		lastResult = MA_INVALID_ARGS;

		return NULL;
	}

	bael_audio_queue_source* handle = (bael_audio_queue_source*)hl_gc_alloc_finalizer(sizeof(*handle));
	memset(handle, 0, sizeof(*handle));

	queue_source* s = (queue_source*)bael_calloc(1, sizeof(*s));

	if (s == NULL) {
		lastResult = MA_OUT_OF_MEMORY;

		return NULL;
	}

	ma_data_source_config cfg = ma_data_source_config_init();
	cfg.vtable = &queue_vtable;
	lastResult = ma_data_source_init(&cfg, &s->base);

	if (lastResult != MA_SUCCESS) {
		bael_free(s);

		return NULL;
	}

	s->owner = c;
	s->next = c->sources;
	c->sources = s;
	s->volume = s->pitch = 1;
	s->rolloff = s->ref_distance = 1;
	s->max_distance = FLT_MAX;
	s->direction[2] = -1;
	s->stopped = true;
	handle->source = s;
	handle->finalize = source_finalize;

	return handle;
}
DEFINE_PRIM(_QUEUE_SOURCE, queue_create_source, _QUEUE_DRIVER);

HL_PRIM void HL_NAME(queue_destroy_source)(bael_audio_queue_driver* driver, bael_audio_queue_source* source) {
	if (valid_source(driver, source) != NULL)
		source_finalize(source);
}
DEFINE_PRIM(_VOID, queue_destroy_source, _QUEUE_DRIVER _QUEUE_SOURCE);

HL_PRIM bool HL_NAME(queue_play_source)(bael_audio_queue_driver* driver, bael_audio_queue_source* source) {
	queue_source* s = valid_source(driver, source);

	if (s == NULL)
		return false;

	lastResult = queue_start(s);

	return lastResult == MA_SUCCESS;
}
DEFINE_PRIM(_BOOL, queue_play_source, _QUEUE_DRIVER _QUEUE_SOURCE);

HL_PRIM void HL_NAME(queue_stop_source)(bael_audio_queue_driver* driver, bael_audio_queue_source* source) {
	queue_source* s = valid_source(driver, source);

	if (s != NULL) {
		queue_stop(s);
		bael_dsp_reset(queue_dsp_load(s));
	}
}
DEFINE_PRIM(_VOID, queue_stop_source, _QUEUE_DRIVER _QUEUE_SOURCE);

HL_PRIM void HL_NAME(queue_set_volume)(bael_audio_queue_driver* driver, bael_audio_queue_source* source, double value) {
	queue_source* s = valid_source(driver, source);

	if (s == NULL || !isfinite(value))
		return;

	s->volume = (float)queue_max(0, queue_min(value, FLT_MAX));

	if (s->initialized)
		ma_sound_set_volume(&s->sound, s->volume);
}
DEFINE_PRIM(_VOID, queue_set_volume, _QUEUE_DRIVER _QUEUE_SOURCE _F64);

HL_PRIM bool HL_NAME(queue_set_pitch)(bael_audio_queue_driver* driver, bael_audio_queue_source* source, double pitch) {
	queue_source* s = valid_source(driver, source);

	if (s == NULL || !isfinite(pitch) || pitch < .001 || pitch > 32.) {
		lastResult = MA_INVALID_ARGS;

		return false;
	}

	s->pitch = (float)pitch;

	if (s->hrtf)
		queue_apply_spatial(s);
	else if (s->initialized)
		ma_sound_set_pitch(&s->sound, s->pitch);

	return true;
}
DEFINE_PRIM(_BOOL, queue_set_pitch, _QUEUE_DRIVER _QUEUE_SOURCE _F64);

HL_PRIM void HL_NAME(queue_set_spatial)(bael_audio_queue_driver* driver, bael_audio_queue_source* source, bool enabled, double px, double py, double pz, double dx, double dy, double dz, double rolloff, double ref_dist, double max_dist, double vx,
                                        double vy, double vz) {
	queue_source* s = valid_source(driver, source);

	if (s == NULL)
		return;

	s->spatial = enabled;

	if (enabled) {
		s->position[0] = (float)px;
		s->position[1] = (float)py;
		s->position[2] = (float)pz;
		s->direction[0] = (float)dx;
		s->direction[1] = (float)dy;
		s->direction[2] = (float)dz;
		s->velocity[0] = (float)vx;
		s->velocity[1] = (float)vy;
		s->velocity[2] = (float)vz;
		s->rolloff = (float)queue_max(0, rolloff);
		s->ref_distance = (float)queue_max(.0001, ref_dist);
		s->max_distance = (float)queue_min(FLT_MAX, queue_max(s->ref_distance, max_dist));
	}

	queue_apply_spatial(s);
}
DEFINE_PRIM(_VOID, queue_set_spatial, _QUEUE_DRIVER _QUEUE_SOURCE _BOOL _F64 _F64 _F64 _F64 _F64 _F64 _F64 _F64 _F64 _F64 _F64 _F64);

static bool queue_has_hrtf(queue_context* c) {
	if (!c || ma_engine_get_channels(&engine) != 2)
		return false;

	if (!c->hrtf_checked) {
		c->hrtf_checked = true;
		c->hrtf = bael_hrtf_create(ma_engine_get_sample_rate(&engine));
	}

	return c->hrtf != NULL;
}

HL_PRIM bool HL_NAME(queue_has_hrtf)(bael_audio_queue_driver* driver) {
	return queue_has_hrtf(driver_context(driver));
}
DEFINE_PRIM(_BOOL, queue_has_hrtf, _QUEUE_DRIVER);

HL_PRIM bool HL_NAME(queue_set_hrtf)(bael_audio_queue_driver* driver, bael_audio_queue_source* source, bool enabled) {
	queue_source* s = valid_source(driver, source);

	if (!s)
		return false;

	if ((s->hrtf != NULL) == enabled)
		return true;

	// switch spatializers only while stopped to avoid losing queued PCM
	if (s->initialized)
		return false;

	if (!enabled) {
		bael_hrtf_source_destroy(s->hrtf);
		s->hrtf = NULL;

		return true;
	}

	if (!queue_has_hrtf(s->owner))
		return false;

	s->hrtf = bael_hrtf_source_create(s->owner->hrtf);

	if (!s->hrtf)
		return false;

	queue_apply_spatial(s);

	return true;
}
DEFINE_PRIM(_BOOL, queue_set_hrtf, _QUEUE_DRIVER _QUEUE_SOURCE _BOOL);

HL_PRIM void HL_NAME(queue_set_lowpass)(bael_audio_queue_driver* driver, bael_audio_queue_source* source, bool enabled, double gain) {
	queue_source* s = valid_source(driver, source);

	if (s == NULL)
		return;

	uint32_t key = enabled && isfinite(gain) ? 1 + (uint32_t)(queue_max(0, queue_min(1, gain)) * 10000 + .5) : 0;
	queue_store(&s->lowpass, key);
}
DEFINE_PRIM(_VOID, queue_set_lowpass, _QUEUE_DRIVER _QUEUE_SOURCE _BOOL _F64);

HL_PRIM bool HL_NAME(queue_set_highpass)(bael_audio_queue_driver* driver, bael_audio_queue_source* source, bool enabled, double cutoff, double q) {
	queue_source* s = valid_source(driver, source);

	if (s == NULL)
		return false;

	bael_audio_dsp* dsp = queue_dsp_get(s, enabled);

	if (dsp == NULL)
		return !enabled;

	return queue_dsp_check(bael_dsp_set_highpass(dsp, enabled, cutoff, q));
}
DEFINE_PRIM(_BOOL, queue_set_highpass, _QUEUE_DRIVER _QUEUE_SOURCE _BOOL _F64 _F64);

HL_PRIM bool HL_NAME(queue_set_equalizer)(bael_audio_queue_driver* driver, bael_audio_queue_source* source, bool enabled, double low_gain, double mid_gain, double high_gain, double low_hz, double mid_hz, double high_hz, double mid_q) {
	queue_source* s = valid_source(driver, source);

	if (s == NULL)
		return false;

	bael_audio_dsp* dsp = queue_dsp_get(s, enabled);

	if (dsp == NULL)
		return !enabled;

	return queue_dsp_check(bael_dsp_set_equalizer(dsp, enabled, low_gain, mid_gain, high_gain, low_hz, mid_hz, high_hz, mid_q));
}
DEFINE_PRIM(_BOOL, queue_set_equalizer, _QUEUE_DRIVER _QUEUE_SOURCE _BOOL _F64 _F64 _F64 _F64 _F64 _F64 _F64);

HL_PRIM bool HL_NAME(queue_set_delay)(bael_audio_queue_driver* driver, bael_audio_queue_source* source, bool enabled, double seconds, double feedback, double wet) {
	queue_source* s = valid_source(driver, source);

	if (s == NULL)
		return false;

	bael_audio_dsp* dsp = queue_dsp_get(s, enabled);

	if (dsp == NULL)
		return !enabled;

	return queue_dsp_check(bael_dsp_set_delay(dsp, enabled, seconds, feedback, wet));
}
DEFINE_PRIM(_BOOL, queue_set_delay, _QUEUE_DRIVER _QUEUE_SOURCE _BOOL _F64 _F64 _F64);

HL_PRIM bool HL_NAME(queue_set_reverb)(bael_audio_queue_driver* driver, bael_audio_queue_source* source, bool enabled, double wet, double decay, double damping, double pre_delay, double room_size) {
	queue_source* s = valid_source(driver, source);

	if (s == NULL)
		return false;

	bael_audio_dsp* dsp = queue_dsp_get(s, enabled);

	if (dsp == NULL)
		return !enabled;

	return queue_dsp_check(bael_dsp_set_reverb(dsp, enabled, wet, decay, damping, pre_delay, room_size));
}
DEFINE_PRIM(_BOOL, queue_set_reverb, _QUEUE_DRIVER _QUEUE_SOURCE _BOOL _F64 _F64 _F64 _F64 _F64);

HL_PRIM bael_audio_queue_buffer* HL_NAME(queue_create_buffer)(bael_audio_queue_driver* driver) {
	queue_context* c = driver_context(driver);

	if (c == NULL) {
		lastResult = MA_INVALID_ARGS;

		return NULL;
	}

	bael_audio_queue_buffer* handle = (bael_audio_queue_buffer*)hl_gc_alloc_finalizer(sizeof(*handle));
	memset(handle, 0, sizeof(*handle));

	queue_buffer* b = (queue_buffer*)bael_calloc(1, sizeof(*b));

	if (b == NULL) {
		lastResult = MA_OUT_OF_MEMORY;

		return NULL;
	}

	b->refs = 1;
	b->owner = c;
	b->next = c->buffers;
	c->buffers = b;
	handle->buffer = b;
	handle->finalize = buffer_finalize;

	return handle;
}
DEFINE_PRIM(_QUEUE_BUFFER, queue_create_buffer, _QUEUE_DRIVER);

HL_PRIM bool HL_NAME(queue_destroy_buffer)(bael_audio_queue_driver* driver, bael_audio_queue_buffer* buffer) {
	if (buffer == NULL || buffer->buffer == NULL)
		return true;

	queue_buffer* b = valid_buffer(driver, buffer);

	if (b == NULL || b->refs != 1) {
		lastResult = MA_INVALID_OPERATION;

		return false;
	}

	buffer_finalize(buffer);

	return true;
}
DEFINE_PRIM(_BOOL, queue_destroy_buffer, _QUEUE_DRIVER _QUEUE_BUFFER);

HL_PRIM bool HL_NAME(queue_set_buffer)(bael_audio_queue_driver* driver, bael_audio_queue_buffer* buffer, vbyte* data, int length, int size, int encoding, int channels, int rate) {
	static const ma_format formats[] = { ma_format_u8, ma_format_s16, ma_format_f32 };

	queue_buffer* b = valid_buffer(driver, buffer);

	if (b != NULL && b->refs != 1) {
		lastResult = MA_INVALID_OPERATION;

		return false;
	}

	if (b == NULL || length < 0 || size < 0 || size > length || encoding < 0 || encoding >= 3 || channels <= 0 || channels > MA_MAX_CHANNELS || rate <= 0 || rate > ma_standard_sample_rate_max || (size != 0 && data == NULL)) {
		lastResult = MA_INVALID_ARGS;

		return false;
	}

	uint32_t frame_size = ma_get_bytes_per_frame(formats[encoding], (uint32_t)channels);

	if ((uint32_t)size % frame_size != 0) {
		lastResult = MA_INVALID_ARGS;

		return false;
	}

	queue_pcm* p = pcm_convert(data, (uint32_t)size / frame_size, formats[encoding], (uint32_t)channels, rate, rate);

	if (p == NULL)
		return false;

	pcm_release(b->pcm);
	b->pcm = p;

	return true;
}
DEFINE_PRIM(_BOOL, queue_set_buffer, _QUEUE_DRIVER _QUEUE_BUFFER _BYTES _I32 _I32 _I32 _I32 _I32);

HL_PRIM bool HL_NAME(queue_push)(bael_audio_queue_driver* driver, bael_audio_queue_source* source, bael_audio_queue_buffer* buffer, int start, bool end) {
	queue_source* s = valid_source(driver, source);
	queue_buffer* b = valid_buffer(driver, buffer);

	if (s == NULL || b == NULL || b->pcm == NULL || start < 0 || (uint32_t)start > b->pcm->frames || (uint32_t)(s->written - s->retired) >= QUEUE_CAPACITY) {
		lastResult = MA_INVALID_ARGS;

		return false;
	}

	queue_pcm* pcm = b->pcm;
	uint32_t original_frames = pcm->frames;
	uint32_t original_start = (uint32_t)start;

	if (s->rate != 0 && s->rate != pcm->rate) {
		pcm = pcm_convert(pcm->samples, pcm->frames, ma_format_f32, QUEUE_CHANNELS, pcm->rate, s->rate);

		if (pcm == NULL)
			return false;
	} else {
		++pcm->refs;
	}

	s->rate = pcm->rate;

	queue_slot* entry = queue_at(s, s->written);
	entry->pcm = pcm;
	entry->buffer = b;
	++b->refs;
	entry->original_frames = original_frames;
	entry->original_start = original_start;
	entry->start = original_frames == 0 ? 0 : (uint32_t)(((uint64_t)original_start * pcm->frames) / original_frames);
	entry->end = end;
	entry->hrtf_eos_frame = 0;
	entry->started = false;
	entry->fetched = 0;
	queue_store(&entry->presented, 0);
	queue_store(&s->published, ++s->written);

	// play can arrive before the first buffer
	if (!s->stopped && !s->initialized) {
		lastResult = queue_start(s);

		if (lastResult != MA_SUCCESS) {
			--s->written;
			queue_store(&s->published, s->written);
			queue_entry_release(entry);

			if (s->written == s->retired)
				s->rate = 0;

			return false;
		}
	}

	return true;
}
DEFINE_PRIM(_BOOL, queue_push, _QUEUE_DRIVER _QUEUE_SOURCE _QUEUE_BUFFER _I32 _BOOL);

HL_PRIM bool HL_NAME(queue_pop)(bael_audio_queue_driver* driver, bael_audio_queue_source* source, bael_audio_queue_buffer* buffer) {
	queue_source* s = valid_source(driver, source);

	if (s == NULL || buffer == NULL || buffer->buffer == NULL || s->retired == s->written || (!s->stopped && s->retired == queue_load(&s->processed))) {
		lastResult = MA_INVALID_OPERATION;

		return false;
	}

	queue_slot* entry = queue_at(s, s->retired);

	if (entry->buffer != buffer->buffer) {
		lastResult = MA_INVALID_ARGS;

		return false;
	}

	if (s->stopped || entry->end)
		s->sample_offset = 0;
	else
		s->sample_offset += entry->original_frames - entry->original_start;
	queue_entry_release(entry);
	++s->retired;

	if (s->stopped && s->retired == s->written)
		s->rate = 0;

	return true;
}
DEFINE_PRIM(_BOOL, queue_pop, _QUEUE_DRIVER _QUEUE_SOURCE _QUEUE_BUFFER);

HL_PRIM int HL_NAME(queue_processed)(bael_audio_queue_driver* driver, bael_audio_queue_source* source) {
	queue_source* s = valid_source(driver, source);

	if (s == NULL || !s->initialized)
		return 0;

	return (int)(queue_load(&s->processed) - s->retired);
}
DEFINE_PRIM(_I32, queue_processed, _QUEUE_DRIVER _QUEUE_SOURCE);

HL_PRIM int HL_NAME(queue_played)(bael_audio_queue_driver* driver, bael_audio_queue_source* source) {
	queue_source* s = valid_source(driver, source);

	if (s == NULL || s->stopped)
		return 0;

	uint64_t frames = s->sample_offset;
	uint32_t processed = queue_load(&s->processed);

	for (uint32_t i = s->retired; i != s->written; ++i) {
		queue_slot* entry = queue_at(s, i);
		frames += queue_load(&entry->presented);

		if (i == processed || entry->end)
			break;
	}

	return frames > INT_MAX ? INT_MAX : (int)frames;
}
DEFINE_PRIM(_I32, queue_played, _QUEUE_DRIVER _QUEUE_SOURCE);
