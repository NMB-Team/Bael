#include "hrtf.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

#define CHECK(c)                                                            \
	do {                                                                    \
		if (!(c)) {                                                         \
			fprintf(stderr, "HRTF check failed at %d: %s\n", __LINE__, #c); \
			return 1;                                                       \
		}                                                                   \
	} while (0)
#define FRAMES 4096

static void impulse(bael_hrtf_source* s, float x, float y, float z, float* dst) {
	bael_hrtf_set(s, true, x, y, z, 1);
	bael_hrtf_reset(s);
	memset(dst, 0, FRAMES * 2 * sizeof(float));
	dst[0] = dst[1] = .5f;

	// render blocks can differ from the device period
	for (unsigned i = 0; i < FRAMES;) {
		unsigned n = (i % 63) + 17;

		if (n > FRAMES - i)
			n = FRAMES - i;

		bael_hrtf_process(s, dst + i * 2, n);
		i += n;
	}
}

static double energy(const float* pcm, unsigned channel) {
	double sum = 0;

	for (unsigned i = 0; i < FRAMES; i++)
		sum += (double)pcm[2 * i + channel] * pcm[2 * i + channel];

	return sum;
}

static double difference(const float* a, const float* b) {
	double sum = 0;

	for (unsigned i = 0; i < FRAMES * 2; i++) {
		double d = a[i] - b[i];
		sum += d * d;
	}

	return sum;
}
int main(void) {
#ifndef BAEL_HAS_STEAMAUDIO
	CHECK(bael_hrtf_create(48000) == NULL);
	puts("HRTF opt-out fallback is unavailable as expected.");

	return 0;
#else
	bael_hrtf_context* c = bael_hrtf_create(48000);
	CHECK(c != NULL);

	bael_hrtf_source* s = bael_hrtf_source_create(c);
	CHECK(s != NULL);
#ifdef BAEL_HRTF_ALLOC_TEST
	const uint32_t warmed_allocations = bael_hrtf_test_allocations();
#endif
	float right[FRAMES * 2], left[FRAMES * 2], front[FRAMES * 2], back[FRAMES * 2], above[FRAMES * 2];
	impulse(s, 1, 0, 0, right);
	impulse(s, -1, 0, 0, left);
	impulse(s, 0, 0, -1, front);
	impulse(s, 0, 0, 1, back);
	impulse(s, 0, 1, 0, above);

	double right_l = energy(right, 0), right_r = energy(right, 1), left_l = energy(left, 0), left_r = energy(left, 1);
	CHECK(right_r > right_l * 1.5 && left_l > left_r * 1.5);
	CHECK(difference(front, back) > .001 && difference(front, above) > .001);
	CHECK(bael_hrtf_latency(s) >= 128 && bael_hrtf_latency(s) < FRAMES);

	for (unsigned i = 0; i < FRAMES * 2; i++)
		CHECK(isfinite(right[i]) && isfinite(left[i]));

	unsigned last = 0;

	for (unsigned i = 0; i < FRAMES; i++)
		if (fabsf(right[i * 2]) > 1e-6f || fabsf(right[i * 2 + 1]) > 1e-6f)
			last = i;
	CHECK(last < bael_hrtf_latency(s));

	// turning the listener should change the stereo response
	float position[3] = { 1, 0, 0 }, listener[3] = { 0, 0, 0 }, forward[3] = { 0, 0, 1 }, up[3] = { 0, 1, 0 }, dir[3];
	CHECK(fabsf(bael_hrtf_relative(position, listener, forward, up, dir) - 1) < 1e-6f);
	CHECK(dir[0] < -.999f);
	impulse(s, dir[0], dir[1], dir[2], front);
	CHECK(difference(front, left) < 1e-6);

	// bypass keeps the same block latency to avoid a playback discontinuity
	bael_hrtf_set(s, false, 0, 0, -1, 1);
	bael_hrtf_reset(s);
	memset(front, 0, sizeof(front));
	front[0] = .2f;
	front[1] = -.4f;
	bael_hrtf_process(s, front, FRAMES);
	CHECK(fabsf(front[256] - .2f) < 1e-6f && fabsf(front[257] + .4f) < 1e-6f);
	printf("Measured Steam Audio HRTF impulse energy L/R: right %.8f/%.8f; left %.8f/%.8f; output tail %u, latency bound %u frames. Front/back and elevation distinct.\n", right_l, right_r, left_l, left_r, last, bael_hrtf_latency(s));
#ifdef BAEL_HRTF_ALLOC_TEST
	CHECK(bael_hrtf_test_allocations() == warmed_allocations);
	printf("No SDK allocator operations during measured direction changes/render.\n");
#endif
	bael_hrtf_source_destroy(s);
	bael_hrtf_destroy(c);

	return 0;
#endif
}
