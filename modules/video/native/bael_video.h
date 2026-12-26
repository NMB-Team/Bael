#pragma once

#define HL_NAME(n) bael_video_impl_##n

#include <hl.h>

const char* bael_video_get_distribution(void);
bool bael_video_is_ffmpeg_static(void);
const char* bael_video_get_ffmpeg_version(void);
const char* bael_video_get_ffmpeg_configuration(void);
const char* bael_video_get_ffmpeg_license(void);

#define _DECODER _ABSTRACT(bael_video_decoder)
#define _FRAME _ABSTRACT(bael_video_frame)
#define _AUDIO_CHUNK _ABSTRACT(bael_video_audio_chunk)
