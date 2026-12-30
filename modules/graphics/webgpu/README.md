# WebGPU

The WebGPU module supplies a low-level browser graphics and compute API without
depending on Nipa. It calls WebGPU directly through typed Haxe externs, so no
native module or WebAssembly host is required.

Use `bael.webgpu.BrowserDevice.request(canvas)` to request the adapter and device
in a supported browser and secure context. Call `resize(width, height)` to
configure the canvas and `acquire()` to obtain the current presentation texture.
Dispose the device when finished.

The browser API provides resources, layouts, graphics and compute pipelines,
command recording, copies, submission and readback. Device validation errors must
be handled rather than silently switching between graphics APIs.

The browser declarations originate from the Heaps WebGPU prototype (MIT)
and the WebGPU API specification.
