#ifdef HL_MINIAUDIO_BENCHMARK
#include "playback_probe.h"
#define MA_MALLOC(bytes) benchmark_malloc(bytes)
#define MA_REALLOC(memory, bytes) benchmark_realloc(memory, bytes)
#endif

#define MINIAUDIO_IMPLEMENTATION
#include "utils.h"

// ─── MAIN ──────────────────────────────────────

ma_engine engine;
HL_THREAD_VAR ma_result lastResult;
bool engine_initialized = false;

void sound_callback_state_set(ma_sound_handle* sound, ma_uint32 state) {
	ma_atomic_exchange_32(&sound->callbackState, state);
}

bool sound_callback_state_change(ma_sound_handle* sound, ma_uint32 expected, ma_uint32 state) {
	return ma_atomic_compare_and_swap_32(&sound->callbackState, expected, state) == expected;
}

bool pcm_sink_atomics_are_lock_free(ma_pcm_sink_handle* sink) {
	return ma_atomic_is_lock_free_32(&sink->paused.value) && ma_atomic_is_lock_free_64(&sink->underrunCount.value) && ma_atomic_is_lock_free_64(&sink->underrunFrames.value);
}

bool pcm_sink_load_flag(const ma_atomic_uint32* flag) {
	return ma_atomic_load_explicit_32(&flag->value, ma_atomic_memory_order_relaxed) != 0;
}

void pcm_sink_store_flag(ma_atomic_uint32* flag, bool value) {
	ma_atomic_store_explicit_32(&flag->value, value, ma_atomic_memory_order_relaxed);
}

void pcm_sink_record_underrun(ma_pcm_sink_handle* sink, ma_uint32 frames) {
	// only the audio callback writes these counters
	ma_uint64 count = ma_atomic_load_explicit_64(&sink->underrunCount.value, ma_atomic_memory_order_relaxed);
	ma_uint64 totalFrames = ma_atomic_load_explicit_64(&sink->underrunFrames.value, ma_atomic_memory_order_relaxed);
	ma_atomic_store_explicit_64(&sink->underrunCount.value, count + 1, ma_atomic_memory_order_relaxed);
	ma_atomic_store_explicit_64(&sink->underrunFrames.value, totalFrames + frames, ma_atomic_memory_order_relaxed);
}

ma_uint64 pcm_sink_read_counter(const ma_atomic_uint64* counter) {
	return ma_atomic_load_explicit_64(&counter->value, ma_atomic_memory_order_relaxed);
}

ma_uint64 sound_source_cursor(const sound_source* source) {
	return ma_atomic_load_explicit_64(&source->cursor, ma_atomic_memory_order_relaxed);
}

void sound_source_set_cursor(sound_source* source, ma_uint64 cursor) {
	ma_atomic_store_explicit_64(&source->cursor, cursor, ma_atomic_memory_order_relaxed);
}

bool seconds_to_frames(double seconds, ma_uint32 rate, ma_uint64* frames) {
	double scaled = seconds * rate;

	if (rate == 0 || !(scaled >= 0 && scaled < 9223372036854775808.0))
		return false;

	*frames = (ma_uint64)scaled;
	return true;
}

static MA_ATOMIC(8, ma_uint64) output_latency_us = ~(ma_uint64)0;
static ma_timer playback_timer;
static MA_ATOMIC(8, ma_uint64) playback_period_end_us;

HL_PRIM bool HL_NAME(engine_set_output_latency_calibration)(double seconds, bool enabled) {
	ma_uint64 microseconds;

	if (!enabled)
		microseconds = ~(ma_uint64)0;
	else if (!seconds_to_frames(seconds, 1000000, &microseconds)) {
		lastResult = MA_INVALID_ARGS;

		return false;
	}

	ma_atomic_store_explicit_64(&output_latency_us, microseconds, ma_atomic_memory_order_relaxed);
	lastResult = MA_SUCCESS;

	return true;
}
DEFINE_PRIM(_BOOL, engine_set_output_latency_calibration, _F64 _BOOL);

static void on_engine_process(void* userData, float* frames, ma_uint64 frameCount) {
	const ma_device* device = ma_engine_get_device((ma_engine*)userData);

	if (device == NULL)
		return;

	ma_uint32 periodFrames = device->playback.internalPeriodSizeInFrames;
	ma_uint32 periodRate = device->playback.internalSampleRate;
	double duration = (double)frameCount / device->sampleRate;

	(void)frames;

	if (periodFrames != 0 && periodRate != 0)
		duration = ma_min(duration, (double)periodFrames / periodRate);

	// the source cursor already includes the block that was just mixed
	ma_atomic_exchange_64(&playback_period_end_us, (ma_uint64)((ma_timer_get_time_in_seconds(&playback_timer) + duration) * 1000000.0));
}

void configure_playback_clock(ma_engine_config* config) {
	ma_timer_init(&playback_timer);
	ma_atomic_exchange_64(&playback_period_end_us, 0);
	config->onProcess = on_engine_process;
	config->pProcessUserData = &engine;
}

double sound_playback_delay(const ma_sound_handle* sound) {
	const ma_sound* rawSound = &sound->sound;
	ma_device* device = ma_engine_get_device(&engine);

	if (device == NULL || !ma_device_is_started(device) || !ma_sound_is_playing(rawSound) || ma_sound_at_end(rawSound) || ma_atomic_load_64(&rawSound->seekTarget) != MA_SEEK_TARGET_NONE)
		return 0;

	ma_uint64 calibration = ma_atomic_load_explicit_64(&output_latency_us, ma_atomic_memory_order_relaxed);
	double remaining;

	if (calibration != ~(ma_uint64)0)
		remaining = (double)calibration / 1000000.0;
	else {
		ma_uint64 end = ma_atomic_load_64(&playback_period_end_us);
		remaining = (double)end / 1000000.0 - ma_timer_get_time_in_seconds(&playback_timer);
	}

	if (remaining <= 0)
		return 0;

	double pitch = ma_sound_get_pitch(rawSound);

	for (const ma_group_handle* group = sound->parent; group != NULL; group = group->parent) {
		if (!ma_sound_group_is_playing(&group->group))
			return 0;

		pitch *= ma_sound_group_get_pitch(&group->group);
	}

	return remaining * pitch;
}

static void buffer_handle_finalize(ma_buffer_handle* handle);

ma_buffer_handle* buffer_handle_alloc(ma_audio_buffer* buffer) {
	ma_buffer_handle* handle;

	if (buffer == NULL)
		return NULL;

	handle = (ma_buffer_handle*)hl_gc_alloc_finalizer(sizeof(ma_buffer_handle));
	memset(handle, 0, sizeof(ma_buffer_handle));
	handle->finalize = buffer_handle_finalize;
	handle->buffer = buffer;

	return handle;
}

static void buffer_handle_finalize(ma_buffer_handle* handle) {
	buffer_handle_release(handle, 0);
}

void buffer_handle_release(ma_buffer_handle* handle, int force) {
	if (handle == NULL || handle->buffer == NULL)
		return;

	if (!force && handle->refCount > 0) {
		handle->disposeRequested = 1;
		return;
	}

	ma_audio_buffer_uninit_and_free(handle->buffer);
	handle->buffer = NULL;
	handle->finalize = NULL;
	handle->disposeRequested = 0;
}

ma_buffer_handle* buffer_from_pcm(const void* data, ma_format format, ma_uint64 frameCount, ma_uint32 channels, ma_uint32 sampleRate) {
	ma_audio_buffer_config config = ma_audio_buffer_config_init(format, channels, frameCount, data, NULL);
	ma_audio_buffer* buffer;

	lastResult = ma_audio_buffer_alloc_and_init(&config, &buffer);

	if (lastResult != MA_SUCCESS)
		return NULL;

	buffer->ref.sampleRate = sampleRate;

	return buffer_handle_alloc(buffer);
}

static int is_ogg_stream(const unsigned char* bytes, size_t size) {
	return size >= 4 && memcmp(bytes, "OggS", 4) == 0;
}

static int read_ogg_packet_signature(const unsigned char* bytes, size_t size, const char* signature, size_t signatureSize) {
	size_t segmentTableSize;
	size_t packetOffset;

	if (!is_ogg_stream(bytes, size) || size < 27)
		return 0;

	segmentTableSize = bytes[26];
	packetOffset = 27 + segmentTableSize;

	if (packetOffset + signatureSize > size)
		return 0;

	return memcmp(bytes + packetOffset, signature, signatureSize) == 0;
}

int is_opus_stream(const unsigned char* bytes, size_t size) {
	return read_ogg_packet_signature(bytes, size, "OpusHead", 8);
}

int is_vorbis_stream(const unsigned char* bytes, size_t size) {
	static const unsigned char signature[] = { 0x01, 'v', 'o', 'r', 'b', 'i', 's' };

	return read_ogg_packet_signature(bytes, size, (const char*)signature, sizeof(signature));
}
