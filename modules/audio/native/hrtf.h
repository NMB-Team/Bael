#pragma once

#include <stdbool.h>
#include <stdint.h>

typedef struct bael_hrtf_context bael_hrtf_context;
typedef struct bael_hrtf_source bael_hrtf_source;

/* Control thread only: context/effect allocation and lifetime. */
bael_hrtf_context* bael_hrtf_create(uint32_t sample_rate);
void bael_hrtf_destroy(bael_hrtf_context* context);
bael_hrtf_source* bael_hrtf_source_create(bael_hrtf_context* context);
void bael_hrtf_source_destroy(bael_hrtf_source* source);
/* Stop/detach the mixer before resetting. */
void bael_hrtf_reset(bael_hrtf_source* source);

/* Single control-thread writer; real-time reader takes a coherent snapshot. */
void bael_hrtf_set(bael_hrtf_source* source, bool spatial, float x, float y, float z, float gain);
void bael_hrtf_process(bael_hrtf_source* source, float* stereo, uint32_t frames);
uint32_t bael_hrtf_latency(bael_hrtf_source* source);

/* Transform to Steam Audio listener coordinates (+X right, +Y up, -Z forward).
 * Returns source distance; the fallback facing direction is -Z. */
float bael_hrtf_relative(const float source[3], const float listener[3], const float forward[3], const float up[3], float direction[3]);

#ifdef BAEL_HRTF_ALLOC_TEST
uint32_t bael_hrtf_test_allocations(void);
#endif
