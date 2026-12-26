# WebGPU

The optional WebGPU module supplies a low-level graphics and compute API without
depending on Nipa or changing MintaVM. Native builds use the pinned wgpu-native
v29.0.1.1 SDK, and browser builds call WebGPU directly through typed Haxe
bindings. No Ash runtime, WebAssembly host, or secondary VM is required.

Build the native module with `python tools/build.py --modules webgpu --no-open`.
Install `webgpu.bael` and the matching wgpu-native runtime beside `bael.hdll`.
The SDK archive is cached by CMake and checked against a per-platform SHA-256.
`BAEL_WGPU_ROOT` can select an extracted SDK of the same version.

On native, `bael.webgpu.NativeGpuApi.Device.open(window)` accepts a Bael window;
pass no window for a headless device. Explicitly dispose GPU resources and the
device before destroying its presentation window. The device can render into
textures without a window. On JS, `bael.webgpu.BrowserDevice.request(canvas)`
requests the adapter and configures a native browser canvas context.

The current native binding implements the subset of common WebGPU operations
used by the Nipa backend: resources, layouts, graphics and compute pipelines,
command recording, copies, submission and readback. The browser extern API
also exposes additional browser operations. Device validation errors must be
handled rather than silently switching between graphics APIs.

The browser declarations originate from the Heaps WebGPU prototype (MIT;
see LICENSE.heaps). The native implementation uses wgpu-native, distributed
under MIT/Apache-2.0; the upstream notices are included in the module package.
