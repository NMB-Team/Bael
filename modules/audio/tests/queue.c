#include "utils.h"
#include <stdio.h>
#include <math.h>

typedef struct bael_audio_queue_driver queue_driver;
typedef struct bael_audio_queue_source queue_source_handle;
typedef struct bael_audio_queue_buffer queue_buffer_handle;

HL_PRIM queue_driver* HL_NAME(queue_create)(void);
HL_PRIM void HL_NAME(queue_dispose)(queue_driver*);
HL_PRIM queue_source_handle* HL_NAME(queue_create_source)(queue_driver*);
HL_PRIM void HL_NAME(queue_destroy_source)(queue_driver*, queue_source_handle*);
HL_PRIM queue_buffer_handle* HL_NAME(queue_create_buffer)(queue_driver*);
HL_PRIM bool HL_NAME(queue_destroy_buffer)(queue_driver*, queue_buffer_handle*);
HL_PRIM bool HL_NAME(queue_set_buffer)(queue_driver*, queue_buffer_handle*, vbyte*, int, int, int, int, int);
HL_PRIM bool HL_NAME(queue_push)(queue_driver*, queue_source_handle*, queue_buffer_handle*, int, bool);
HL_PRIM bool HL_NAME(queue_pop)(queue_driver*, queue_source_handle*, queue_buffer_handle*);
HL_PRIM bool HL_NAME(queue_play_source)(queue_driver*, queue_source_handle*);
HL_PRIM void HL_NAME(queue_stop_source)(queue_driver*, queue_source_handle*);
HL_PRIM int HL_NAME(queue_processed)(queue_driver*, queue_source_handle*);
HL_PRIM int HL_NAME(queue_played)(queue_driver*, queue_source_handle*);
HL_PRIM bool HL_NAME(queue_set_pitch)(queue_driver*, queue_source_handle*, double);
HL_PRIM void HL_NAME(queue_set_lowpass)(queue_driver*, queue_source_handle*, bool, double);
HL_PRIM bool HL_NAME(queue_set_delay)(queue_driver*, queue_source_handle*, bool, double, double, double);

#define CHECK(expr)                                                                                                     \
	do {                                                                                                                \
		if (!(expr)) {                                                                                                  \
			fprintf(stderr, "Queue check failed at %d: %s (%s)\n", __LINE__, #expr, ma_result_description(lastResult)); \
			return 1;                                                                                                   \
		}                                                                                                               \
	} while (0)

static bool compare_stereo(const float* pcm, const float* expected, unsigned frames) {
	for (unsigned i = 0; i < frames * 2; ++i) {
		if (fabsf(pcm[i] - expected[i]) > 1e-5f) {
			fprintf(stderr, "sample %u: expected %.6f got %.6f\n", i, expected[i], pcm[i]);

			return false;
		}
	}

	return true;
}

static bool upload_rate(queue_driver* d, queue_buffer_handle* b, float* samples, int frames, int rate) {
	int bytes = frames * 2 * (int)sizeof(float);

	return HL_NAME(queue_set_buffer)(d, b, (vbyte*)samples, bytes, bytes, 2, 2, rate);
}

static bool upload(queue_driver* d, queue_buffer_handle* b, float* samples, int frames) {
	return upload_rate(d, b, samples, frames, 48000);
}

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
	queue_buffer_handle* a = HL_NAME(queue_create_buffer)(d);
	queue_buffer_handle* b = HL_NAME(queue_create_buffer)(d);
	CHECK(d != NULL && s != NULL && a != NULL && b != NULL);
	hl_add_root(&d);
	hl_add_root(&s);
	hl_add_root(&a);
	hl_add_root(&b);

	float one[17 * 2], two[11 * 2], three[16 * 2];
	float rendered[64 * 2], expect[64 * 2];

	for (unsigned i = 0; i < 17 * 2; ++i)
		one[i] = 0.1f + i / 512.0f;

	for (unsigned i = 0; i < 11 * 2; ++i)
		two[i] = -0.1f - i / 512.0f;

	for (unsigned i = 0; i < 16 * 2; ++i)
		three[i] = 0.3f + i / 512.0f;

	CHECK(upload(d, a, one, 17) && upload(d, b, two, 11));
	CHECK(HL_NAME(queue_push)(d, s, a, 3, false));
	CHECK(HL_NAME(queue_push)(d, s, b, 0, true));

	// queued buffers stay immutable until retired
	CHECK(!upload(d, a, three, 16));
	CHECK(!HL_NAME(queue_destroy_buffer)(d, a));
	hl_gc_major();
	CHECK(HL_NAME(queue_play_source)(d, s));

	// allow one frame of resampler latency even at normal speed
	memset(expect, 0, sizeof(expect));
	memcpy(expect + 2, one + 3 * 2, 14 * 2 * sizeof(float));
	memcpy(expect + 15 * 2, two, 11 * 2 * sizeof(float));
	CHECK(engine_render_frames(&engine, rendered, 16) == MA_SUCCESS);
	CHECK(compare_stereo(rendered, expect, 16));
	CHECK(HL_NAME(queue_processed)(d, s) == 1);
	CHECK(HL_NAME(queue_played)(d, s) == 15);
	CHECK(!HL_NAME(queue_pop)(d, s, b)); // only the oldest buffer can be popped
	CHECK(HL_NAME(queue_pop)(d, s, a));
	CHECK(HL_NAME(queue_played)(d, s) == 15);
	CHECK(upload(d, a, three, 16));
	CHECK(engine_render_frames(&engine, rendered + 16 * 2, 16) == MA_SUCCESS);
	CHECK(compare_stereo(rendered, expect, 32));
	CHECK(HL_NAME(queue_processed)(d, s) == 1);
	CHECK(HL_NAME(queue_played)(d, s) == 25);
	CHECK(HL_NAME(queue_pop)(d, s, b)); // the offset resets at EOS
	CHECK(HL_NAME(queue_played)(d, s) == 0);

	// the resampler holds the last sample until the next block
	CHECK(HL_NAME(queue_push)(d, s, a, 0, false));
	CHECK(engine_render_frames(&engine, rendered, 16) == MA_SUCCESS);
	memset(expect, 0, sizeof(expect));
	memcpy(expect + 2, three, sizeof(three));
	CHECK(compare_stereo(rendered, expect, 16));
	CHECK(HL_NAME(queue_processed)(d, s) == 0);
	CHECK(HL_NAME(queue_played)(d, s) == 15);
	CHECK(!HL_NAME(queue_pop)(d, s, a));
	CHECK(engine_render_frames(&engine, rendered + 16 * 2, 16) == MA_SUCCESS);
	CHECK(compare_stereo(rendered, expect, 32));
	CHECK(HL_NAME(queue_processed)(d, s) == 1);
	CHECK(HL_NAME(queue_pop)(d, s, a));
	CHECK(HL_NAME(queue_played)(d, s) == 16);
	CHECK(engine_render_frames(&engine, rendered, 16) == MA_SUCCESS);
	memset(expect, 0, sizeof(expect));
	CHECK(compare_stereo(rendered, expect, 16));
	CHECK(HL_NAME(queue_played)(d, s) == 16);

	// stop with partial read-ahead, then seek/reuse
	CHECK(HL_NAME(queue_push)(d, s, a, 0, false));
	CHECK(engine_render_frames(&engine, rendered, 16) == MA_SUCCESS);
	CHECK(HL_NAME(queue_played)(d, s) == 31);
	HL_NAME(queue_stop_source)(d, s);
	CHECK(HL_NAME(queue_played)(d, s) == 0);
	CHECK(HL_NAME(queue_pop)(d, s, a));
	CHECK(HL_NAME(queue_push)(d, s, b, 2, true));
	CHECK(HL_NAME(queue_play_source)(d, s));
	CHECK(engine_render_frames(&engine, rendered, 16) == MA_SUCCESS);
	memset(expect, 0, sizeof(expect));
	memcpy(expect + 2, two + 2 * 2, 9 * 2 * sizeof(float));
	CHECK(compare_stereo(rendered, expect, 16));
	CHECK(HL_NAME(queue_processed)(d, s) == 1);
	CHECK(HL_NAME(queue_pop)(d, s, b));
	HL_NAME(queue_stop_source)(d, s);

	// same-rate chunks cross the FIFO storage boundary repeatedly
	for (int i = 0; i < 150; ++i) {
		CHECK(HL_NAME(queue_push)(d, s, a, 0, true));
		CHECK(HL_NAME(queue_play_source)(d, s));
		CHECK(engine_render_frames(&engine, rendered, 32) == MA_SUCCESS);
		memset(expect, 0, sizeof(expect));
		memcpy(expect + 2, three, sizeof(three));
		CHECK(compare_stereo(rendered, expect, 32));
		CHECK(HL_NAME(queue_processed)(d, s) == 1);
		CHECK(HL_NAME(queue_pop)(d, s, a));
	}

	HL_NAME(queue_stop_source)(d, s);

	// chunk boundaries must preserve resampler phase and the final sample
	float pcm441[513 * 2], single[640 * 2], split[640 * 2];

	for (unsigned i = 0; i < 513; ++i) {
		pcm441[i * 2] = .25f * sinf(i * .037f);
		pcm441[i * 2 + 1] = .25f * cosf(i * .023f);
	}

	CHECK(upload_rate(d, a, pcm441, 513, 44100));
	CHECK(HL_NAME(queue_push)(d, s, a, 0, true));
	CHECK(HL_NAME(queue_play_source)(d, s));
	CHECK(engine_render_frames(&engine, single, 640) == MA_SUCCESS);
	CHECK(HL_NAME(queue_processed)(d, s) == 1);
	CHECK(HL_NAME(queue_played)(d, s) == 513);
	CHECK(HL_NAME(queue_pop)(d, s, a));
	HL_NAME(queue_stop_source)(d, s);
	CHECK(upload_rate(d, a, pcm441, 127, 44100));
	CHECK(upload_rate(d, b, pcm441 + 127 * 2, 386, 44100));
	CHECK(HL_NAME(queue_push)(d, s, a, 0, false));
	CHECK(HL_NAME(queue_push)(d, s, b, 0, true));
	CHECK(HL_NAME(queue_play_source)(d, s));
	CHECK(engine_render_frames(&engine, split, 640) == MA_SUCCESS);
	CHECK(compare_stereo(split, single, 640));
	CHECK(HL_NAME(queue_processed)(d, s) == 2);
	CHECK(HL_NAME(queue_played)(d, s) == 513);
	CHECK(HL_NAME(queue_pop)(d, s, a));
	CHECK(HL_NAME(queue_pop)(d, s, b));
	HL_NAME(queue_stop_source)(d, s);

	// check that the lowpass attenuates high frequencies
	HL_NAME(queue_set_lowpass)(d, s, true, 0.0);

	for (unsigned i = 0; i < 16; ++i) {
		three[i * 2] = three[i * 2 + 1] = (i & 1) ? -0.5f : 0.5f;
	}

	CHECK(upload(d, a, three, 16));
	CHECK(HL_NAME(queue_push)(d, s, a, 0, true));
	CHECK(HL_NAME(queue_play_source)(d, s));
	CHECK(engine_render_frames(&engine, rendered, 32) == MA_SUCCESS);

	for (unsigned i = 0; i < 64; ++i)
		CHECK(fabsf(rendered[i]) < 0.01f);
	CHECK(HL_NAME(queue_processed)(d, s) == 1);
	CHECK(HL_NAME(queue_pop)(d, s, a));

	HL_NAME(queue_stop_source)(d, s);
	CHECK(HL_NAME(queue_push)(d, s, a, 0, true));
	CHECK(HL_NAME(queue_play_source)(d, s));

	// the processed count tracks PCM even while feedback rings out
	HL_NAME(queue_stop_source)(d, s);
	CHECK(HL_NAME(queue_pop)(d, s, a));
	HL_NAME(queue_set_lowpass)(d, s, false, 1.);
	CHECK(HL_NAME(queue_set_delay)(d, s, true, .01, .5, 1.));
	float impulse[16 * 2] = { 0 };
	impulse[0] = .5f;
	CHECK(upload(d, a, impulse, 16));
	CHECK(HL_NAME(queue_push)(d, s, a, 0, true));
	CHECK(HL_NAME(queue_play_source)(d, s));
	float tail[1008 * 2];
	CHECK(engine_render_frames(&engine, tail, 32) == MA_SUCCESS);
	CHECK(HL_NAME(queue_processed)(d, s) == 1);
	CHECK(HL_NAME(queue_played)(d, s) == 16);
	CHECK(HL_NAME(queue_pop)(d, s, a));
	CHECK(engine_render_frames(&engine, tail + 64, 976) == MA_SUCCESS);

	for (unsigned i = 0; i < 1008; ++i) {
		float expected = i == 481 ? .5f : i == 961 ? .25f : 0.f;
		CHECK(fabsf(tail[i * 2] - expected) < 1e-5f);
		CHECK(tail[i * 2 + 1] == 0.f);
	}

	HL_NAME(queue_stop_source)(d, s);
	memset(impulse, 0, sizeof(impulse));
	CHECK(upload(d, a, impulse, 16));
	CHECK(HL_NAME(queue_push)(d, s, a, 0, true));
	CHECK(HL_NAME(queue_play_source)(d, s));
	CHECK(engine_render_frames(&engine, tail, 1008) == MA_SUCCESS);

	for (unsigned i = 0; i < 1008 * 2; ++i)
		CHECK(tail[i] == 0.f);

	// dispose driver while handles remain alive
	HL_NAME(queue_dispose)(d);
	CHECK(!HL_NAME(queue_play_source)(d, s));
	hl_remove_root(&b);
	hl_remove_root(&a);
	hl_remove_root(&s);
	hl_remove_root(&d);
	hl_global_free();
	puts("Literal queued PCM, seek, processed offset, underrun, FIFO wrap, 44.1 to 48 kHz seam, lowpass, DSP tail and disposal checks passed.");

	return 0;
}
