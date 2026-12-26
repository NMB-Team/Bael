#include "utils.h"
#include <stdio.h>
#include <math.h>

typedef struct bael_audio_queue_driver queue_driver;
typedef struct bael_audio_queue_source queue_source_handle;
typedef struct bael_audio_queue_buffer queue_buffer_handle;
HL_PRIM queue_driver* HL_NAME(queue_create)(void);
HL_PRIM void HL_NAME(queue_dispose)(queue_driver*);
HL_PRIM queue_source_handle* HL_NAME(queue_create_source)(queue_driver*);
HL_PRIM queue_buffer_handle* HL_NAME(queue_create_buffer)(queue_driver*);
HL_PRIM bool HL_NAME(queue_set_buffer)(queue_driver*, queue_buffer_handle*, vbyte*, int, int, int, int, int);
HL_PRIM bool HL_NAME(queue_push)(queue_driver*, queue_source_handle*, queue_buffer_handle*, int, bool);
HL_PRIM bool HL_NAME(queue_pop)(queue_driver*, queue_source_handle*, queue_buffer_handle*);
HL_PRIM bool HL_NAME(queue_play_source)(queue_driver*, queue_source_handle*);
HL_PRIM void HL_NAME(queue_stop_source)(queue_driver*, queue_source_handle*);
HL_PRIM int HL_NAME(queue_processed)(queue_driver*, queue_source_handle*);
HL_PRIM bool HL_NAME(queue_set_pitch)(queue_driver*, queue_source_handle*, double);
HL_PRIM bool HL_NAME(queue_has_hrtf)(queue_driver*);
HL_PRIM bool HL_NAME(queue_set_hrtf)(queue_driver*, queue_source_handle*, bool);
HL_PRIM void HL_NAME(queue_set_spatial)(queue_driver*, queue_source_handle*, bool, double, double, double, double, double, double, double, double, double, double, double, double);

#define CHECK(expr)                                                                                                           \
	do {                                                                                                                      \
		if (!(expr)) {                                                                                                        \
			fprintf(stderr, "Queued HRTF check failed at %d: %s (%s)\n", __LINE__, #expr, ma_result_description(lastResult)); \
			return 1;                                                                                                         \
		}                                                                                                                     \
	} while (0)
#ifdef __MINGW32__
int wmain(void)
#else
int main(void)
#endif
{
	hl_global_init();

	int stack_top = 0;
	hl_register_thread(&stack_top);

	ma_engine_config config = ma_engine_config_init();
	config.noDevice = MA_TRUE;
	config.channels = 2;
	config.sampleRate = 48000;
	config.periodSizeInFrames = 16;
	CHECK(ma_engine_init(&config, &engine) == MA_SUCCESS);
	engine_initialized = true;

	queue_driver* d = HL_NAME(queue_create)();
	queue_source_handle* s = HL_NAME(queue_create_source)(d);
	queue_buffer_handle* b = HL_NAME(queue_create_buffer)(d);
	CHECK(d && s && b);
	hl_add_root(&d);
	hl_add_root(&s);
	hl_add_root(&b);
#ifndef BAEL_HAS_STEAMAUDIO
	CHECK(!HL_NAME(queue_has_hrtf)(d));
	CHECK(!HL_NAME(queue_set_hrtf)(d, s, true));
#else
	CHECK(HL_NAME(queue_has_hrtf)(d));
	CHECK(HL_NAME(queue_set_hrtf)(d, s, true));
	HL_NAME(queue_set_spatial)(d, s, true, 1, 0, 0, 0, 0, -1, 0, 1, 100, 0, 0, 0);

	for (unsigned test = 0; test < 4; test++) {
		const double pitches[4] = { 1., .75, 1.25, 1. };
		CHECK(HL_NAME(queue_set_pitch)(d, s, pitches[test]));
		float pcm[31 * 2] = { 0 };
		pcm[60] = pcm[61] = .5f; // impulse at final PCM frame, never early-retire it
		CHECK(HL_NAME(queue_set_buffer)(d, b, (vbyte*)pcm, sizeof(pcm), sizeof(pcm), 2, 2, test == 0 ? 48000 : 44100));
		CHECK(HL_NAME(queue_push)(d, s, b, 0, true));
		CHECK(HL_NAME(queue_play_source)(d, s));
		CHECK(HL_NAME(queue_set_hrtf)(d, s, true));   // same live setting is idempotent
		CHECK(!HL_NAME(queue_set_hrtf)(d, s, false)); // topology change waits until stopped
		unsigned retired = 0, last_nonzero = 0;
		double l = 0, r = 0, tail_after_retired = 0;

		for (unsigned n = 0; n < 2048; n += 16) {
			if (test == 3 && n == 128)
				CHECK(HL_NAME(queue_set_pitch)(d, s, .2));

			float out[32];
			CHECK(engine_render_frames(&engine, out, 16) == MA_SUCCESS);

			for (unsigned i = 0; i < 16; i++) {
				l += (double)out[i * 2] * out[i * 2];
				r += (double)out[i * 2 + 1] * out[i * 2 + 1];

				if (fabsf(out[i * 2]) > 1e-6f || fabsf(out[i * 2 + 1]) > 1e-6f)
					last_nonzero = n + i;

				if (retired)
					tail_after_retired += (double)out[i * 2] * out[i * 2] + (double)out[i * 2 + 1] * out[i * 2 + 1];
			}

			if (!retired && HL_NAME(queue_processed)(d, s) == 1)
				retired = n + 16;
		}

		CHECK(retired && last_nonzero > 128 && last_nonzero < retired);
		CHECK(r > l * 1.5 && tail_after_retired < 1e-10);
		printf("Queue HRTF EOS: pitch %.2f last significant frame %u, retired at %u, residual power %.12g\n", pitches[test], last_nonzero, retired, tail_after_retired);
		CHECK(HL_NAME(queue_pop)(d, s, b));
		HL_NAME(queue_stop_source)(d, s);
	}

	CHECK(HL_NAME(queue_set_hrtf)(d, s, false));
#endif
	HL_NAME(queue_dispose)(d);
	hl_remove_root(&b);
	hl_remove_root(&s);
	hl_remove_root(&d);
	hl_global_free();
	puts("Queued HRTF capability/lifetime and tail completion checks passed.");

	return 0;
}
