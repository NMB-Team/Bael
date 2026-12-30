<div align=center>

<img src=".github/img/bael-logo.svg" width=300 />

# BAEL
#### Low-level platform, graphics, audio and video API for MintaVM and web applications.

BAEL provides windows, displays, fullscreen state, input, cursors, clipboard,
drag-and-drop and native event delivery through `SDL3`.

Independent [audio playback](modules/audio/README.md) uses miniaudio on MintaVM and WebAudio in browsers. [Video playback](modules/video/README.md) uses the same audio mixer and provides decoded frames without requiring a graphics backend.

GPU rendering is provided separately by the `OpenGL`, `Vulkan`, `Direct3D 11` and `Direct3D 12` native backends. The [WebGPU API](modules/graphics/webgpu/README.md) is available in supported web browsers.

</div>

> [!NOTE]
> Darwin/macOS builds and tests are temporarily disabled in the GitHub Actions workflow. macOS release artifacts are temporarily unavailable.

## Haxe API

Each module keeps its Haxe bindings in `src/bael/` beside its platform-specific code,
tests, and CMake configuration when applicable. See the [module layout](modules/README.md).

A window does not require a graphics backend. Use `GraphicsDriver.None` when
BAEL is only needed for platform, window and input functionality:

```haxe
import bael.GraphicsDriver;
import bael.Platform;
import bael.Window;
import bael.Event;
import bael.EventType;

Platform.init(GraphicsDriver.None);

final window = Window.create({
	title: "BAEL",
	width: 1280,
	height: 720,
	resizable: true
});

final event = new Event();
var running = true;

while (running) {
	while (Platform.pollEvent(event)) {
		switch (event.type) {
			case EventType.Quit:
				running = false;

			default:
		}
	}
}

window.destroy();
Platform.quit();
```

Window aspect ratio limits are optional. Call these methods on the main thread.

```haxe
window.lockAspectRatio();             // use the current logical client size
window.lockAspectRatio(16 / 9);       // lock to a specific ratio
window.setAspectRatio(4 / 3, 16 / 9); // allow a range
window.unlockAspectRatio();          // equivalent to setAspectRatio(0, 0)
```

Each method returns whether the request succeeded. Zero leaves the corresponding
bound open. SDL applies the limits to windowed client dimensions when supported
by the window system. Fullscreen and maximized windows can defer the size change
until restoration. The window system and size limits can affect the final size.

`Platform.addEventWatchListener(listener)` receives every supported event directly
on its SDL producer thread. Use `removeEventWatchListener(listener)` to unsubscribe.
Listeners may run outside the main thread and should synchronize shared state.
`pollEvent()` and `processEvents()` consume independent queued copies on the SDL main
thread. Keep polling to pump OS events and drain the queue even when using listeners.
Polling delivers raw events by default. Call `Platform.setMouseMotionCoalescing(true)`
after initialization to merge consecutive pending motions for the same window, mouse
and button state. Event Watch continues to receive every supported event.
Call `Platform.quit()` on the SDL main thread after Event Watch callbacks and
native event producers have returned.
In Nipa, `hxd.Window.addEventWatchListener()` exposes native BAEL events for
that window, while existing event targets retain synchronous delivery.

`Platform`, `Window`, `Event`, `EventType`, and `GraphicsDriver` are in
`bael`. Related types live in `bael.window`, `bael.input`, `bael.display`,
`bael.cursor`, and `bael.system`.

Graphics backends own their context and device setup.

For example, an OpenGL window uses `WindowFlags.SDL_WINDOW_OPENGL` and

```haxe
bael.opengl.OpenGL.create(window)
```

OpenGL rendering operations are public modules under
`bael.opengl`: `command.Commands`, `device.Capabilities`,
`format.Formats`, `pipeline.State`, `query.Queries`, `render.Framebuffers`,
`resource.Buffers`, `resource.Textures`, `shader.Shaders`, and `vertex.VertexArrays`.
Resource handles and related constants live in their owning modules;
`internal.OpenGLBindings` handles context setup and lifecycle only.

D3D12 concepts live under
`bael.d3d12.command`, `descriptor`, `pipeline`, `query`, `resource`, and `shader`.

D3D11 uses matching `command`, `descriptor`, `pipeline`, `resource`, and `shader`
packages under `bael.d3d11`. Shader compilation lives in
`shader.ShaderCompiler`; rendering commands live in `command.Commands`.

Vulkan follows the equivalent package structure.

The native build produces:

```text
bael.hdll   - Core platform, window, input and system module
audio.bael  - Optional native audio module (no window or graphics backend required)
video.bael  - Optional video decoder with a statically linked codec subset
opengl.bael - OpenGL graphics driver
vulkan.bael - Vulkan graphics driver
d3d11.bael  - Direct3D 11 graphics driver (Windows)
d3d12.bael  - Direct3D 12 graphics driver (Windows x64)
dlss.bael   - Optional DLSS integration for D3D12 (Windows x64)
fsr.bael    - Optional statically linked FSR upscaler for D3D12 (Windows x64)
```

##### `bael.hdll` is always required.

Graphics modules are only required when the application selects a graphics
backend. Native audio applications also require `audio.bael`, but do not need to
initialize Platform or select a graphics backend. Native video additionally requires
`video.bael` (the decoder libraries are linked into that module). A platform-only application initialized with `GraphicsDriver.None`
only requires `bael.hdll`.

MintaVM loads only `bael.hdll`. BAEL loads backend modules itself and
resolves their MintaVM primitives through the modules' existing `hlp_*`
exports, so no custom MintaVM runtime support is required.

HLC builds link only against `bael.hdll` (or `bael.lib` on Windows).
The same module loader resolves backend calls lazily, so optional backends
do not become executable link dependencies.

### Graphics driver selection

`Platform.init()` initializes BAEL and selects a graphics backend. OpenGL is
preferred by default:

```haxe
Platform.init();
```

A different backend can be requested explicitly:

```haxe
Platform.init(GraphicsDriver.Vulkan);
```

Applications that only use BAEL for windows, input, displays and other
platform functionality can disable graphics backend selection entirely:

```haxe
Platform.init(GraphicsDriver.None);
```

In platform-only mode, no graphics driver module is required and `Platform.graphicsDriver` remains `GraphicsDriver.None`.

When graphics are enabled, BAEL attempts to select the requested backend and may fall back to another supported backend. The selected backend is exposed as `Platform.graphicsDriver`.

Applications that support only a specific set of renderers can provide that
set as the second argument:

```haxe
Platform.init(GraphicsDriver.OpenGL, [GraphicsDriver.OpenGL]);
```

Graphics-enabled initialization fails with
No BAEL graphics driver was found when no supported graphics module can be
loaded.

`DLSS.isAvailable()` is true only when D3D12 is selected and
`dlss.bael` loads successfully.

Windows build and install directories also contain the dynamically linked
runtime DLLs beside the modules:

Contains and using only by **Direct3D 12**

```text
dxcompiler.dll
dxil.dll
```

## Haxe development

The checkout supports Haxe 4.3.7 and Haxe 5. From the checkout, install the
Haxe dependency and check all library packages.

```sh
haxelib install format
haxe display.hxml
```

The examples, editor configuration, and local Haxelib setup share the module
classpaths in [`workspace.hxml`](workspace.hxml). It targets MintaVM 1.15 so Haxe 4.3.7
exposes `hl.CArray`. When compiling an external project with Haxe 4.3.7, pass
`-D hl-ver=1.15.0` alongside `-lib bael`.
To use the live checkout from another project, run
`haxelib dev bael /path/to/bael` and keep `-lib bael` in your application.

Use the matching native binaries from the same revision when running MintaVM.
GitHub Releases provide platform-specific native archives with the required
runtime files and licenses, alongside manifests for the MintaVM updater.
See the [Haxe API guide](docs/HAXE_API.md).

## Examples

Small self-contained examples are available in [`examples/`](examples/).

#### Window

[`examples/window`](examples/window/) demonstrates the platform layer without
a graphics backend:

It uses:

```haxe
Platform.init(GraphicsDriver.None);
```

and only requires `bael.hdll`.

Build and run:

```sh
cd examples/window
haxe build-window.hxml
minta exwindow.hl
```

#### OpenGL

[examples/gl](examples/gl) demonstrates BAEL's OpenGL integration with a
small interactive shader demo:

Build and run:

```sh
cd examples/gl
haxe build-gl.hxml
minta exgl.hl
```

The OpenGL example requires both `bael.hdll` and `opengl.bael`.

See [examples/README.md](examples/README.md) for more details

The [native module layout](modules/README.md) describes where each backend
and its native tests live.

## Quick build

On Windows run `build.bat`; on Linux and macOS run `bash build.sh` (Python 3 required).
The launcher configures, builds, packages the binaries, and opens their folder.
Later runs reuse the same build directory and compile only changed sources.
The default is Release; use `--config Debug` for a separate debug build.
macOS automatically selects the native Intel or Apple Silicon Xcode preset.
Use `--preset windows-mingw-release` for MinGW, or another configure preset
for a specific target. `--jobs N` sets the build parallelism.
GitHub Actions uses the same launcher with `--no-open`.

MintaVM must already be built. Its source checkout defaults to the sibling
`../minta`, or `BAEL_MINTA_ROOT`. Override paths with
`--minta-root /path/to/minta` and, if needed,
`--minta-library /path/to/libminta.lib` (or `libminta.so` on Linux).
The existing standalone build prerequisites still apply.
Pass additional CMake options after `--`, for example `-- -DBAEL_BUILD_DLSS=OFF`.
Use `--no-open` for a terminal or CI run. On headless Linux the output path is printed.
Binaries are collected in `build/bin/<platform>-<configuration>`.

### Native allocator

The `BAEL_ALLOCATOR` CMake option selects the allocator for Bael-owned native
audio buffers, OpenGL context/readbacks, and Vulkan CPU-side data. It defaults
to `auto` (mimalloc 3.7.3 on 64-bit x86/ARM desktop targets, system allocator
on Windows legacy and other targets). Use `-DBAEL_ALLOCATOR=system` to compare
the system allocator or `-DBAEL_ALLOCATOR=mimalloc` to explicitly select
mimalloc on a supported platform. Explicit Windows 7 mimalloc is experimental.
No global malloc or C++ new/delete override is used. GPU, SDL, and third-party
allocation ownership is unchanged.

### Windows 7 SP1 x64 (legacy)

The separate Windows 7 profile supports platform, OpenGL, Direct3D 11 and miniaudio. Successful legacy CI builds publish `bael-windows-legacy-x64.zip` in the [latest release](https://github.com/NMB-Team/Bael/releases/tag/latest). Use a matching MintaVM legacy installation and check the recorded source revisions in `BUILD-INFO.txt`. Windowing and input, native sound, and Nipa's 2D and 3D samples have been tested on a physical Windows 7 SP1 x64 machine. Graphics features still depend on the installed GPU driver.

Build on a supported Windows development host with Ninja and the MSVC v143 14.44 x64 toolset installed, as described in the [MintaVM legacy build instructions](https://github.com/NMB-Team/MintaVM#windows-7-sp1-x64-legacy). Build MintaVM first and pass its matching legacy import library:

```bat
python tools/build.py --preset windows-legacy-x64-release --minta-root C:/path/to/MintaVM --minta-library C:/path/to/MintaVM/build/bin/windows-legacy-x64-release/libminta.lib --test all --no-open
```

Run the command from a normal Command Prompt. The launcher discovers Visual Studio with `vswhere`, activates its MSVC 14.44 x64 environment, resolves CMake and Ninja, and refreshes an incompatible legacy configure cache automatically. The result is installed in `build/bin/windows-legacy-x64-release`. Copy the contents to the separate MintaVM legacy installation, preserving the native modules and license files. Install the matching v143 x64 runtime redistributable, Windows 7 Platform Update and graphics/audio drivers on the target machine. Direct3D 11 also requires `D3DCompiler_47.dll`.

The profile excludes Vulkan, Direct3D 12, video, Steam Audio and optional upscaling/crash diagnostic modules. SDL3 is unchanged. The ordinary Windows presets and release channel are unaffected. Do not use the standard Bael updater for this installation.

### Build and test selected modules

```sh
python tools/build.py --modules platform
python tools/build.py --modules audio
python tools/build.py --modules video
python tools/build.py --test audio --no-open
python tools/build.py --modules opengl
python tools/build.py --modules opengl,vulkan,fsr
python tools/build.py --test opengl --no-open
python tools/build.py --test all --no-open
```

Every native build includes `bael.hdll`. Use `platform` for a build with only
that binary. Add `audio`, `video`, `opengl`, `vulkan`, `d3d11`, `d3d12`, `fsr`, or `dlss` to
select optional binaries. Video is disabled by default; selecting it also enables audio. FSR uses an enabled D3D12 or Vulkan backend. DLSS
also supports D3D11. The launcher adds Vulkan when a selected postprocessor
needs a backend and the selection has none it supports.

CMake checks the target platform and SDK requirements. D3D11 requires Windows,
D3D12 and DLSS require Windows x64, and FSR also requires MSVC. Pass SDK paths
and optional settings after `--`. For example, select D3D11 with DLSS and
provide the Streamline SDK path using
`--modules d3d11,dlss -- -DBAEL_STREAMLINE_SDK_ROOT=/path/to/streamline`.

The video build defaults to H.264 and AAC for MP4 playback. Choose more
codecs with `--modules video -- -DBAEL_VIDEO_CODECS=h264,aac,vp9,opus`.
AV1 optionally builds the pinned dav1d software decoder. All selected codecs
are linked into one `video.bael`. Compiled static libraries are cached under
`build/deps/video`, keyed by the normalized codec selection and toolchain.
A clean Bael build does not rebuild the SDK. Set `BAEL_FFMPEG_CACHE_DIR`
to reuse the cache across checkouts.
See the [video setup and distribution notes](modules/video/FFMPEG.md).

Explicit selections append the resolved module set to the preset name in
both `build/launcher/` and `build/bin/`. Builds without a selection keep
their existing directories and CMake defaults. Reinstalling a profile
removes obsolete files from its previous CMake install.

`--test <module>` selects that module when used on its own and runs its CTest
label. Use `--test all` for all enabled tests or `--test integration` for
shared integration checks. The package check verifies installed native
binaries and SDK runtime files together. Optional allocator tests follow
`BAEL_BUILD_VMA` and `BAEL_BUILD_D3D12MA`.

## Standalone build

`BAEL_MINTA_ROOT` points to the MintaVM checkout. Public headers are read from
its `include/` directory.

```sh
cmake --preset "SEE CMakePresets.json" --fresh \
  -DBAEL_MINTA_ROOT=/path/to/minta \
  -DBAEL_MINTA_LIBRARY=/path/to/minta/compiled_dependencies/libminta.lib
cmake --build --preset "SEE CMakePresets.json"
```

Vulkan headers are fetched automatically. On Windows, a missing Vulkan SDK is
handled by generating the loader import library from pinned Khronos exports.
The graphics driver must provide the Vulkan runtime. On Linux, install the
Vulkan loader development library (`libvulkan-dev` or `vulkan-icd-loader`).

SDL3 is built statically by CMake. Set `BAEL_SDL3_SOURCE_DIR` to use a local
SDL3 source tree instead of the pinned fetched release.

DLSS support is disabled by default and is not required to build or install
BAEL. On Windows x64, set `BAEL_BUILD_DLSS=ON` and
`BAEL_STREAMLINE_SDK_ROOT` to build `dlss.bael`; the Streamline
runtime DLLs are required only for that opt-in module. See
[`bael.dlss`](modules/postprocess/dlss/README.md)
for build instructions, usage, and licensing.

FSR support is disabled by default. Set `BAEL_BUILD_FSR=ON` in a Windows
x64 MSVC build to compile the AMD FSR 3.1.5 upscaler and DX12 backend into
`fsr.bael`, without AMD runtime DLLs. See
[`bael.fsr`](modules/postprocess/fsr/README.md)
for source overrides and usage.

CMake locates DXC in the Vulkan SDK or MintaVM's `include/dx` distribution.
When missing, it downloads a pinned Microsoft DXC package with its import
library and runtime DLLs. Their locations can be overridden with
`BAEL_DXCOMPILER_RUNTIME_DLL` and `BAEL_DXIL_RUNTIME_DLL`.

Set `BAEL_BUILD_AFTERMATH=ON` to add NVIDIA Nsight Aftermath GPU crash
diagnostics to the D3D12 backend. Set `BAEL_AFTERMATH_SDK_ROOT` to the SDK
root, or define `NSIGHT_AFTERMATH_SDK`; CMake links the matching x64 or x86
import library and packages its runtime DLL beside `d3d12.bael`. The
include directory, library, and runtime DLL can be overridden with
`BAEL_AFTERMATH_INCLUDE_DIR`, `BAEL_AFTERMATH_LIBRARY`, and
`BAEL_AFTERMATH_RUNTIME_DLL`.

Enable `BAEL_BUILD_TESTS` for CTest when building directly with CMake.
