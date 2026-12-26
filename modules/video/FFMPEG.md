# Static video SDK

Bael uses a pinned LGPL FFmpeg 9.1 build. The optional AV1 codec also uses
the BSD-licensed dav1d 1.5.5 software decoder. The SDK is statically linked
into `video.bael`. Games do not need separate codec binaries.

Choose the decoder set with the comma-separated CMake option `BAEL_VIDEO_CODECS`.
The default is `h264,aac`. At least one video codec is required.

| Video codecs | Audio codecs |
| --- | --- |
| `h264`, `vp8`, `vp9`, `av1` | `aac`, `opus`, `vorbis` |

For example:

```sh
python tools/build.py --modules video
python tools/build.py --modules video -- -DBAEL_VIDEO_CODECS=h264,aac,vp9,opus
python tools/build.py --modules video -- -DBAEL_VIDEO_CODECS=h264,aac,vp8,vp9,av1,opus,vorbis
```

The first build uses MP4/MOV. The second adds WebM/Matroska and the third
enables every supported codec. The build enables the MP4/MOV demuxer for
H.264, VP9, AV1, AAC or Opus, and the Matroska/WebM demuxer for VP8, VP9,
AV1, Opus or Vorbis. Only selected decoders, corresponding parsers and
dependencies, resampling, scaling and local file access are enabled.
Encoding, network protocols, filters, GPL and nonfree components are disabled. SIMD remains enabled. Windows
x64 uses the system Direct3D video acceleration APIs; Linux enables VAAPI
when the libva and libva-drm development packages are present, otherwise
uses software decoding. The macOS profile selects VideoToolbox. Hardware
requests still allow software fallback. CUDA/NVDEC is not included in this
minimal profile. Browser playback uses the browser's own decoders.

## Build and cache

Set up the usual Bael toolchain, including GNU make, pkg-config and NASM
on x86-64. Python Meson and Ninja are needed only when building the optional
dav1d AV1 decoder. To install them:

```sh
python -m pip install meson==1.13.1 ninja
```

On Windows use Visual Studio x64 and MSYS2 with the packages `make`, `pkgconf`
and `mingw-w64-ucrt-x86_64-nasm`. The builder initializes the selected Visual
Studio toolchain. Set the environment variable `BAEL_MSYS2_ROOT` if MSYS2 is
not installed in `C:/msys64`. Linux and macOS use native toolchains.

The SDK cache resides under `build/deps/video/<key>`. The key includes the
pinned source and build recipe, normalized codec selection, target
architecture, compiler identity and version, target SDK and detected VAAPI
configuration. Ordering, whitespace and duplicate codec names do not change
the key. CMake copies the cached
SDK into each build profile, so cleaning or switching between Debug and Release
cannot delete the shared cache. Only a missing or changed key builds the codecs. Source archives are reused
from other cached selections when available. Switching back to an existing
selection relinks the cached SDK without recompiling it. CMake retains the
last selection in its build profile; pass `-DBAEL_VIDEO_CODECS=h264,aac`
to restore the default.
Set `-DBAEL_FFMPEG_CACHE_DIR=/path/to/cache` to reuse completed SDKs between Bael
checkouts, or to preserve them when deleting the entire build directory. Use a
cache path without spaces for out-of-tree FFmpeg builds. CMake prints the selected cache path. CI restores and saves that
exact key; normal Bael source edits do not invalidate it.

## Redistributing video

FFmpeg is licensed under GNU LGPL version 2.1 or later. Release archives must
retain the FFmpeg notices (and dav1d notices when AV1 is selected) and provide
the complete corresponding sources and a way to rebuild and relink the module
with a modified FFmpeg.
The source archive is intentionally separate from the game's runtime files.

From the same configured build used to generate the binary, export the
corresponding source packages and build information:

```sh
cmake --install build/launcher/linux-release-audio-video --config Release \
  --component video_sources --prefix build/video-source-package
```

This includes the exact FFmpeg source archive (and dav1d only when AV1 is
selected), source hashes, codec selection, configuration, licenses, build
recipe and the Bael video native sources.
Provide the matching Bael checkout and MintaVM build instructions alongside
that package. To rebuild with modified FFmpeg, update the source archive and its hash in the build recipe. Place the modified
archive with its original filename and top-level source directory in the
`sources/` folder of the new cache key printed by CMake. Run the same Bael video
build, replacing
`video.bael` with the resulting module. Do not restrict that replacement.
CI uploads the video runtime and corresponding sources as separate artifacts.

See https://ffmpeg.org/legal.html and https://www.gnu.org/licenses/old-licenses/lgpl-2.1.html
for distribution requirements.
