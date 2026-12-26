#include "dsp.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define RATE 48000u
#define PI 3.14159265358979323846
#define CHECK(condition)                                                           \
	do {                                                                           \
		if (!(condition)) {                                                        \
			fprintf(stderr, "DSP check failed at %d: %s\n", __LINE__, #condition); \
			return 1;                                                              \
		}                                                                          \
	} while (0)

static void mix(bael_audio_dsp* dsp, float* pcm, uint32_t frames) {
	// vary block sizes to exercise delay wraps and parameter snapshots
	uint32_t pos = 0;

	while (pos < frames) {
		uint32_t block = 1 + (pos % 257);

		if (block > frames - pos)
			block = frames - pos;

		bael_dsp_process(dsp, pcm + pos * 2, block);
		pos += block;
	}
}

static double tone_rms(bael_audio_dsp* dsp, float* pcm, double hz) {
	bael_dsp_reset(dsp);

	for (uint32_t i = 0; i < RATE; ++i)
		pcm[i * 2] = pcm[i * 2 + 1] = (float)(.1 * sin(2 * PI * hz * i / RATE));
	mix(dsp, pcm, RATE);

	double sum = 0;

	for (uint32_t i = RATE / 4; i < RATE; ++i)
		sum += pcm[i * 2] * pcm[i * 2];

	return sqrt(sum / (RATE * .75));
}

static double tail_energy(bael_audio_dsp* dsp, float* pcm, double decay) {
	bael_dsp_reset(dsp);

	if (bael_dsp_set_reverb(dsp, true, 1., decay, 0., .05, .4) != BAEL_DSP_SUCCESS)
		return -1;

	memset(pcm, 0, RATE * 4 * sizeof(float));
	pcm[0] = pcm[1] = 1;
	mix(dsp, pcm, RATE * 2);

	double sum = 0;

	for (uint32_t i = RATE / 2; i < RATE * 2; ++i)
		sum += pcm[i * 2] * pcm[i * 2];

	return sum;
}

#ifdef __MINGW32__
int wmain(void)
#else
int main(void)
#endif
{
	bael_audio_dsp* dsp = bael_dsp_create(RATE, 2);
	CHECK(dsp != NULL);

	float* pcm = (float*)calloc(RATE * 4, sizeof(float));
	CHECK(pcm != NULL);
	float bypass[64], ref[64];

	for (unsigned i = 0; i < 64; ++i)
		ref[i] = (float)(sin(i * .123) * .5);
	memcpy(bypass, ref, sizeof(ref));
	mix(dsp, bypass, 32);
	CHECK(memcmp(bypass, ref, sizeof(ref)) == 0);

	// 10 ms feedback delay: literal impulse echoes, independent channels
	CHECK(bael_dsp_set_delay(dsp, true, .01, .5, 1.) == BAEL_DSP_SUCCESS);
	pcm[0] = 1;
	mix(dsp, pcm, 2000);

	for (unsigned i = 0; i < 2000; ++i) {
		float expected = i == 480 ? 1.f : i == 960 ? .5f : i == 1440 ? .25f : i == 1920 ? .125f : 0.f;
		CHECK(fabsf(pcm[i * 2] - expected) < 1e-6f);
		CHECK(pcm[i * 2 + 1] == 0);
	}

	// even a disable/re-enable between blocks invalidates feedback history
	CHECK(bael_dsp_set_delay(dsp, false, 0., 0., 0.) == BAEL_DSP_SUCCESS);
	CHECK(bael_dsp_set_delay(dsp, true, .01, .5, 1.) == BAEL_DSP_SUCCESS);
	memset(pcm, 0, 4000 * sizeof(float));
	mix(dsp, pcm, 2000);

	for (unsigned i = 0; i < 4000; ++i)
		CHECK(pcm[i] == 0);
	pcm[0] = 1;
	mix(dsp, pcm, 200);
	bael_dsp_reset(dsp); // explicit source stop
	memset(pcm, 0, 4000 * sizeof(float));
	mix(dsp, pcm, 2000);

	for (unsigned i = 0; i < 4000; ++i)
		CHECK(pcm[i] == 0);
	CHECK(bael_dsp_set_delay(dsp, false, 0., 0., 0.) == BAEL_DSP_SUCCESS);

	// check both sides of the high-pass cutoff
	CHECK(bael_dsp_set_highpass(dsp, true, 1000., .70710678) == BAEL_DSP_SUCCESS);

	double low = tone_rms(dsp, pcm, 100.);
	double high = tone_rms(dsp, pcm, 6000.);
	CHECK(high > .069 && high < .072);
	CHECK(low / high < .012);
	CHECK(bael_dsp_set_highpass(dsp, false, 0., 0.) == BAEL_DSP_SUCCESS);

	// check center gain, shelves and flat bypass
	CHECK(bael_dsp_set_equalizer(dsp, true, 0., 12., 0., 100., 1000., 8000., 2.) == BAEL_DSP_SUCCESS);

	double center = tone_rms(dsp, pcm, 1000.);
	double outside = tone_rms(dsp, pcm, 80.);
	CHECK(center / .070710678 > 3.94 && center / .070710678 < 4.03);
	CHECK(outside / .070710678 < 1.02);
	CHECK(bael_dsp_set_equalizer(dsp, true, 6., 0., -6., 200., 1000., 6000., 1.) == BAEL_DSP_SUCCESS);

	double bass = tone_rms(dsp, pcm, 40.);
	double treble = tone_rms(dsp, pcm, 18000.);
	CHECK(bass / .070710678 > 1.95 && bass / .070710678 < 2.02);
	CHECK(treble / .070710678 > .49 && treble / .070710678 < .51);
	CHECK(bael_dsp_set_equalizer(dsp, true, 0., 0., 0., 200., 1000., 6000., 1.) == BAEL_DSP_SUCCESS);
	memcpy(bypass, ref, sizeof(ref));
	mix(dsp, bypass, 32);
	CHECK(memcmp(bypass, ref, sizeof(ref)) == 0);

	// check reverb timing, stereo spread and wet/dry mix
	double short_tail = tail_energy(dsp, pcm, .25);
	double long_tail = tail_energy(dsp, pcm, 1.5);
	CHECK(short_tail > 0 && long_tail > short_tail * 100.);

	unsigned first_left = 0, first_right = 0;

	for (unsigned i = 0; i < RATE * 2; ++i) {
		CHECK(isfinite(pcm[i * 2]) && isfinite(pcm[i * 2 + 1]));

		if (first_left == 0 && fabsf(pcm[i * 2]) > 1e-7f)
			first_left = i;

		if (first_right == 0 && fabsf(pcm[i * 2 + 1]) > 1e-7f)
			first_right = i;
	}

	CHECK(first_left == 2400 + 1426); // pre-delay + shortest comb
	CHECK(first_right > first_left);
	CHECK(bael_dsp_set_reverb(dsp, false, 0., 0., 0., 0., 0.) == BAEL_DSP_SUCCESS);
	memset(pcm, 0, RATE * 4 * sizeof(float));
	mix(dsp, pcm, RATE * 2);

	for (unsigned i = 0; i < RATE * 4; ++i)
		CHECK(pcm[i] == 0);

	// invalid parameters must leave the entire configuration intact
	CHECK(bael_dsp_set_highpass(dsp, true, NAN, 1.) == BAEL_DSP_INVALID_ARGUMENT);
	CHECK(bael_dsp_set_equalizer(dsp, true, 0., 0., NAN, 100., 1000., 8000., 1.) == BAEL_DSP_INVALID_ARGUMENT);
	CHECK(bael_dsp_set_delay(dsp, true, 1., NAN, 1.) == BAEL_DSP_INVALID_ARGUMENT);
	CHECK(bael_dsp_set_reverb(dsp, true, 1., NAN, 0., 0., 1.) == BAEL_DSP_INVALID_ARGUMENT);
	memcpy(bypass, ref, sizeof(ref));
	mix(dsp, bypass, 32);
	CHECK(memcmp(bypass, ref, sizeof(ref)) == 0);

	fprintf(stdout, "DSP impulse/filters passed: delay echo frames 480/960/1440/1920; high-pass 100 Hz/6 kHz = %.5f; EQ center gain %.3f; reverb tail energy ratio %.1f.\n", low / high, center / .070710678, long_tail / short_tail);
	bael_dsp_destroy(dsp);
	free(pcm);

	return 0;
}
