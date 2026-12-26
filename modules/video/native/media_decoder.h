#pragma once

#include "frame_buffer_pool.h"
#include "audio_queue.h"
#include "frame_queue.h"
#include "media_types.h"

#include <libavutil/hwcontext.h>
#include <libavutil/pixfmt.h>

#include <stdbool.h>
#include <stdint.h>

typedef struct AVFormatContext AVFormatContext;
typedef struct AVCodecContext AVCodecContext;
typedef struct AVFrame AVFrame;
typedef struct AVPacket AVPacket;
typedef struct AVIOContext AVIOContext;
typedef struct AVBufferRef AVBufferRef;
typedef struct SwrContext SwrContext;
typedef struct SwsContext SwsContext;

typedef int (*MediaRead)(void* opaque, int offset, int size, uint8_t* buffer);

typedef struct MediaDecoder {
	AVFormatContext* formatContext;
	AVIOContext* avioContext;
	AVCodecContext* videoCodecContext;
	AVCodecContext* audioCodecContext;
	AVFrame* videoFrame;
	AVFrame* audioFrame;
	AVPacket* packet;
	SwrContext* swrContext;
	SwsContext* swsContext;
	AVBufferRef* hwDeviceContext;
	enum AVPixelFormat hwPixelFormat;
	enum AVHWDeviceType hwDeviceType;
	int videoStream;
	int audioStream;
	uint8_t* inputBytes;
	MediaRead reader;
	void* readerOpaque;
	uint32_t cancelled;
	size_t inputSize;
	size_t inputPosition;
	double audioTrimBefore;
	bool eof;
	bool paused;
	bool hwEnabled;
	bool hwAccepted;
	bool allowHardwareFallback;
	bool preferNativePixelFormat;
	BaelVideoDecodeMode videoDecodeMode;
	BaelVideoInfo info;
	FrameQueue videoQueue;
	FrameBufferPool videoPool;
	AudioQueue audioQueue;
	char* lastError;
} MediaDecoder;

MediaDecoder* media_decoder_create(void);
void media_decoder_destroy(MediaDecoder* decoder);
void media_decoder_set_video_options(MediaDecoder* decoder, BaelVideoDecodeMode decodeMode, bool allowHardwareFallback, bool preferNativePixelFormat);
bool media_decoder_open(MediaDecoder* decoder, const char* path);
bool media_decoder_open_bytes(MediaDecoder* decoder, const char* path, const uint8_t* bytes, size_t size);
bool media_decoder_open_reader(MediaDecoder* decoder, const char* path, MediaRead reader, void* opaque, int size);
void media_decoder_cancel(MediaDecoder* decoder);
void media_decoder_close(MediaDecoder* decoder);
int media_decoder_decode(MediaDecoder* decoder);
bool media_decoder_seek(MediaDecoder* decoder, double seconds);
void media_decoder_play(MediaDecoder* decoder);
void media_decoder_pause(MediaDecoder* decoder, bool paused);
void media_decoder_stop(MediaDecoder* decoder);
const BaelVideoInfo* media_decoder_get_info(const MediaDecoder* decoder);
BaelVideoFrame* media_decoder_take_video_frame(MediaDecoder* decoder);
BaelVideoAudioChunk* media_decoder_take_audio_chunk(MediaDecoder* decoder, int maxFrames);
const char* media_decoder_get_last_error(const MediaDecoder* decoder);

void bael_video_frame_free(BaelVideoFrame* frame);
void bael_video_audio_chunk_free(BaelVideoAudioChunk* chunk);
