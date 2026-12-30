# Haxe API

Each [module](../modules/README.md) owns its Haxe bindings in `src/bael/`.
To use the checkout in another project, run `haxelib dev bael /path/to/bael`
and compile with `-lib bael`. This loads the module classpaths listed in
[`workspace.hxml`](../workspace.hxml).

## What it uses

- **MintaVM** as the target runtime and native foreign-function interface.
- **`bael.hdll`** for platform, window, display, input, cursor, clipboard,
  timing, and event functionality backed by SDL3.
- **Graphics modules** such as `opengl.bael`, `vulkan.bael`, `d3d11.bael`,
  and `d3d12.bael` for API-specific functionality.

## Layout

- `bael.Platform` initializes and shuts down the platform layer using a
  `bael.GraphicsDriver`. Use `bael.Window` to create windows and `bael.Event`
  with `bael.EventType` to handle events.
- `bael.window`, `bael.input`, `bael.display`, `bael.cursor`, and
  `bael.system` expose related types and functions.
- `bael.opengl` provides OpenGL context creation and GL types.
- `bael.vulkan` provides Vulkan runtime and surface setup, a public
  `bael.vulkan.Context`, and types grouped by Vulkan subsystem.
- `bael.d3d11` and `bael.d3d12` provide the Windows Direct3D APIs.
- `bael.webgpu` provides typed WebGPU externs and device setup for JavaScript
  targets in supported browsers.
- `bael.fsr` and `bael.dlss` expose the optional
  upscalers and share descriptors under `bael.postprocess`.
- `internal` packages contain low-level native declarations.

See the [repository README](../README.md) for usage examples and build instructions.

## Window icons

`Window.setIcon(surface)` accepts surfaces with alternate images. Use
`Surface.addAlternateImage(image)` to attach a copied image; the caller can free
the source image afterward.

`Surface.fromICO(bytes)` decodes ICO bitmap and PNG frames using `format` and
returns an owned surface containing every resolution. Free it after calling
`Window.setIcon(surface)`. `Window.setIconICO(bytes)` and `Window.setIconFile(path)`
load ICO data and release the temporary surfaces. The file method expects ICO.

With Nipa on MintaVM/Bael, `hxd.Window` exposes `setIconICO(bytes)` and
`setIconFile(path)`. `-D windowIcon=path/to/icon.ico` embeds the ICO at compile
time and applies it when the default window is created.

## Background windows

Set `background: true` in `Window.create()` options to show a window without
activating it. This also applies when a hidden window is shown later. Windows
maximization and restoration preserve the foreground window. Explicit `raise()`
still activates the window.

## D3D12 pipeline blobs

`bael.d3d12.pipeline.Pipeline.PipelineState.getCachedBlob()` returns an owned
`haxe.io.Bytes` copy of the driver cache, or `null` when unavailable. Set
`cachedPSO.cachedBlob` and `cachedPSO.cachedBlobSizeInBytes` on a pipeline
descriptor to reuse it. Blobs are specific to the GPU and driver version.
