#include "utils.h"

// ─── DEVICE ──────────────────────────────────────

static struct {
	int sampleRate;
	int channels;
	int periodFrames;
	int periodCount;
	int engineSampleRate;
	int engineChannels;
	bool usedDefaults;
	bool isNullBackend;
	const char* backend;
	char name[MA_MAX_DEVICE_NAME_LENGTH + 1];
} playback_info;

void capture_playback_device_info(ma_device* device, bool usedDefaults) {
	ma_backend backend = ma_device_get_context(device)->backend;

	playback_info.sampleRate = (int)device->playback.internalSampleRate;
	playback_info.channels = (int)device->playback.internalChannels;
	playback_info.periodFrames = (int)device->playback.internalPeriodSizeInFrames;
	playback_info.periodCount = (int)device->playback.internalPeriods;
	playback_info.engineSampleRate = (int)device->sampleRate;
	playback_info.engineChannels = (int)device->playback.channels;
	playback_info.usedDefaults = usedDefaults;
	playback_info.isNullBackend = backend == ma_backend_null;
	playback_info.backend = ma_get_backend_name(backend);
	ma_device_get_name(device, ma_device_type_playback, playback_info.name, sizeof(playback_info.name), NULL);
}

HL_PRIM bool HL_NAME(device_get_playback_info)(varray* values, vbyte** backend, vbyte** deviceName) {
	if (!engine_initialized || values == NULL || values->size < 8 || values->at->kind != HI32 || backend == NULL || deviceName == NULL)
		return false;

	int* fields = hl_aptr(values, int);
	fields[0] = playback_info.sampleRate;
	fields[1] = playback_info.channels;
	fields[2] = playback_info.periodFrames;
	fields[3] = playback_info.periodCount;
	fields[4] = playback_info.engineSampleRate;
	fields[5] = playback_info.engineChannels;
	fields[6] = playback_info.usedDefaults;
	fields[7] = playback_info.isNullBackend;

	audio_write_barrier(backend);
	*backend = (vbyte*)playback_info.backend;
	audio_write_barrier(deviceName);
	*deviceName = playback_info.name[0] != '\0' ? (vbyte*)playback_info.name : NULL;
	return true;
}
DEFINE_PRIM(_BOOL, device_get_playback_info, _ARR _REF(_BYTES) _REF(_BYTES));

HL_PRIM double HL_NAME(device_get_playback_latency)() {
	if (!engine_initialized || playback_info.sampleRate <= 0)
		return 0.0;

	return 1000.0 * playback_info.periodFrames / playback_info.sampleRate;
}
DEFINE_PRIM(_F64, device_get_playback_latency, _NO_ARG);
