#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef enum BaelVideoPixelFormat {
	BAEL_VIDEO_PIXEL_FORMAT_RGBA = 0,
	BAEL_VIDEO_PIXEL_FORMAT_YUV420P = 1,
	BAEL_VIDEO_PIXEL_FORMAT_NV12 = 2,
	BAEL_VIDEO_PIXEL_FORMAT_P010 = 3
} BaelVideoPixelFormat;

typedef enum BaelVideoDecodeMode {
	BAEL_VIDEO_DECODE_SOFTWARE = 0,
	BAEL_VIDEO_DECODE_HARDWARE_AUTO = 1,
	BAEL_VIDEO_DECODE_HARDWARE_D3D11VA = 2,
	BAEL_VIDEO_DECODE_HARDWARE_DXVA2 = 3,
	BAEL_VIDEO_DECODE_HARDWARE_VAAPI = 4,
	BAEL_VIDEO_DECODE_HARDWARE_VIDEOTOOLBOX = 5,
	BAEL_VIDEO_DECODE_HARDWARE_CUDA = 6,
	BAEL_VIDEO_DECODE_HARDWARE_D3D12VA = 7
} BaelVideoDecodeMode;

typedef struct BaelVideoFrame {
	double pts;
	int width;
	int height;
	BaelVideoPixelFormat format;
	int colorSpace;
	int colorRange;
	int planeCount;
	uint8_t* planes[3];
	size_t planeSizes[3];
	int strides[3];
	int planeWidths[3];
	int planeHeights[3];
	void* owner;
	void* pooledBuffer;
} BaelVideoFrame;

typedef struct BaelVideoAudioChunk {
	double pts;
	int frames;
	int channels;
	int sampleRate;
	uint8_t* bytes;
	size_t byteSize;
} BaelVideoAudioChunk;

typedef struct BaelVideoInfo {
	char* path;
	double duration;
	int width;
	int height;
	double fps;
	char* videoCodec;
	char* audioCodec;
	bool hasAudio;
	int sampleRate;
	int channels;
} BaelVideoInfo;
