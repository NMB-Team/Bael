#include "utils.h"

// ─── SOUND ──────────────────────────────────────

static ma_sound* sound_ptr(ma_sound_handle* sound) {
	return sound == NULL || !sound->initialized ? NULL : &sound->sound;
}

static ma_result sound_source_read(ma_data_source* data, void* out, ma_uint64 frames, ma_uint64* read) {
	sound_source* source = (sound_source*)data;
	ma_result result = ma_data_source_read_pcm_frames(source->data, out, frames, read);

	if (*read != 0)
		sound_source_set_cursor(source, sound_source_cursor(source) + *read);

	return result;
}

static ma_result sound_source_seek(ma_data_source* data, ma_uint64 frame) {
	sound_source* source = (sound_source*)data;
	ma_result result = ma_data_source_seek_to_pcm_frame(source->data, frame);
	ma_uint64 cursor;

	if (ma_data_source_get_cursor_in_pcm_frames(source->data, &cursor) == MA_SUCCESS)
		sound_source_set_cursor(source, cursor);
	else if (result == MA_SUCCESS)
		sound_source_set_cursor(source, frame);

	// pending seeks are applied on the mixer thread, before consuming cached input
	if (result == MA_SUCCESS && !ma_sound_at_end(source->owner)) {
		source->owner->processingCacheFramesRemaining = 0;
		ma_resampler_reset(&source->owner->engineNode.resampler);
	}

	return result;
}

static ma_result sound_source_format(ma_data_source* data, ma_format* format, ma_uint32* channels, ma_uint32* sampleRate, ma_channel* channelMap, size_t channelMapCap) {
	sound_source* source = (sound_source*)data;

	if (channelMap != NULL)
		return ma_data_source_get_data_format(source->data, format, channels, sampleRate, channelMap, channelMapCap);

	if (format != NULL)
		*format = source->format;
	if (channels != NULL)
		*channels = source->channels;
	if (sampleRate != NULL)
		*sampleRate = source->sampleRate;

	return MA_SUCCESS;
}

static ma_result sound_source_get_cursor(ma_data_source* data, ma_uint64* cursor) {
	*cursor = sound_source_cursor((sound_source*)data);
	return MA_SUCCESS;
}

static ma_result sound_source_length(ma_data_source* data, ma_uint64* frames) {
	*frames = ((sound_source*)data)->length;
	return MA_SUCCESS;
}

static const ma_data_source_vtable sound_source_vtable = { sound_source_read, sound_source_seek, sound_source_format, sound_source_get_cursor, sound_source_length, NULL, 0 };

ma_result sound_source_init(sound_source* source) {
	ma_result result = ma_data_source_get_data_format(source->data, &source->format, &source->channels, &source->sampleRate, NULL, 0);

	if (result != MA_SUCCESS)
		return result;

	ma_data_source_config config = ma_data_source_config_init();
	config.vtable = &sound_source_vtable;

	ma_uint64 cursor;

	if (ma_data_source_get_cursor_in_pcm_frames(source->data, &cursor) == MA_SUCCESS)
		sound_source_set_cursor(source, cursor);

	return ma_data_source_init(&config, &source->base);
}

static MA_ATOMIC(4, ma_spinlock) sound_lock;

enum { CALLBACK_DISABLED, CALLBACK_ARMED, CALLBACK_PENDING };

static ma_sound_handle* sounds;
static ma_sound_handle* callbacks;
static ma_sound_handle* dispatch_next;
static bool dispatching;

static void sound_set_callback(ma_sound_handle* sound, vclosure* callback) {
	audio_write_barrier(&sound->callback);
	sound->callback = callback;
	sound_callback_state_set(sound, callback == NULL ? CALLBACK_DISABLED : CALLBACK_ARMED);

	if (callback != NULL && sound->callbackPrev == NULL) {
		sound->callbackNext = callbacks;
		sound->callbackPrev = &callbacks;

		if (callbacks != NULL)
			callbacks->callbackPrev = &sound->callbackNext;

		callbacks = sound;
	} else if (callback == NULL && sound->callbackPrev != NULL) {
		// keep the dispatch cursor valid even when a callback removes the next sound
		if (dispatch_next == sound)
			dispatch_next = sound->callbackNext;

		*sound->callbackPrev = sound->callbackNext;
		if (sound->callbackNext != NULL)
			sound->callbackNext->callbackPrev = sound->callbackPrev;

		sound->callbackPrev = NULL;
		sound->callbackNext = NULL;
	}
}

static void sound_handle_release(ma_sound_handle* sound) {
	if (sound == NULL)
		return;

	ma_spinlock_lock(&sound_lock);

	if (!sound->initialized) {
		ma_spinlock_unlock(&sound_lock);
		return;
	}

	sound->initialized = 0;
	sound_set_callback(sound, NULL);

	*sound->prev = sound->next;
	if (sound->next != NULL)
		sound->next->prev = sound->prev;

	sound->next = NULL;
	sound->prev = NULL;
	ma_spinlock_unlock(&sound_lock);

	// detach and wait for the mixer before releasing the data source
	ma_sound_uninit(&sound->sound);
	ma_data_source_uninit(&sound->source.base);
	sound->finalize = NULL;
	hl_remove_root(&sound->callback);

	ma_buffer_handle* buffer = sound->buffer;

	if (buffer != NULL) {
		ma_audio_buffer_ref_uninit(&sound->bufferRef);
		buffer->refCount--;

		if (buffer->disposeRequested && buffer->refCount == 0)
			buffer_handle_release(buffer, 0);

		audio_write_barrier(&sound->buffer);
		sound->buffer = NULL;
		hl_remove_root(&sound->buffer);
	}

	ma_stream_decoder* stream = sound->stream;

	if (stream != NULL) {
		stream_decoder_release_use(stream);

		audio_write_barrier(&sound->stream);
		sound->stream = NULL;
		hl_remove_root(&sound->stream);
	}

	ma_group_handle* parent = sound->parent;

	if (parent != NULL) {
		parent->refCount--;

		if (parent->disposeRequested && parent->refCount == 0)
			group_handle_release(parent, 0);

		audio_write_barrier(&sound->parent);
		sound->parent = NULL;
		hl_remove_root(&sound->parent);
	}
}

void release_all_sounds(void) {
	while (sounds != NULL)
		sound_handle_release(sounds);
}

HL_PRIM void HL_NAME(sound_dispose)(ma_sound_handle* sound) {
	sound_handle_release(sound);
}
DEFINE_PRIM(_VOID, sound_dispose, _SOUND);

static void sound_end_callback(void* userData, ma_sound* rawSound) {
	ma_sound_handle* sound = (ma_sound_handle*)userData;
	(void)rawSound;

	sound_callback_state_change(sound, CALLBACK_ARMED, CALLBACK_PENDING);
}

static ma_sound_handle* sound_init(ma_buffer_handle* buffer, ma_stream_decoder* stream, ma_group_handle* parent) {
	ma_sound_handle* sound = (ma_sound_handle*)hl_gc_alloc_finalizer(sizeof(ma_sound_handle));
	memset(sound, 0, sizeof(ma_sound_handle));

	ma_sound_config config = ma_sound_config_init_2(&engine);
	config.pInitialAttachment = group_ptr(parent);
	config.endCallback = sound_end_callback;
	config.pEndCallbackUserData = sound;

	if (buffer != NULL) {
		const ma_audio_buffer_ref* source = &buffer->buffer->ref;

		lastResult = ma_audio_buffer_ref_init(source->format, source->channels, source->pData, source->sizeInFrames, &sound->bufferRef);

		if (lastResult != MA_SUCCESS)
			return NULL;

		sound->bufferRef.sampleRate = source->sampleRate;
		sound->source.data = &sound->bufferRef;
		sound->source.length = source->sizeInFrames;
	} else {
		sound->source.data = stream_decoder_attach(stream);

		if (sound->source.data == NULL)
			return NULL;

		sound->source.length = stream->frameCount;
	}

	sound->source.owner = &sound->sound;
	lastResult = sound_source_init(&sound->source);

	if (lastResult == MA_SUCCESS) {
		config.pDataSource = &sound->source.base;
		lastResult = ma_sound_init_ex(&engine, &config, &sound->sound);

		if (lastResult != MA_SUCCESS)
			ma_data_source_uninit(&sound->source.base);
	}

	if (lastResult != MA_SUCCESS) {
		if (buffer != NULL)
			ma_audio_buffer_ref_uninit(&sound->bufferRef);
		else
			stream_decoder_release_use(stream);

		return NULL;
	}

	if (buffer != NULL) {
		buffer->refCount++;
		audio_write_barrier(&sound->buffer);
		sound->buffer = buffer;
		hl_add_root(&sound->buffer);
	} else {
		audio_write_barrier(&sound->stream);
		sound->stream = stream;
		hl_add_root(&sound->stream);
	}

	if (parent != NULL) {
		group_handle_ref(parent);
		audio_write_barrier(&sound->parent);
		sound->parent = parent;
		hl_add_root(&sound->parent);
	}

	hl_add_root(&sound->callback);
	sound->finalize = sound_handle_release;

	ma_spinlock_lock(&sound_lock);
	sound->initialized = 1;
	sound->next = sounds;
	sound->prev = &sounds;

	if (sounds != NULL)
		sounds->prev = &sound->next;

	sounds = sound;
	ma_spinlock_unlock(&sound_lock);

	return sound;
}

HL_PRIM ma_sound_handle* HL_NAME(sound_init)(ma_buffer_handle* buffer, ma_group_handle* parent) {
	if (!engine_initialized || buffer == NULL || buffer->buffer == NULL || buffer->disposeRequested || (parent != NULL && (!parent->initialized || parent->disposeRequested))) {
		lastResult = MA_INVALID_ARGS;

		return NULL;
	}

	return sound_init(buffer, NULL, parent);
}
DEFINE_PRIM(_SOUND, sound_init, _BUFFER _GROUP);

HL_PRIM ma_sound_handle* HL_NAME(sound_init_stream)(ma_stream_decoder* stream, ma_group_handle* parent) {
	if (!engine_initialized || stream == NULL || (parent != NULL && (!parent->initialized || parent->disposeRequested))) {
		lastResult = MA_INVALID_ARGS;

		return NULL;
	}

	return sound_init(NULL, stream, parent);
}
DEFINE_PRIM(_SOUND, sound_init_stream, _DECODER _GROUP);

static bool sound_is_active(ma_sound* sound) {
	ma_uint64 now = ma_engine_get_time_in_pcm_frames(&engine);

	return ma_node_get_state_by_time(sound, now) == ma_node_state_started && ma_node_get_state_time(sound, ma_node_state_stopped) > now;
}

static ma_result sound_start_at(ma_sound* sound, ma_uint64 frame) {
	// disarm a pending start while replacing the two scheduling boundaries
	ma_sound_stop(sound);
	ma_sound_reset_stop_time(sound);
	ma_sound_set_start_time_in_pcm_frames(sound, frame);

	return ma_sound_start(sound);
}

HL_PRIM bool HL_NAME(sound_start)(ma_sound_handle* sound) {
	ma_sound* rawSound = sound_ptr(sound);

	if (rawSound == NULL)
		lastResult = MA_INVALID_ARGS;
	else if (sound_is_active(rawSound))
		lastResult = MA_SUCCESS;
	else
		lastResult = sound_start_at(rawSound, 0);

	return lastResult == MA_SUCCESS;
}
DEFINE_PRIM(_BOOL, sound_start, _SOUND);

HL_PRIM bool HL_NAME(sound_stop)(ma_sound_handle* sound) {
	lastResult = ma_sound_stop(sound_ptr(sound));

	return lastResult == MA_SUCCESS;
}
DEFINE_PRIM(_BOOL, sound_stop, _SOUND);

static bool schedule_sound(ma_sound* sound, ma_uint64 frame, bool start) {
	if (start) {
		lastResult = sound_is_active(sound) ? MA_INVALID_OPERATION : sound_start_at(sound, frame);
	} else if (ma_node_get_state(sound) != ma_node_state_started) {
		lastResult = MA_INVALID_OPERATION;
	} else if (frame < ma_node_get_state_time(sound, ma_node_state_started)) {
		lastResult = MA_INVALID_ARGS;
	} else {
		ma_sound_set_stop_time_in_pcm_frames(sound, frame);
		lastResult = MA_SUCCESS;
	}

	return lastResult == MA_SUCCESS;
}

HL_PRIM bool HL_NAME(sound_schedule_frame)(ma_sound_handle* sound, int64 frame, bool start) {
	ma_sound* rawSound = sound_ptr(sound);

	if (rawSound == NULL || frame < 0) {
		lastResult = MA_INVALID_ARGS;

		return false;
	}

	return schedule_sound(rawSound, (ma_uint64)frame, start);
}
DEFINE_PRIM(_BOOL, sound_schedule_frame, _SOUND _I64 _BOOL);

HL_PRIM bool HL_NAME(sound_schedule_seconds)(ma_sound_handle* sound, double seconds, bool start) {
	ma_sound* rawSound = sound_ptr(sound);
	ma_uint64 frame;

	if (rawSound == NULL || !seconds_to_frames(seconds, ma_engine_get_sample_rate(&engine), &frame)) {
		lastResult = MA_INVALID_ARGS;

		return false;
	}

	return schedule_sound(rawSound, frame, start);
}
DEFINE_PRIM(_BOOL, sound_schedule_seconds, _SOUND _F64 _BOOL);

HL_PRIM int HL_NAME(sound_seek_samples)(ma_sound_handle* sound, int sample) {
	if (sample < 0)
		sample = 0;

	lastResult = ma_sound_seek_to_pcm_frame(sound_ptr(sound), (ma_uint64)sample);

	return lastResult == MA_SUCCESS ? sample : -1;
}
DEFINE_PRIM(_I32, sound_seek_samples, _SOUND _I32);

static double sound_seek_time(ma_sound_handle* sound, double time, double unitsPerSecond) {
	if (time < 0)
		time = 0;

	ma_sound* rawSound = sound_ptr(sound);
	ma_uint64 frame;

	if (rawSound == NULL || !seconds_to_frames(time / unitsPerSecond, sound->source.sampleRate, &frame)) {
		lastResult = MA_INVALID_ARGS;

		return -1;
	}

	lastResult = ma_sound_seek_to_pcm_frame(rawSound, frame);

	return lastResult == MA_SUCCESS ? time : -1;
}

HL_PRIM double HL_NAME(sound_seek_seconds)(ma_sound_handle* sound, double seconds) {
	return sound_seek_time(sound, seconds, 1.0);
}
DEFINE_PRIM(_F64, sound_seek_seconds, _SOUND _F64);

HL_PRIM double HL_NAME(sound_seek_milliseconds)(ma_sound_handle* sound, double milliseconds) {
	return sound_seek_time(sound, milliseconds, 1000.0);
}
DEFINE_PRIM(_F64, sound_seek_milliseconds, _SOUND _F64);

HL_PRIM int HL_NAME(sound_get_cursor_samples)(ma_sound_handle* sound) {
	ma_uint64 cursor = 0;
	lastResult = ma_sound_get_cursor_in_pcm_frames(sound_ptr(sound), &cursor);

	return lastResult == MA_SUCCESS ? (int)cursor : 0;
}
DEFINE_PRIM(_I32, sound_get_cursor_samples, _SOUND);

HL_PRIM bool HL_NAME(sound_is_playing)(ma_sound_handle* sound) {
	ma_sound* rawSound = sound_ptr(sound);

	return rawSound != NULL && sound_is_active(rawSound);
}
DEFINE_PRIM(_BOOL, sound_is_playing, _SOUND);

HL_PRIM void HL_NAME(sound_set_end_callback)(ma_sound_handle* sound, vclosure* callback) {
	ma_spinlock_lock(&sound_lock);

	if (sound_ptr(sound) == NULL)
		lastResult = MA_INVALID_ARGS;
	else {
		sound_set_callback(sound, callback);
		lastResult = MA_SUCCESS;
	}

	ma_spinlock_unlock(&sound_lock);
}
DEFINE_PRIM(_VOID, sound_set_end_callback, _SOUND _FUN(_VOID, _NO_ARG));

HL_PRIM void HL_NAME(sound_clear_end_callback)(ma_sound_handle* sound) {
	HL_NAME(sound_set_end_callback)(sound, NULL);
}
DEFINE_PRIM(_VOID, sound_clear_end_callback, _SOUND);

HL_PRIM double HL_NAME(sound_get_volume)(ma_sound_handle* sound) {
	return ma_sound_get_volume(sound_ptr(sound));
}
DEFINE_PRIM(_F64, sound_get_volume, _SOUND);
HL_PRIM double HL_NAME(sound_set_volume)(ma_sound_handle* sound, double value) {
	ma_sound_set_volume(sound_ptr(sound), value);

	return value;
}
DEFINE_PRIM(_F64, sound_set_volume, _SOUND _F64);
HL_PRIM double HL_NAME(sound_get_pan)(ma_sound_handle* sound) {
	return ma_sound_get_pan(sound_ptr(sound));
}
DEFINE_PRIM(_F64, sound_get_pan, _SOUND);
HL_PRIM double HL_NAME(sound_set_pan)(ma_sound_handle* sound, double value) {
	ma_sound_set_pan(sound_ptr(sound), value);

	return value;
}
DEFINE_PRIM(_F64, sound_set_pan, _SOUND _F64);

HL_PRIM int HL_NAME(sound_get_pan_mode)(ma_sound_handle* sound) {
	return (int)ma_sound_get_pan_mode(sound_ptr(sound));
}
DEFINE_PRIM(_I32, sound_get_pan_mode, _SOUND);

HL_PRIM int HL_NAME(sound_set_pan_mode)(ma_sound_handle* sound, int mode) {
	ma_sound_set_pan_mode(sound_ptr(sound), (ma_pan_mode)mode);

	return mode;
}
DEFINE_PRIM(_I32, sound_set_pan_mode, _SOUND _I32);

HL_PRIM double HL_NAME(sound_get_pitch)(ma_sound_handle* sound) {
	return ma_sound_get_pitch(sound_ptr(sound));
}
DEFINE_PRIM(_F64, sound_get_pitch, _SOUND);
HL_PRIM double HL_NAME(sound_set_pitch)(ma_sound_handle* sound, double value) {
	ma_sound_set_pitch(sound_ptr(sound), value);

	return value;
}
DEFINE_PRIM(_F64, sound_set_pitch, _SOUND _F64);

HL_PRIM bool HL_NAME(sound_get_spatialization_enabled)(ma_sound_handle* sound) {
	return ma_sound_is_spatialization_enabled(sound_ptr(sound)) == MA_TRUE;
}
DEFINE_PRIM(_BOOL, sound_get_spatialization_enabled, _SOUND);

HL_PRIM bool HL_NAME(sound_set_spatialization_enabled)(ma_sound_handle* sound, bool enabled) {
	ma_sound_set_spatialization_enabled(sound_ptr(sound), enabled ? MA_TRUE : MA_FALSE);

	return enabled;
}
DEFINE_PRIM(_BOOL, sound_set_spatialization_enabled, _SOUND _BOOL);

HL_PRIM void HL_NAME(sound_set_position)(ma_sound_handle* sound, double x, double y, double z) {
	ma_sound_set_position(sound_ptr(sound), (float)x, (float)y, (float)z);
}
DEFINE_PRIM(_VOID, sound_set_position, _SOUND _F64 _F64 _F64);

HL_PRIM void HL_NAME(sound_set_velocity)(ma_sound_handle* sound, double x, double y, double z) {
	ma_sound_set_velocity(sound_ptr(sound), (float)x, (float)y, (float)z);
}
DEFINE_PRIM(_VOID, sound_set_velocity, _SOUND _F64 _F64 _F64);

HL_PRIM void HL_NAME(listener_set_position)(int index, double x, double y, double z) {
	ma_engine_listener_set_position(&engine, (ma_uint32)index, (float)x, (float)y, (float)z);
}
DEFINE_PRIM(_VOID, listener_set_position, _I32 _F64 _F64 _F64);

HL_PRIM void HL_NAME(listener_set_direction)(int index, double x, double y, double z) {
	ma_engine_listener_set_direction(&engine, (ma_uint32)index, (float)x, (float)y, (float)z);
}
DEFINE_PRIM(_VOID, listener_set_direction, _I32 _F64 _F64 _F64);

HL_PRIM void HL_NAME(listener_set_world_up)(int index, double x, double y, double z) {
	ma_engine_listener_set_world_up(&engine, (ma_uint32)index, (float)x, (float)y, (float)z);
}
DEFINE_PRIM(_VOID, listener_set_world_up, _I32 _F64 _F64 _F64);

HL_PRIM double HL_NAME(sound_get_mixed_time_seconds)(ma_sound_handle* sound) {
	if (sound_ptr(sound) == NULL || sound->source.sampleRate == 0)
		return 0;

	return (double)sound_source_cursor(&sound->source) / sound->source.sampleRate;
}
DEFINE_PRIM(_F64, sound_get_mixed_time_seconds, _SOUND);

static double sound_time_seconds(ma_sound_handle* sound) {
	ma_uint64 cursor;
	lastResult = ma_sound_get_cursor_in_pcm_frames(sound_ptr(sound), &cursor);

	if (lastResult != MA_SUCCESS || sound->source.sampleRate == 0)
		return 0;

	double position = (double)cursor / sound->source.sampleRate - sound_playback_delay(sound);

	return position > 0 ? position : 0;
}

HL_PRIM double HL_NAME(sound_get_time)(ma_sound_handle* sound) {
	return sound_time_seconds(sound) * 1000.0;
}
DEFINE_PRIM(_F64, sound_get_time, _SOUND);

HL_PRIM double HL_NAME(sound_set_time)(ma_sound_handle* sound, double seconds) {
	return HL_NAME(sound_seek_milliseconds)(sound, seconds);
}
DEFINE_PRIM(_F64, sound_set_time, _SOUND _F64);

HL_PRIM double HL_NAME(sound_get_time_seconds)(ma_sound_handle* sound) {
	return sound_time_seconds(sound);
}
DEFINE_PRIM(_F64, sound_get_time_seconds, _SOUND);

HL_PRIM double HL_NAME(sound_set_time_seconds)(ma_sound_handle* sound, double seconds) {
	return HL_NAME(sound_seek_seconds)(sound, seconds);
}
DEFINE_PRIM(_F64, sound_set_time_seconds, _SOUND _F64);

HL_PRIM double HL_NAME(sound_get_duration)(ma_sound_handle* sound) {
	float length = 0;
	lastResult = ma_sound_get_length_in_seconds(sound_ptr(sound), &length);

	return lastResult == MA_SUCCESS ? (double)length * 1000.0 : 0;
}
DEFINE_PRIM(_F64, sound_get_duration, _SOUND);

HL_PRIM double HL_NAME(sound_get_duration_seconds)(ma_sound_handle* sound) {
	float length = 0;
	lastResult = ma_sound_get_length_in_seconds(sound_ptr(sound), &length);

	return lastResult == MA_SUCCESS ? length : 0;
}
DEFINE_PRIM(_F64, sound_get_duration_seconds, _SOUND);

HL_PRIM int HL_NAME(sound_get_length_samples)(ma_sound_handle* sound) {
	ma_uint64 length = 0;
	lastResult = ma_sound_get_length_in_pcm_frames(sound_ptr(sound), &length);

	return lastResult == MA_SUCCESS ? (int)length : 0;
}
DEFINE_PRIM(_I32, sound_get_length_samples, _SOUND);

HL_PRIM int HL_NAME(update)() {
	int dispatched = 0;

	ma_spinlock_lock(&sound_lock);

	if (dispatching) {
		ma_spinlock_unlock(&sound_lock);

		return 0;
	}

	dispatching = true;
	dispatch_next = callbacks;

	while (dispatch_next != NULL) {
		ma_sound_handle* sound = dispatch_next;
		dispatch_next = sound->callbackNext;

		if (sound_callback_state_change(sound, CALLBACK_PENDING, CALLBACK_ARMED)) {
			vclosure* callback = sound->callback;
			bool isException = false;

			ma_spinlock_unlock(&sound_lock);
			hl_dyn_call_safe(callback, NULL, 0, &isException);
			dispatched++;
			ma_spinlock_lock(&sound_lock);
		}
	}

	dispatching = false;
	ma_spinlock_unlock(&sound_lock);

	return dispatched;
}
DEFINE_PRIM(_I32, update, _NO_ARG);
