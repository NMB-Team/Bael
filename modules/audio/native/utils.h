#pragma once

// separate symbol names prevent ELF from resolving a proxy back to itself
#define HL_NAME(n) bael_audio_impl_##n

#include <limits.h>
#include <string.h>
#include "types.h"

// concurrent marking needs a pre-write barrier even for rooted slots
static inline void audio_write_barrier(void* slot) {
#ifdef hl_gc_write_barrier
	hl_gc_write_barrier(slot);
#else
	(void)slot;
#endif
}

#define _BUFFER _ABSTRACT(ma_buffer_handle)
#define _SOUND _ABSTRACT(ma_sound_handle)
#define _GROUP _ABSTRACT(ma_group_handle)
#define _DECODER _ABSTRACT(ma_stream_decoder)
#define _PCM_SINK _ABSTRACT(ma_pcm_sink_handle)

// ─── UTILS ──────────────────────────────────────

extern ma_engine engine;
extern HL_THREAD_VAR ma_result lastResult;
extern bool engine_initialized;
bool queue_engine_acquire(void);
void queue_engine_release(void);

void configure_playback_clock(ma_engine_config* config);
ma_result engine_render_frames(ma_engine* engine, float* output, ma_uint64 frames);
ma_result sound_source_init(sound_source* source);
void capture_playback_device_info(ma_device* device, bool usedDefaults);
double sound_playback_delay(const ma_sound_handle* sound);
ma_uint64 sound_source_cursor(const sound_source* source);
void sound_source_set_cursor(sound_source* source, ma_uint64 cursor);
bool seconds_to_frames(double seconds, ma_uint32 rate, ma_uint64* frames);

ma_buffer_handle* buffer_handle_alloc(ma_audio_buffer* buffer);
ma_buffer_handle* buffer_from_pcm(const void* data, ma_format format, ma_uint64 frameCount, ma_uint32 channels, ma_uint32 sampleRate);
void buffer_handle_release(ma_buffer_handle* handle, int force);

void group_handle_ref(ma_group_handle* group);
void group_handle_release(ma_group_handle* handle, int force);
ma_sound_group* group_ptr(ma_group_handle* group);

ma_data_source* stream_decoder_attach(ma_stream_decoder* decoder);
void stream_decoder_release_use(ma_stream_decoder* decoder);
HL_PRIM int HL_NAME(stream_decode)(ma_stream_decoder* decoder, vbyte* out, int outSize, int outPos, int sampleStart, int sampleCount);

ma_result decoder_open_memory(ma_decoder* decoder, const void* bytes, size_t size, ma_format format);
ma_result decoder_open_file(ma_decoder* decoder, const char* path, ma_format format);
ma_result decoder_validate_layout(ma_data_source* backend, const ma_decoding_backend_vtable* vtable);
ma_result decoder_get_format(ma_data_source* source, ma_uint32* channels, ma_uint32* sampleRate, ma_uint64* frames);
void sound_callback_state_set(ma_sound_handle* sound, ma_uint32 state);
bool sound_callback_state_change(ma_sound_handle* sound, ma_uint32 expected, ma_uint32 state);
bool pcm_sink_atomics_are_lock_free(ma_pcm_sink_handle* sink);
bool pcm_sink_load_flag(const ma_atomic_uint32* flag);
void pcm_sink_store_flag(ma_atomic_uint32* flag, bool value);
void pcm_sink_record_underrun(ma_pcm_sink_handle* sink, ma_uint32 frames);
ma_uint64 pcm_sink_read_counter(const ma_atomic_uint64* counter);
void release_all_sounds(void);
void release_all_groups(void);
int is_opus_stream(const unsigned char* bytes, size_t size);
int is_vorbis_stream(const unsigned char* bytes, size_t size);

ma_buffer_handle* decode_to_buffer(ma_decoder* decoder);
