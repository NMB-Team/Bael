#include "utils.h"

#ifdef HL_MINIAUDIO_BENCHMARK
#include "playback_probe.h"
#endif

// ─── ENGINE ──────────────────────────────────────

static ma_device conservative_device;
// standalone clients and queues share the same device
static bool standalone_owner;
static unsigned queue_leases;

ma_result engine_render_frames(ma_engine* engine, float* output, ma_uint64 frames) {
	ma_uint32 period = ma_node_graph_get_processing_size_in_frames(ma_engine_get_node_graph(engine));
	ma_uint32 channels = ma_engine_get_channels(engine);

	while (frames > 0) {
		ma_uint64 block = period != 0 && frames > period ? period : frames;
		ma_uint64 mixed;

		ma_result result = ma_engine_read_pcm_frames(engine, output, block, &mixed);

		if (result != MA_SUCCESS)
			return result;

		// miniaudio silences unfilled frames without advancing the graph clock
		if (mixed < block)
			ma_engine_set_time_in_pcm_frames(engine, ma_engine_get_time_in_pcm_frames(engine) + (block - mixed));

		output += block * channels;
		frames -= block;
	}

	return MA_SUCCESS;
}

static void engine_data_callback(ma_device* device, void* output, const void* input, ma_uint32 frames) {
	(void)input;
#ifdef HL_MINIAUDIO_BENCHMARK
	double start = benchmark_callback_begin(BENCHMARK_ENGINE);
#endif
	engine_render_frames((ma_engine*)device->pUserData, output, frames);
#ifdef HL_MINIAUDIO_BENCHMARK
	benchmark_callback_end(BENCHMARK_ENGINE, start, frames, device->sampleRate, ma_device_get_context(device)->backend);
#endif
}

static void release_engine(void) {
	bool owns_external_device = ma_engine_get_device(&engine) == &conservative_device;

	ma_engine_uninit(&engine);

	if (owns_external_device)
		ma_device_uninit(&conservative_device);
}

static ma_result init_engine(int sampleRate, int channels, int periodFrames, bool lowLatency, bool usedDefaults) {
	ma_engine_config config = ma_engine_config_init();
	config.sampleRate = (ma_uint32)sampleRate;
	config.channels = (ma_uint32)channels;
	config.periodSizeInFrames = (ma_uint32)periodFrames;
	config.noAutoStart = MA_TRUE;
	config.dataCallback = engine_data_callback;
	configure_playback_clock(&config);

	if (!lowLatency) {
		ma_device_config deviceConfig = ma_device_config_init(ma_device_type_playback);
		deviceConfig.sampleRate = config.sampleRate;
		deviceConfig.playback.channels = config.channels;
		deviceConfig.playback.format = ma_format_f32;
		deviceConfig.periodSizeInFrames = config.periodSizeInFrames;
		deviceConfig.performanceProfile = ma_performance_profile_conservative;
		deviceConfig.dataCallback = engine_data_callback;
		deviceConfig.pUserData = &engine;
		deviceConfig.noPreSilencedOutputBuffer = MA_TRUE;
		deviceConfig.noClip = MA_TRUE;

		ma_result result = ma_device_init(NULL, &deviceConfig, &conservative_device);

		if (result != MA_SUCCESS)
			return result;

		config.pDevice = &conservative_device;
	}

	ma_result result = ma_engine_init(&config, &engine);

	if (result != MA_SUCCESS) {
		if (config.pDevice != NULL)
			ma_device_uninit(config.pDevice);

		return result;
	}

	// capture negotiated settings before a running device can reroute
	capture_playback_device_info(ma_engine_get_device(&engine), usedDefaults);
	result = ma_engine_start(&engine);

	if (result != MA_SUCCESS)
		release_engine();

	return result;
}

static bool ensure_engine(int sampleRate, int channels, int periodFrames, bool lowLatency) {
	if (engine_initialized)
		return true;

	bool requested = sampleRate != 0 || channels != 0 || periodFrames != 0 || !lowLatency;
	bool valid = sampleRate >= 0 && sampleRate <= ma_standard_sample_rate_max && channels >= 0 && channels <= MA_MAX_CHANNELS && periodFrames >= 0 && periodFrames <= ma_standard_sample_rate_max;

	lastResult = valid ? init_engine(sampleRate, channels, periodFrames, lowLatency, false) : MA_INVALID_ARGS;

	if (requested) {
		// an unsupported request can cause miniaudio to select its null backend
		if (lastResult == MA_SUCCESS && ma_device_get_context(ma_engine_get_device(&engine))->backend == ma_backend_null) {
			release_engine();
			lastResult = MA_NO_BACKEND;
		}

		if (lastResult != MA_SUCCESS)
			lastResult = init_engine(0, 0, 0, true, true);
	}

	engine_initialized = lastResult == MA_SUCCESS;

	return engine_initialized;
}
HL_PRIM bool HL_NAME(init_config)(int sampleRate, int channels, int periodFrames, bool lowLatency) {
	if (!ensure_engine(sampleRate, channels, periodFrames, lowLatency))
		return false;

	standalone_owner = true;

	return true;
}
DEFINE_PRIM(_BOOL, init_config, _I32 _I32 _I32 _BOOL);

bool queue_engine_acquire(void) {
	if (!ensure_engine(0, 0, 0, true))
		return false;

	++queue_leases;

	return true;
}

static void release_if_idle(void) {
	if (engine_initialized && !standalone_owner && queue_leases == 0) {
		engine_initialized = false;
		release_all_sounds();
		release_all_groups();
		release_engine();
	}
}

void queue_engine_release(void) {
	if (queue_leases != 0) {
		--queue_leases;
		release_if_idle();
	}
}

HL_PRIM bool HL_NAME(init)() {
	return HL_NAME(init_config)(0, 0, 0, true);
}
DEFINE_PRIM(_BOOL, init, _NO_ARG);

HL_PRIM void HL_NAME(uninit)() {
	if (!engine_initialized)
		return;

	standalone_owner = false;
	release_all_sounds();
	release_all_groups();
	release_if_idle();
}
DEFINE_PRIM(_VOID, uninit, _NO_ARG);

HL_PRIM vbyte* HL_NAME(describe_last_error)() {
	return (vbyte*)ma_result_description(lastResult);
}
DEFINE_PRIM(_BYTES, describe_last_error, _NO_ARG);

HL_PRIM int64 HL_NAME(engine_get_time_frames)(void) {
	return engine_initialized ? (int64)ma_engine_get_time_in_pcm_frames(&engine) : 0;
}
DEFINE_PRIM(_I64, engine_get_time_frames, _NO_ARG);

HL_PRIM int HL_NAME(engine_get_sample_rate)(void) {
	return engine_initialized ? (int)ma_engine_get_sample_rate(&engine) : 0;
}
DEFINE_PRIM(_I32, engine_get_sample_rate, _NO_ARG);

HL_PRIM double HL_NAME(engine_get_time_seconds)(void) {
	int rate = HL_NAME(engine_get_sample_rate)();

	return rate > 0 ? (double)HL_NAME(engine_get_time_frames)() / rate : 0.0;
}
DEFINE_PRIM(_F64, engine_get_time_seconds, _NO_ARG);
