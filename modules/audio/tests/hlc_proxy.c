#include <hl.h>
#include <stdio.h>

// without a device the HLC proxies should return zero or false
extern int bael_audio_engine_get_sample_rate(void);
extern int bael_audio_queue_sample_rate(void*);
extern bool bael_audio_queue_has_hrtf(void*);
extern bool bael_audio_queue_set_hrtf(void*, void*, bool);
extern bool bael_audio_queue_set_highpass(void*, void*, bool, double, double);
extern bool bael_audio_queue_set_equalizer(void*, void*, bool, double, double, double, double, double, double, double);
extern bool bael_audio_queue_set_delay(void*, void*, bool, double, double, double);
extern bool bael_audio_queue_set_reverb(void*, void*, bool, double, double, double, double, double);

int main(void) {
	if (bael_audio_engine_get_sample_rate() != 0 || bael_audio_queue_sample_rate(NULL) != 0 || bael_audio_queue_has_hrtf(NULL) || bael_audio_queue_set_hrtf(NULL, NULL, true) || bael_audio_queue_set_highpass(NULL, NULL, true, 600., .7) ||
	    bael_audio_queue_set_equalizer(NULL, NULL, true, 2., -2., 3., 250., 1000., 7000., 1.) || bael_audio_queue_set_delay(NULL, NULL, true, .1, .3, .5) || bael_audio_queue_set_reverb(NULL, NULL, true, .5, 1., .3, .02, .5))
		return 1;
	puts("Bael audio HLC proxy dispatch passed.");

	return 0;
}
