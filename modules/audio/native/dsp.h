#ifndef BAEL_AUDIO_DSP_H
#define BAEL_AUDIO_DSP_H

#include <stdbool.h>
#include <stdint.h>

typedef struct bael_audio_dsp bael_audio_dsp;

typedef enum bael_dsp_result { BAEL_DSP_SUCCESS, BAEL_DSP_INVALID_ARGUMENT, BAEL_DSP_OUT_OF_MEMORY } bael_dsp_result;

/* The control thread owns creation, destruction and setters. The mixer calls
 * process() on interleaved float PCM. Reset and destruction require a detached
 * (quiescent) mixer. Setters may be called while playback is active. */
bael_audio_dsp* bael_dsp_create(uint32_t rate, uint32_t channels);
void bael_dsp_destroy(bael_audio_dsp* dsp);
void bael_dsp_reset(bael_audio_dsp* dsp);
void bael_dsp_process(bael_audio_dsp* dsp, float* pcm, uint32_t frames);

bael_dsp_result bael_dsp_set_highpass(bael_audio_dsp* dsp, bool enabled, double cutoff, double q);
bael_dsp_result bael_dsp_set_equalizer(bael_audio_dsp* dsp, bool enabled, double low_gain, double mid_gain, double high_gain, double low_hz, double mid_hz, double high_hz, double mid_q);
bael_dsp_result bael_dsp_set_delay(bael_audio_dsp* dsp, bool enabled, double seconds, double feedback, double wet);
bael_dsp_result bael_dsp_set_reverb(bael_audio_dsp* dsp, bool enabled, double wet, double decay, double damping, double pre_delay, double room_size);

#endif
