#pragma once

#include <hl.h>
#include <stddef.h>

#ifdef _GUID
#undef _GUID
#endif

#define MA_NO_VORBIS
#include <miniaudio.h>
#include "extras/decoders/libopus/miniaudio_libopus.h"
#include "extras/decoders/libvorbis/miniaudio_libvorbis.h"

// ─── TYPES ──────────────────────────────────────

typedef struct ma_buffer_handle {
	void (*finalize)(struct ma_buffer_handle*);
	ma_audio_buffer* buffer;
	int refCount;
	int disposeRequested;
} ma_buffer_handle;

typedef struct ma_group_handle {
	void (*finalize)(struct ma_group_handle*);
	ma_sound_group group;
	struct ma_group_handle* parent;
	struct ma_group_handle* next;
	struct ma_group_handle** prev;
	int refCount;
	int initialized;
	int disposeRequested;
} ma_group_handle;

typedef struct {
	ma_data_source_base base;
	ma_data_source* data;
	ma_sound* owner;
	MA_ATOMIC(8, ma_uint64) cursor;
	ma_uint64 length;
	ma_format format;
	ma_uint32 channels;
	ma_uint32 sampleRate;
} sound_source;

typedef struct ma_sound_handle {
	void (*finalize)(struct ma_sound_handle*);
	ma_sound sound;
	ma_buffer_handle* buffer;
	struct ma_stream_decoder* stream;
	ma_group_handle* parent;
	ma_audio_buffer_ref bufferRef;
	sound_source source;
	vclosure* callback;
	MA_ATOMIC(4, ma_uint32) callbackState;
	struct ma_sound_handle* callbackNext;
	struct ma_sound_handle** callbackPrev;
	struct ma_sound_handle* next;
	struct ma_sound_handle** prev;
	int initialized;
} ma_sound_handle;

typedef struct ma_stream_decoder {
	void (*finalize)(struct ma_stream_decoder*);
	vbyte* bytes;
	vclosure* reader;
	size_t readerSize;
	size_t readerOffset;
	union {
		ma_decoder builtin;
		ma_libvorbis vorbis;
		ma_libopus opus;
	} backend;
	ma_data_source* source;
	const ma_decoding_backend_vtable* readerBackend;
	ma_uint32 channels;
	ma_uint32 sampleRate;
	ma_uint64 frameCount;
	int nextReadFrame;
	MA_ATOMIC(4, ma_spinlock) lock;
	bool inUse;
	bool disposeRequested;
} ma_stream_decoder;

#ifdef _WIN32
#include <windows.h>
typedef CRITICAL_SECTION am_mutex;
#define am_mutex_init(m) (InitializeCriticalSection(m), 0)
#define am_mutex_lock(m) EnterCriticalSection(m)
#define am_mutex_unlock(m) LeaveCriticalSection(m)
#define am_mutex_uninit(m) DeleteCriticalSection(m)
#else
#include <pthread.h>
typedef pthread_mutex_t am_mutex;
#define am_mutex_init(m) pthread_mutex_init(m, NULL)
#define am_mutex_lock(m) pthread_mutex_lock(m)
#define am_mutex_unlock(m) pthread_mutex_unlock(m)
#define am_mutex_uninit(m) pthread_mutex_destroy(m)
#endif

typedef struct ma_pcm_sink_handle {
	void (*finalize)(struct ma_pcm_sink_handle*);
	ma_device device;
	am_mutex mutex;
	ma_rb ring;
	size_t frameSize;
	ma_uint64 writtenFrames;
	ma_atomic_uint64 underrunCount;
	ma_atomic_uint64 underrunFrames;
	ma_atomic_uint32 paused;
	ma_atomic_uint32 streamEnded;
	bool initialized;
} ma_pcm_sink_handle;
