#include "utils.h"

#include <math.h>
#include <stdio.h>

HL_PRIM int64 HL_NAME(engine_get_time_frames)(void);
HL_PRIM double HL_NAME(engine_get_time_seconds)(void);
HL_PRIM int HL_NAME(engine_get_sample_rate)(void);
HL_PRIM bool HL_NAME(sound_schedule_frame)(ma_sound_handle* sound, int64 frame, bool start);
HL_PRIM bool HL_NAME(sound_start)(ma_sound_handle* sound);

#define CHECK(condition)                                                                   \
	do {                                                                                   \
		if (!(condition)) {                                                                \
			fprintf(stderr, "timing check failed at line %d: %s\n", __LINE__, #condition); \
			return 1;                                                                      \
		}                                                                                  \
	} while (0)

int main(void) {
	ma_engine_config config = ma_engine_config_init();
	config.noDevice = MA_TRUE;
	config.channels = 1;
	config.sampleRate = 48000;
	config.periodSizeInFrames = 16;
	CHECK(ma_engine_init(&config, &engine) == MA_SUCCESS);
	engine_initialized = true;

	ma_uint64 origin = ((ma_uint64)1 << 40) + 31;
	CHECK(ma_engine_set_time_in_pcm_frames(&engine, origin) == MA_SUCCESS);
	CHECK(HL_NAME(engine_get_sample_rate)() == 48000);
	CHECK(HL_NAME(engine_get_time_frames)() == (int64)origin);

	float source[128];

	for (size_t i = 0; i < sizeof(source) / sizeof(source[0]); i++)
		source[i] = 0.125f + (float)i / 512.0f;

	ma_sound_handle handle = { 0 };
	CHECK(ma_audio_buffer_ref_init(ma_format_f32, 1, source, sizeof(source) / sizeof(source[0]), &handle.bufferRef) == MA_SUCCESS);
	handle.bufferRef.sampleRate = config.sampleRate;
	handle.source.data = &handle.bufferRef;
	handle.source.owner = &handle.sound;
	handle.source.length = sizeof(source) / sizeof(source[0]);
	CHECK(sound_source_init(&handle.source) == MA_SUCCESS);
	CHECK(ma_sound_init_from_data_source(&engine, &handle.source.base, MA_SOUND_FLAG_NO_SPATIALIZATION | MA_SOUND_FLAG_NO_PITCH, NULL, &handle.sound) == MA_SUCCESS);
	handle.initialized = 1;

	CHECK(HL_NAME(sound_schedule_frame)(&handle, (int64)(origin + 24), true));
	CHECK(HL_NAME(sound_schedule_frame)(&handle, (int64)(origin + 39), false));

	float mixed[64];
	CHECK(engine_render_frames(&engine, mixed, 64) == MA_SUCCESS);

	for (size_t i = 0; i < 64; i++) {
		float expected = i >= 24 && i < 39 ? source[i - 24] : 0.0f;

		if (fabs(mixed[i] - expected) >= 0.00001) {
			fprintf(stderr, "frame %zu: expected %f, got %f\n", i, expected, mixed[i]);

			return 1;
		}
	}

	// the source read-ahead must not leak old PCM after seeking
	CHECK(ma_sound_seek_to_pcm_frame(&handle.sound, 39) == MA_SUCCESS);
	CHECK(HL_NAME(sound_start)(&handle));
	CHECK(engine_render_frames(&engine, mixed, 16) == MA_SUCCESS);

	for (size_t i = 0; i < 16; i++)
		CHECK(fabs(mixed[i] - source[39 + i]) < 0.00001);
	CHECK(ma_sound_stop(&handle.sound) == MA_SUCCESS);

	ma_sound_uninit(&handle.sound);
	ma_data_source_uninit(&handle.source.base);
	ma_audio_buffer_ref_uninit(&handle.bufferRef);

	ma_uint64 expectedClock = origin + 80;

	for (int i = 0; i < 100000; i++) {
		ma_uint64 frames = 1 + i % 64;
		CHECK(engine_render_frames(&engine, mixed, frames) == MA_SUCCESS);
		expectedClock += frames;
		CHECK(HL_NAME(engine_get_time_frames)() == (int64)expectedClock);
	}

	CHECK(fabs(HL_NAME(engine_get_time_seconds)() - ((double)expectedClock / 48000)) < 0.0000001);
	ma_engine_uninit(&engine);
	engine_initialized = false;
	CHECK(HL_NAME(engine_get_time_frames)() == 0);

	puts("Exact start, stop and seek frames, and 64-bit clock drift checks passed.");

	return 0;
}
