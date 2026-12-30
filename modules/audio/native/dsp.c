#include "allocator.h"
#include "dsp.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <stddef.h>

#define DSP_PI 3.14159265358979323846
#define DSP_MAX_CHANNELS 254u
#define DSP_MAIL_WORDS 17u
#define DSP_MAX_EFFECT_BYTES (64u * 1024u * 1024u)
#define DSP_COMBS 4u
#define DSP_ALLPASSES 2u

// the mixer keeps the previous settings if the sequence changes mid-read
#ifdef _MSC_VER
#include <windows.h>
typedef volatile LONG dsp_atomic;
static uint32_t atomic_load(dsp_atomic* value) {
	return (uint32_t)InterlockedCompareExchange(value, 0, 0);
}

static void atomic_store(dsp_atomic* value, uint32_t word) {
	InterlockedExchange(value, (LONG)word);
}
#else
typedef uint32_t dsp_atomic;
static uint32_t atomic_load(dsp_atomic* value) {
	return __atomic_load_n(value, __ATOMIC_SEQ_CST);
}

static void atomic_store(dsp_atomic* value, uint32_t word) {
	__atomic_store_n(value, word, __ATOMIC_SEQ_CST);
}
#endif

typedef struct dsp_mailbox {
	dsp_atomic sequence;
	dsp_atomic words[DSP_MAIL_WORDS];
	uint32_t posted[DSP_MAIL_WORDS]; // control thread only
	uint32_t generation;             // control thread only
	uint32_t seen;                   // mixer only
} dsp_mailbox;

typedef struct dsp_command {
	bool valid, enabled;
	double values[7];
} dsp_command;

typedef struct dsp_biquad {
	float coeff[5]; // b0 b1 b2 a1 a2, normalized a0 = 1
	float z1[DSP_MAX_CHANNELS], z2[DSP_MAX_CHANNELS];
} dsp_biquad;

typedef struct dsp_ring {
	float* samples;      // allocated once by control thread
	uint32_t capacity;   // frames
	uint32_t pos, valid; // mixer only
} dsp_ring;

typedef struct dsp_delay {
	dsp_ring line;
	bool enabled;
	uint32_t reset;
	uint32_t frames;
	float feedback, wet;
} dsp_delay;

typedef struct dsp_reverb {
	dsp_ring pre;
	dsp_ring comb[DSP_COMBS];
	dsp_ring allpass[DSP_ALLPASSES];
	uint32_t comb_tap[DSP_COMBS], allpass_tap[DSP_ALLPASSES], pre_tap;
	float feedback[DSP_COMBS];
	float damp_state[DSP_COMBS][DSP_MAX_CHANNELS];
	uint32_t decorrelation;
	bool enabled;
	uint32_t reset;
	float wet, damping;
} dsp_reverb;

struct bael_audio_dsp {
	uint32_t rate, channels;
	dsp_mailbox highpass_mail, eq_mail, delay_mail, reverb_mail;
	dsp_command highpass_command, eq_command, delay_command, reverb_command;
	dsp_biquad highpass, eq[3];
	uint32_t hp_enabled, hp_reset, eq_mask, eq_reset;
	dsp_delay delay;
	dsp_reverb reverb;
};

static const double comb_seconds[DSP_COMBS] = { .0297, .0371, .0411, .0437 };
static const double allpass_seconds[DSP_ALLPASSES] = { .005, .0017 };

static double clamp(double value, double minimum, double maximum) {
	return value < minimum ? minimum : value > maximum ? maximum : value;
}

static uint32_t float_word(float f) {
	uint32_t word;
	memcpy(&word, &f, sizeof(word));

	return word;
}

static float word_float(uint32_t word) {
	float f;
	memcpy(&f, &word, sizeof(f));

	return f;
}

// word 1 tracks resets so a quick toggle between blocks clears old echoes
static void mailbox_post(dsp_mailbox* mail, uint32_t* words, uint32_t count) {
	words[1] = mail->posted[1] + (mail->posted[0] != 0 && words[0] == 0 ? 1u : 0u);

	if (memcmp(mail->posted, words, count * sizeof(*words)) == 0)
		return;

	uint32_t generation = mail->generation;
	atomic_store(&mail->sequence, generation + 1);

	for (uint32_t i = 0; i < count; ++i)
		atomic_store(&mail->words[i], words[i]);
	atomic_store(&mail->sequence, generation + 2);

	mail->generation = generation + 2;
	memcpy(mail->posted, words, count * sizeof(*words));
}

static bool mailbox_read(dsp_mailbox* mail, uint32_t* words, uint32_t count) {
	uint32_t sequence = atomic_load(&mail->sequence);

	if ((sequence & 1) != 0 || sequence == mail->seen)
		return false;

	for (uint32_t i = 0; i < count; ++i)
		words[i] = atomic_load(&mail->words[i]);

	if (sequence != atomic_load(&mail->sequence))
		return false;

	mail->seen = sequence;

	return true;
}

// skip coefficient updates when Nipa resends the same settings
static bool unchanged(dsp_command* command, bool enabled, const double* values, size_t count) {
	return command->valid && command->enabled == enabled && (!enabled || memcmp(command->values, values, count * sizeof(*values)) == 0);
}

static void remember(dsp_command* command, bool enabled, const double* values, size_t count) {
	command->valid = true;
	command->enabled = enabled;

	if (enabled)
		memcpy(command->values, values, count * sizeof(*values));
}

static void touch_pages(void* memory, size_t bytes) {
	// touch delay pages here to keep page faults off the mixer thread
	volatile unsigned char* p = (volatile unsigned char*)memory;

	for (size_t i = 0; i < bytes; i += 4096)
		p[i] = 0;

	if (bytes != 0)
		p[bytes - 1] = 0;
}

static float state_sample(float value) {
	// flush denormals and invalid filter state while keeping bypass bit-exact
	if (!isfinite(value) || fabsf(value) < 1e-20f)
		return 0.f;

	return value;
}

static void biquad_reset(dsp_biquad* filter, uint32_t channels) {
	memset(filter->z1, 0, channels * sizeof(float));
	memset(filter->z2, 0, channels * sizeof(float));
}

static void biquad_coeff(dsp_biquad* filter, const uint32_t* words) {
	for (unsigned i = 0; i < 5; ++i)
		filter->coeff[i] = word_float(words[i]);
}

static void biquad_process(dsp_biquad* filter, float* pcm, uint32_t frames, uint32_t channels) {
	const float b0 = filter->coeff[0], b1 = filter->coeff[1], b2 = filter->coeff[2];
	const float a1 = filter->coeff[3], a2 = filter->coeff[4];

	// each channel keeps its own filter history
	for (uint32_t f = 0; f < frames; ++f) {
		for (uint32_t c = 0; c < channels; ++c) {
			float x = pcm[(size_t)f * channels + c];

			if (!isfinite(x))
				x = 0;

			float y = b0 * x + filter->z1[c];
			filter->z1[c] = b1 * x - a1 * y + filter->z2[c];
			filter->z2[c] = b2 * x - a2 * y;
			pcm[(size_t)f * channels + c] = y;
		}
	}

	for (uint32_t c = 0; c < channels; ++c) {
		filter->z1[c] = state_sample(filter->z1[c]);
		filter->z2[c] = state_sample(filter->z2[c]);
	}
}

static void coeff_words(uint32_t* words, double b0, double b1, double b2, double a0, double a1, double a2) {
	words[0] = float_word((float)(b0 / a0));
	words[1] = float_word((float)(b1 / a0));
	words[2] = float_word((float)(b2 / a0));
	words[3] = float_word((float)(a1 / a0));
	words[4] = float_word((float)(a2 / a0));
}

static double frequency(bael_audio_dsp* dsp, double hz) {
	double hi = .499 * dsp->rate;

	return clamp(hz, hi < 20. ? hi : 20., hi);
}

static void highpass_coeff(bael_audio_dsp* dsp, uint32_t* words, double hz, double q) {
	double w = 2 * DSP_PI * frequency(dsp, hz) / dsp->rate;
	double c = cos(w), a = sin(w) / (2 * clamp(q, .1, 18.));
	coeff_words(words, (1 + c) * .5, -(1 + c), (1 + c) * .5, 1 + a, -2 * c, 1 - a);
}

static void peak_coeff(bael_audio_dsp* dsp, uint32_t* words, double hz, double q, double gain) {
	double w = 2 * DSP_PI * frequency(dsp, hz) / dsp->rate;
	double c = cos(w), a = sin(w) / (2 * clamp(q, .1, 18.));
	double amp = pow(10., clamp(gain, -24., 24.) / 40.);
	coeff_words(words, 1 + a * amp, -2 * c, 1 - a * amp, 1 + a / amp, -2 * c, 1 - a / amp);
}

static void shelf_coeff(bael_audio_dsp* dsp, uint32_t* words, bool high, double hz, double gain) {
	double w = 2 * DSP_PI * frequency(dsp, hz) / dsp->rate;
	double c = cos(w), amp = pow(10., clamp(gain, -24., 24.) / 40.);

	// use the RBJ shelf with unit slope
	double beta = sqrt(2 * amp) * sin(w);
	double p = amp + 1, m = amp - 1;

	if (high)
		coeff_words(words, amp * (p + m * c + beta), -2 * amp * (m + p * c), amp * (p + m * c - beta), p - m * c + beta, 2 * (m - p * c), p - m * c - beta);
	else
		coeff_words(words, amp * (p - m * c + beta), 2 * amp * (m - p * c), amp * (p - m * c - beta), p + m * c + beta, -2 * (m + p * c), p + m * c - beta);
}

// invalidate history on reset to avoid clearing delay buffers in the callback
static bool ring_allocate(dsp_ring* ring, uint32_t frames, uint32_t channels, size_t* budget) {
	if (ring->samples != NULL)
		return true;

	if (frames == 0 || channels == 0 || frames > SIZE_MAX / sizeof(float) / channels)
		return false;

	size_t bytes = (size_t)frames * channels * sizeof(float);

	if (bytes > *budget)
		return false;

	float* samples = (float*)bael_calloc((size_t)frames * channels, sizeof(float));

	if (samples == NULL)
		return false;

	touch_pages(samples, bytes);
	ring->samples = samples;
	ring->capacity = frames;
	*budget -= bytes;
	return true;
}

static void ring_free(dsp_ring* ring) {
	bael_free(ring->samples);
	memset(ring, 0, sizeof(*ring));
}

static void ring_reset(dsp_ring* ring) {
	ring->pos = 0;
	ring->valid = 0;
}

static float ring_read(const dsp_ring* ring, uint32_t tap, uint32_t channel, uint32_t channels) {
	if (tap == 0 || tap > ring->valid)
		return 0.f;

	uint32_t offset = ring->pos >= tap ? ring->pos - tap : ring->pos + ring->capacity - tap;

	return ring->samples[(size_t)offset * channels + channel];
}

static void ring_write(dsp_ring* ring, uint32_t channel, uint32_t channels, float sample) {
	ring->samples[(size_t)ring->pos * channels + channel] = state_sample(sample);
}

static void ring_advance(dsp_ring* ring) {
	if (++ring->pos == ring->capacity)
		ring->pos = 0;

	if (ring->valid < ring->capacity)
		++ring->valid;
}

static void reverb_reset(dsp_reverb* reverb, uint32_t channels) {
	ring_reset(&reverb->pre);

	for (unsigned i = 0; i < DSP_COMBS; ++i) {
		ring_reset(&reverb->comb[i]);
		memset(reverb->damp_state[i], 0, channels * sizeof(float));
	}

	for (unsigned i = 0; i < DSP_ALLPASSES; ++i)
		ring_reset(&reverb->allpass[i]);
}

static void reverb_free(dsp_reverb* reverb) {
	ring_free(&reverb->pre);

	for (unsigned i = 0; i < DSP_COMBS; ++i)
		ring_free(&reverb->comb[i]);

	for (unsigned i = 0; i < DSP_ALLPASSES; ++i)
		ring_free(&reverb->allpass[i]);
}

static uint32_t frames_round(uint32_t rate, double seconds) {
	return (uint32_t)(rate * seconds + .5);
}

static bool reverb_allocate(bael_audio_dsp* dsp) {
	dsp_reverb* reverb = &dsp->reverb;

	if (reverb->pre.samples != NULL)
		return true;

	size_t budget = DSP_MAX_EFFECT_BYTES;
	const uint32_t max_offset = frames_round(dsp->rate, .0014);

	if (!ring_allocate(&reverb->pre, frames_round(dsp->rate, .3) + 1, dsp->channels, &budget))
		goto fail;

	for (unsigned i = 0; i < DSP_COMBS; ++i)
		if (!ring_allocate(&reverb->comb[i], frames_round(dsp->rate, comb_seconds[i] * 1.6) + max_offset + 2, dsp->channels, &budget))
			goto fail;

	for (unsigned i = 0; i < DSP_ALLPASSES; ++i)
		if (!ring_allocate(&reverb->allpass[i], frames_round(dsp->rate, allpass_seconds[i] * 1.6) + max_offset + 2, dsp->channels, &budget))
			goto fail;

	reverb->decorrelation = max_offset;

	return true;
fail:
	reverb_free(reverb);

	return false;
}

bael_audio_dsp* bael_dsp_create(uint32_t rate, uint32_t channels) {
	if (rate < 40 || rate > 384000 || channels == 0 || channels > DSP_MAX_CHANNELS)
		return NULL;

	bael_audio_dsp* dsp = (bael_audio_dsp*)bael_calloc(1, sizeof(*dsp));

	if (dsp != NULL) {
		touch_pages(dsp, sizeof(*dsp));
		dsp->rate = rate;
		dsp->channels = channels;
	}

	return dsp;
}

void bael_dsp_destroy(bael_audio_dsp* dsp) {
	if (dsp == NULL)
		return;

	ring_free(&dsp->delay.line);
	reverb_free(&dsp->reverb);
	bael_free(dsp);
}

void bael_dsp_reset(bael_audio_dsp* dsp) {
	if (dsp == NULL)
		return;

	biquad_reset(&dsp->highpass, dsp->channels);

	for (unsigned i = 0; i < 3; ++i)
		biquad_reset(&dsp->eq[i], dsp->channels);
	ring_reset(&dsp->delay.line);
	reverb_reset(&dsp->reverb, dsp->channels);
}

bael_dsp_result bael_dsp_set_highpass(bael_audio_dsp* dsp, bool enabled, double cutoff, double q) {
	if (dsp == NULL || (enabled && (!isfinite(cutoff) || !isfinite(q))))
		return BAEL_DSP_INVALID_ARGUMENT;

	const double values[] = { cutoff, q };

	if (unchanged(&dsp->highpass_command, enabled, values, 2))
		return BAEL_DSP_SUCCESS;

	uint32_t words[7] = { 0 };
	words[0] = enabled;

	if (enabled)
		highpass_coeff(dsp, words + 2, cutoff, q);

	mailbox_post(&dsp->highpass_mail, words, 7);
	remember(&dsp->highpass_command, enabled, values, 2);

	return BAEL_DSP_SUCCESS;
}

bael_dsp_result bael_dsp_set_equalizer(bael_audio_dsp* dsp, bool enabled, double low_gain, double mid_gain, double high_gain, double low_hz, double mid_hz, double high_hz, double mid_q) {
	if (dsp == NULL || (enabled && (!isfinite(low_gain) || !isfinite(mid_gain) || !isfinite(high_gain) || !isfinite(low_hz) || !isfinite(mid_hz) || !isfinite(high_hz) || !isfinite(mid_q))))
		return BAEL_DSP_INVALID_ARGUMENT;

	const double values[] = { low_gain, mid_gain, high_gain, low_hz, mid_hz, high_hz, mid_q };

	if (unchanged(&dsp->eq_command, enabled, values, 7))
		return BAEL_DSP_SUCCESS;

	uint32_t words[17] = { 0 };

	if (enabled) {
		if (low_gain != 0) {
			words[0] |= 1;
			shelf_coeff(dsp, words + 2, false, low_hz, low_gain);
		}

		if (mid_gain != 0) {
			words[0] |= 2;
			peak_coeff(dsp, words + 7, mid_hz, mid_q, mid_gain);
		}

		if (high_gain != 0) {
			words[0] |= 4;
			shelf_coeff(dsp, words + 12, true, high_hz, high_gain);
		}
	}

	mailbox_post(&dsp->eq_mail, words, 17);
	remember(&dsp->eq_command, enabled, values, 7);

	return BAEL_DSP_SUCCESS;
}

bael_dsp_result bael_dsp_set_delay(bael_audio_dsp* dsp, bool enabled, double seconds, double feedback, double wet) {
	if (dsp == NULL || (enabled && (!isfinite(seconds) || !isfinite(feedback) || !isfinite(wet))))
		return BAEL_DSP_INVALID_ARGUMENT;

	enabled = enabled && wet > 0;
	const double values[] = { seconds, feedback, wet };

	if (unchanged(&dsp->delay_command, enabled, values, 3))
		return BAEL_DSP_SUCCESS;

	uint32_t words[5] = { 0 };
	words[0] = enabled;

	if (words[0] != 0) {
		size_t budget = DSP_MAX_EFFECT_BYTES;

		if (!ring_allocate(&dsp->delay.line, dsp->rate * 2 + 1, dsp->channels, &budget))
			return BAEL_DSP_OUT_OF_MEMORY;

		words[2] = frames_round(dsp->rate, clamp(seconds, .001, 2.));

		if (words[2] == 0)
			words[2] = 1;

		words[3] = float_word((float)clamp(feedback, 0., .95));
		words[4] = float_word((float)clamp(wet, 0., 1.));
	}

	mailbox_post(&dsp->delay_mail, words, 5);
	remember(&dsp->delay_command, enabled, values, 3);

	return BAEL_DSP_SUCCESS;
}

bael_dsp_result bael_dsp_set_reverb(bael_audio_dsp* dsp, bool enabled, double wet, double decay, double damping, double pre_delay, double room_size) {
	if (dsp == NULL || (enabled && (!isfinite(wet) || !isfinite(decay) || !isfinite(damping) || !isfinite(pre_delay) || !isfinite(room_size))))
		return BAEL_DSP_INVALID_ARGUMENT;

	enabled = enabled && wet > 0;
	const double values[] = { wet, decay, damping, pre_delay, room_size };

	if (unchanged(&dsp->reverb_command, enabled, values, 5))
		return BAEL_DSP_SUCCESS;

	uint32_t words[15] = { 0 };
	words[0] = enabled;

	if (words[0] != 0) {
		if (!reverb_allocate(dsp))
			return BAEL_DSP_OUT_OF_MEMORY;

		words[2] = float_word((float)clamp(wet, 0., 1.));
		words[3] = float_word((float)(.98 * clamp(damping, 0., 1.)));
		words[4] = frames_round(dsp->rate, clamp(pre_delay, 0., .3));

		double scale = .6 + clamp(room_size, 0., 1.);

		for (unsigned i = 0; i < DSP_COMBS; ++i) {
			double length = comb_seconds[i] * scale;
			uint32_t tap = frames_round(dsp->rate, length);
			words[5 + i] = tap == 0 ? 1 : tap;

			// feedback reaches -60 dB after the requested decay duration
			words[9 + i] = float_word((float)pow(10., -3. * length / clamp(decay, .1, 20.)));
		}

		for (unsigned i = 0; i < DSP_ALLPASSES; ++i) {
			uint32_t tap = frames_round(dsp->rate, allpass_seconds[i] * scale);
			words[13 + i] = tap == 0 ? 1 : tap;
		}
	}

	mailbox_post(&dsp->reverb_mail, words, 15);
	remember(&dsp->reverb_command, enabled, values, 5);

	return BAEL_DSP_SUCCESS;
}

static void read_parameters(bael_audio_dsp* dsp) {
	uint32_t words[DSP_MAIL_WORDS];

	if (mailbox_read(&dsp->highpass_mail, words, 7)) {
		if (dsp->hp_enabled != words[0] || dsp->hp_reset != words[1])
			biquad_reset(&dsp->highpass, dsp->channels);

		dsp->hp_enabled = words[0];
		dsp->hp_reset = words[1];
		biquad_coeff(&dsp->highpass, words + 2);
	}

	if (mailbox_read(&dsp->eq_mail, words, 17)) {
		for (unsigned i = 0; i < 3; ++i) {
			if (((dsp->eq_mask ^ words[0]) & (1u << i)) != 0 || dsp->eq_reset != words[1])
				biquad_reset(&dsp->eq[i], dsp->channels);

			biquad_coeff(&dsp->eq[i], words + 2 + i * 5);
		}

		dsp->eq_mask = words[0];
		dsp->eq_reset = words[1];
	}

	if (mailbox_read(&dsp->delay_mail, words, 5)) {
		dsp_delay* delay = &dsp->delay;

		if (delay->enabled != (words[0] != 0) || delay->reset != words[1])
			ring_reset(&delay->line);

		delay->enabled = words[0] != 0;
		delay->reset = words[1];
		delay->frames = words[2];
		delay->feedback = word_float(words[3]);
		delay->wet = word_float(words[4]);
	}

	if (mailbox_read(&dsp->reverb_mail, words, 15)) {
		dsp_reverb* reverb = &dsp->reverb;

		if (reverb->enabled != (words[0] != 0) || reverb->reset != words[1])
			reverb_reset(reverb, dsp->channels);

		reverb->enabled = words[0] != 0;
		reverb->reset = words[1];
		reverb->wet = word_float(words[2]);
		reverb->damping = word_float(words[3]);
		reverb->pre_tap = words[4];

		for (unsigned i = 0; i < DSP_COMBS; ++i) {
			reverb->comb_tap[i] = words[5 + i];
			reverb->feedback[i] = word_float(words[9 + i]);
		}

		for (unsigned i = 0; i < DSP_ALLPASSES; ++i)
			reverb->allpass_tap[i] = words[13 + i];
	}
}

static void delay_process(dsp_delay* delay, float* pcm, uint32_t frames, uint32_t channels) {
	for (uint32_t f = 0; f < frames; ++f) {
		for (uint32_t c = 0; c < channels; ++c) {
			size_t i = (size_t)f * channels + c;
			float x = pcm[i];

			if (!isfinite(x))
				x = 0;

			float echo = ring_read(&delay->line, delay->frames, c, channels);
			ring_write(&delay->line, c, channels, x + delay->feedback * echo);
			pcm[i] = x * (1 - delay->wet) + echo * delay->wet;
		}

		ring_advance(&delay->line);
	}
}

static void reverb_process(dsp_reverb* reverb, float* pcm, uint32_t frames, uint32_t channels) {
	// stagger comb taps across channels to decorrelate reverb tails
	for (uint32_t f = 0; f < frames; ++f) {
		for (uint32_t c = 0; c < channels; ++c) {
			size_t i = (size_t)f * channels + c;
			float x = pcm[i];

			if (!isfinite(x))
				x = 0;

			float input = reverb->pre_tap == 0 ? x : ring_read(&reverb->pre, reverb->pre_tap, c, channels);
			ring_write(&reverb->pre, c, channels, x);

			uint32_t offset = (c & 1u) ? reverb->decorrelation : 0;
			float signal = 0;

			for (unsigned j = 0; j < DSP_COMBS; ++j) {
				float echo = ring_read(&reverb->comb[j], reverb->comb_tap[j] + offset, c, channels);
				float damp = echo * (1 - reverb->damping) + reverb->damping * reverb->damp_state[j][c];
				reverb->damp_state[j][c] = state_sample(damp);

				// normalize feedback gain to keep sustained inputs bounded
				ring_write(&reverb->comb[j], c, channels, input * (1 - reverb->feedback[j]) + damp * reverb->feedback[j]);
				signal += echo * .25f;
			}

			for (unsigned j = 0; j < DSP_ALLPASSES; ++j) {
				float echo = ring_read(&reverb->allpass[j], reverb->allpass_tap[j] + offset / 4, c, channels);
				float y = echo - .5f * signal;
				ring_write(&reverb->allpass[j], c, channels, signal + .5f * y);
				signal = y;
			}

			pcm[i] = x * (1 - reverb->wet) + signal * reverb->wet;
		}

		ring_advance(&reverb->pre);

		for (unsigned j = 0; j < DSP_COMBS; ++j)
			ring_advance(&reverb->comb[j]);

		for (unsigned j = 0; j < DSP_ALLPASSES; ++j)
			ring_advance(&reverb->allpass[j]);
	}
}

void bael_dsp_process(bael_audio_dsp* dsp, float* pcm, uint32_t frames) {
	if (dsp == NULL || pcm == NULL || frames == 0)
		return;

	read_parameters(dsp);

	if (dsp->hp_enabled != 0)
		biquad_process(&dsp->highpass, pcm, frames, dsp->channels);

	for (unsigned i = 0; i < 3; ++i)
		if ((dsp->eq_mask & (1u << i)) != 0)
			biquad_process(&dsp->eq[i], pcm, frames, dsp->channels);

	if (dsp->delay.enabled)
		delay_process(&dsp->delay, pcm, frames, dsp->channels);

	if (dsp->reverb.enabled)
		reverb_process(&dsp->reverb, pcm, frames, dsp->channels);
}
