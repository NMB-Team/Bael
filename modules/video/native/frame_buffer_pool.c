#include "frame_buffer_pool.h"

#include <stdlib.h>
#ifdef _MSC_VER
#include <windows.h>
#endif

static uint32_t buffer_refs(FrameBuffer* b) {
#ifdef _MSC_VER
	return (uint32_t)InterlockedCompareExchange((volatile LONG*)&b->refs, 0, 0);
#else
	return __atomic_load_n(&b->refs, __ATOMIC_ACQUIRE);
#endif
}

static void retain_buffer(FrameBuffer* b) {
#ifdef _MSC_VER
	InterlockedIncrement((volatile LONG*)&b->refs);
#else
	__atomic_add_fetch(&b->refs, 1, __ATOMIC_RELAXED);
#endif
}

void frame_buffer_pool_init(FrameBufferPool* pool) {
	pool->buffers = NULL;
}

void frame_buffer_pool_dispose(FrameBufferPool* pool) {
	FrameBuffer* buffer = pool->buffers;
	while (buffer != NULL) {
		FrameBuffer* next = buffer->next;
		release_frame_buffer(buffer);
		buffer = next;
	}
	pool->buffers = NULL;
}

FrameBuffer* acquire_frame_buffer(FrameBufferPool* pool, int width, int height, BaelVideoPixelFormat format, size_t size) {
	FrameBuffer* available = NULL;
	for (FrameBuffer* buffer = pool->buffers; buffer != NULL; buffer = buffer->next) {
		if (buffer_refs(buffer) != 1)
			continue;
		if (buffer->width == width && buffer->height == height && buffer->format == format && buffer->capacity >= size) {
			retain_buffer(buffer);
			return buffer;
		}
		if (available == NULL)
			available = buffer;
	}

	if (available == NULL) {
		available = (FrameBuffer*)calloc(1, sizeof(FrameBuffer));
		if (available == NULL)
			return NULL;
		available->refs = 1;
		available->next = pool->buffers;
		pool->buffers = available;
	}

	if (available->capacity < size) {
		uint8_t* data = (uint8_t*)realloc(available->data, size);
		if (data == NULL)
			return NULL;
		available->data = data;
		available->capacity = size;
	}
	available->width = width;
	available->height = height;
	available->format = format;
	retain_buffer(available);
	return available;
}

void release_frame_buffer(FrameBuffer* buffer) {
	if (buffer == NULL)
		return;
#ifdef _MSC_VER
	const uint32_t refs = (uint32_t)InterlockedDecrement((volatile LONG*)&buffer->refs);
#else
	const uint32_t refs = __atomic_sub_fetch(&buffer->refs, 1, __ATOMIC_ACQ_REL);
#endif
	if (refs == 0) {
		free(buffer->data);
		free(buffer);
	}
}
