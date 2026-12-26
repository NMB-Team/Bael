# Video

`bael.video.VideoPlayer` provides playback without owning a window, renderer,
or second audio device. Native playback uses FFmpeg for decoding and a bounded
PCM stream in Bael's audio mixer. The browser uses its media element and
connects audio to Bael's WebAudio context.

```haxe
import bael.video.VideoPlayer;

var player = new VideoPlayer({threadedDecode: true});
player.onFrame = frame -> uploadFrame(frame);
player.onError = message -> trace(message);
player.open("intro.mp4");
```

Call `player.update(dt)` with elapsed seconds each frame. Native frame bytes
are borrowed during `onFrame`; upload or copy them before returning. Frames
include their pixel format, plane strides and available color metadata.
Browser renderers may upload `player.element` directly when
`player.frameVersion` changes instead of requesting a CPU frame callback.

Use `openBytes` for in-memory media or `openReader` for a seekable resource.
The reader receives a destination buffer, absolute source offset and requested
byte count; return the number of bytes read. Native workers can call the reader
off the main thread. The caller owns the resource and must keep it open until
the player closes.

Playback supports pause, seek, loop, volume and `audio: false`. Use
`getInfo()` and `getStats()` to inspect native decoding and timing.
Native hardware decoding is optional, with software fallback by default.
The static decoder supports a configurable codec selection. Native builds
default to MP4 with H.264 and AAC. Select VP8, VP9, AV1, Opus or Vorbis as
needed when building the module; the demuxers and native decoder dependencies
are selected automatically. An unsupported video codec reports an error;
an audio track without a selected decoder is ignored.
Browser codec availability and decoder selection depend on the browser.

Build native video with `python tools/build.py --modules video` and include
the resulting modules with the application. FFmpeg and the optional dav1d decoder are linked into
`video.bael`; there are no separate codec binaries to ship. See the
[FFmpeg build and distribution notes](FFMPEG.md) for prerequisites and source
redistribution instructions.
