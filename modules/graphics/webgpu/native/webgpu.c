#include "bael_native.h"
#include "native_window.h"
#include <stdio.h>
#if defined(_WIN32)
#undef _GUID
#include <windows.h>
#else
#include <time.h>
#endif
#include <webgpu/wgpu.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

typedef enum {
	WEBGPU_DEVICE,
	WEBGPU_BUFFER,
	WEBGPU_TEXTURE,
	WEBGPU_VIEW,
	WEBGPU_SAMPLER,
	WEBGPU_SHADER,
	WEBGPU_GROUP_LAYOUT,
	WEBGPU_PIPELINE_LAYOUT,
	WEBGPU_GROUP,
	WEBGPU_PIPELINE,
	WEBGPU_ENCODER,
	WEBGPU_PASS,
	WEBGPU_COMMAND,
	WEBGPU_COMPUTE,
	WEBGPU_COMPUTE_PASS
} webgpu_kind;
typedef struct {
	WGPUInstance instance;
	WGPUAdapter adapter;
	WGPUDevice device;
	WGPUQueue queue;
	WGPUSurface surface;
	WGPUTextureFormat format;
	WGPUTextureUsage surface_usage;
#if defined(__APPLE__)
	void* metal_view;
#endif
} webgpu_device;
typedef struct webgpu_handle {
	void (*finalize)(struct webgpu_handle*);
	webgpu_kind kind;
	void* value;
} webgpu_handle;

#define THANDLE _ABSTRACT(bael_webgpu_handle)
#define TWIN _ABSTRACT(bael_window)

static void release_handle(webgpu_handle* h) {
	if (!h || !h->value)
		return;
	void* v = h->value;
	h->value = NULL;

	switch (h->kind) {
		case WEBGPU_DEVICE:
			{
				webgpu_device* d = v;

				if (d->surface)
					wgpuSurfaceUnconfigure(d->surface);

				if (d->device)
					wgpuDeviceDestroy(d->device);

				if (d->queue)
					wgpuQueueRelease(d->queue);

				if (d->device)
					wgpuDeviceRelease(d->device);

				if (d->surface)
					wgpuSurfaceRelease(d->surface);

				if (d->adapter)
					wgpuAdapterRelease(d->adapter);

				if (d->instance)
					wgpuInstanceRelease(d->instance);
#if defined(__APPLE__)
				if (d->metal_view)
					bael_metal_destroy_view(d->metal_view);
#endif
				free(d);
				break;
			}
		case WEBGPU_BUFFER:
			wgpuBufferRelease(v);
			break;
		case WEBGPU_TEXTURE:
			wgpuTextureRelease(v);
			break;
		case WEBGPU_VIEW:
			wgpuTextureViewRelease(v);
			break;
		case WEBGPU_SAMPLER:
			wgpuSamplerRelease(v);
			break;
		case WEBGPU_SHADER:
			wgpuShaderModuleRelease(v);
			break;
		case WEBGPU_GROUP_LAYOUT:
			wgpuBindGroupLayoutRelease(v);
			break;
		case WEBGPU_PIPELINE_LAYOUT:
			wgpuPipelineLayoutRelease(v);
			break;
		case WEBGPU_GROUP:
			wgpuBindGroupRelease(v);
			break;
		case WEBGPU_PIPELINE:
			wgpuRenderPipelineRelease(v);
			break;
		case WEBGPU_ENCODER:
			wgpuCommandEncoderRelease(v);
			break;
		case WEBGPU_PASS:
			wgpuRenderPassEncoderRelease(v);
			break;
		case WEBGPU_COMMAND:
			wgpuCommandBufferRelease(v);
			break;
		case WEBGPU_COMPUTE:
			wgpuComputePipelineRelease(v);
			break;
		case WEBGPU_COMPUTE_PASS:
			wgpuComputePassEncoderRelease(v);
			break;
	}
}

static webgpu_handle* wrap(webgpu_kind kind, void* v) {
	if (!v)
		hl_error("WebGPU object creation failed");
	webgpu_handle* h = hl_gc_alloc_finalizer(sizeof(*h));
	h->finalize = release_handle;
	h->kind = kind;
	h->value = v;

	return h;
}

static void* get(webgpu_handle* h, webgpu_kind kind) {
	if (!h || !h->value || h->kind != kind)
		hl_error("Invalid or disposed WebGPU handle");

	return h->value;
}

static webgpu_device* device(webgpu_handle* h) {
	return get(h, WEBGPU_DEVICE);
}

static void adapter_callback(WGPURequestAdapterStatus status, WGPUAdapter adapter, WGPUStringView message, void* data, void* unused) {
	WGPUAdapter* result = data;

	if (status != WGPURequestAdapterStatus_Success)
		fprintf(stderr, "WebGPU adapter: %.*s\n", (int)message.length, message.data);
	*result = adapter ? adapter : (WGPUAdapter)(uintptr_t)1;
}
static void device_callback(WGPURequestDeviceStatus status, WGPUDevice dev, WGPUStringView message, void* data, void* unused) {
	WGPUDevice* result = data;

	if (status != WGPURequestDeviceStatus_Success)
		fprintf(stderr, "WebGPU device: %.*s\n", (int)message.length, message.data);
	*result = dev ? dev : (WGPUDevice)(uintptr_t)1;
}
static void gpu_error(WGPUDevice const* dev, WGPUErrorType type, WGPUStringView message, void* a, void* b) {
	fprintf(stderr, "WebGPU: %.*s\n", (int)message.length, message.data);
}
static void wait_event(void) {
#if defined(_WIN32)
	Sleep(1);
#else
	struct timespec delay = { 0, 1000000 };
	nanosleep(&delay, NULL);
#endif
}
static WGPUSurface create_surface(webgpu_device* d, void* window) {
	WGPUSurfaceDescriptor desc = WGPU_SURFACE_DESCRIPTOR_INIT;
	bael_native_window info;

	if (!bael_get_native_window(window, &info))
		return NULL;

	switch (info.type) {
		case BAEL_NATIVE_WIN32:
			{
				WGPUSurfaceSourceWindowsHWND source = WGPU_SURFACE_SOURCE_WINDOWS_HWND_INIT;
				source.hwnd = info.win32.window;
				source.hinstance = info.win32.instance;
				desc.nextInChain = &source.chain;

				return wgpuInstanceCreateSurface(d->instance, &desc);
			}
#if defined(__APPLE__)
		case BAEL_NATIVE_COCOA:
			{
				void* layer = NULL;

				if (!bael_metal_create_view(window, &d->metal_view, &layer))
					return NULL;
				WGPUSurfaceSourceMetalLayer source = WGPU_SURFACE_SOURCE_METAL_LAYER_INIT;
				source.layer = layer;
				desc.nextInChain = &source.chain;

				return wgpuInstanceCreateSurface(d->instance, &desc);
			}
#endif
		case BAEL_NATIVE_X11:
			{
				WGPUSurfaceSourceXlibWindow source = WGPU_SURFACE_SOURCE_XLIB_WINDOW_INIT;
				source.display = info.x11.display;
				source.window = info.x11.window;
				desc.nextInChain = &source.chain;

				return wgpuInstanceCreateSurface(d->instance, &desc);
			}
		case BAEL_NATIVE_WAYLAND:
			{
				WGPUSurfaceSourceWaylandSurface source = WGPU_SURFACE_SOURCE_WAYLAND_SURFACE_INIT;
				source.display = info.wayland.display;
				source.surface = info.wayland.surface;
				desc.nextInChain = &source.chain;

				return wgpuInstanceCreateSurface(d->instance, &desc);
			}
		default:
			return NULL;
	}
}

typedef struct {
	WGPUPopErrorScopeStatus status;
	WGPUErrorType type;
} webgpu_error_scope;
static void scope_callback(WGPUPopErrorScopeStatus status, WGPUErrorType type, WGPUStringView message, void* data, void* unused) {
	webgpu_error_scope* scope = data;
	scope->type = type;

	if (type != WGPUErrorType_NoError)
		fprintf(stderr, "WebGPU validation: %.*s\n", (int)message.length, message.data);
	scope->status = status;
}
static webgpu_handle* checked(webgpu_device* d, webgpu_kind kind, void* value) {
	webgpu_error_scope result = { 0 };
	WGPUPopErrorScopeCallbackInfo cb = WGPU_POP_ERROR_SCOPE_CALLBACK_INFO_INIT;
	cb.mode = WGPUCallbackMode_AllowProcessEvents;
	cb.callback = scope_callback;
	cb.userdata1 = &result;
	wgpuDevicePopErrorScope(d->device, cb);

	while (!result.status) {
		wgpuInstanceProcessEvents(d->instance);
		wgpuDevicePoll(d->device, false, NULL);
	}

	webgpu_handle* h = wrap(kind, value);

	if (result.status != WGPUPopErrorScopeStatus_Success || result.type != WGPUErrorType_NoError) {
		release_handle(h);
		hl_error("WebGPU validation failed; see shader or descriptor diagnostics");
	}

	return h;
}

HL_PRIM webgpu_handle* HL_NAME(open)(void* window, bool software) {
	webgpu_device* d = calloc(1, sizeof(*d));

	if (!d)
		hl_error("WebGPU device allocation failed");
	webgpu_handle* h = wrap(WEBGPU_DEVICE, d);
	d->instance = wgpuCreateInstance(NULL);

	if (!d->instance) {
		release_handle(h);
		hl_error("WebGPU instance unavailable");
	}

	if (window) {
		d->surface = create_surface(d, window);

		if (!d->surface) {
			release_handle(h);
			hl_error("WebGPU surface unavailable");
		}
	}

	WGPURequestAdapterOptions opts = WGPU_REQUEST_ADAPTER_OPTIONS_INIT;
	opts.powerPreference = WGPUPowerPreference_HighPerformance;
	opts.forceFallbackAdapter = software;
	opts.compatibleSurface = d->surface;
	WGPURequestAdapterCallbackInfo acb = WGPU_REQUEST_ADAPTER_CALLBACK_INFO_INIT;
	acb.mode = WGPUCallbackMode_AllowProcessEvents;
	acb.callback = adapter_callback;
	acb.userdata1 = &d->adapter;
	wgpuInstanceRequestAdapter(d->instance, &opts, acb);

	while (!d->adapter) {
		wgpuInstanceProcessEvents(d->instance);
		wait_event();
	}

	if (d->adapter == (WGPUAdapter)(uintptr_t)1) {
		d->adapter = NULL;
		release_handle(h);
		hl_error("WebGPU adapter unavailable");
	}

	WGPUDeviceDescriptor dd = WGPU_DEVICE_DESCRIPTOR_INIT;
	dd.uncapturedErrorCallbackInfo.callback = gpu_error;
	WGPUFeatureName features[3];
	size_t count = 0;

	if (wgpuAdapterHasFeature(d->adapter, WGPUFeatureName_TextureCompressionBC))
		features[count++] = WGPUFeatureName_TextureCompressionBC;

	if (wgpuAdapterHasFeature(d->adapter, WGPUFeatureName_Float32Filterable))
		features[count++] = WGPUFeatureName_Float32Filterable;

	if (wgpuAdapterHasFeature(d->adapter, WGPUFeatureName_Float32Blendable))
		features[count++] = WGPUFeatureName_Float32Blendable;
	dd.requiredFeatureCount = count;
	dd.requiredFeatures = features;
	WGPURequestDeviceCallbackInfo dcb = WGPU_REQUEST_DEVICE_CALLBACK_INFO_INIT;
	dcb.mode = WGPUCallbackMode_AllowProcessEvents;
	dcb.callback = device_callback;
	dcb.userdata1 = &d->device;
	wgpuAdapterRequestDevice(d->adapter, &dd, dcb);

	while (!d->device) {
		wgpuInstanceProcessEvents(d->instance);
		wait_event();
	}

	if (d->device == (WGPUDevice)(uintptr_t)1) {
		d->device = NULL;
		release_handle(h);
		hl_error("WebGPU device unavailable");
	}

	d->queue = wgpuDeviceGetQueue(d->device);
	d->format = WGPUTextureFormat_RGBA8Unorm;

	if (d->surface) {
		WGPUSurfaceCapabilities caps = WGPU_SURFACE_CAPABILITIES_INIT;

		if (wgpuSurfaceGetCapabilities(d->surface, d->adapter, &caps) != WGPUStatus_Success || !caps.formatCount) {
			release_handle(h);
			hl_error("WebGPU surface has no compatible formats");
		}

		d->surface_usage = WGPUTextureUsage_RenderAttachment | (caps.usages & WGPUTextureUsage_CopySrc);
		d->format = caps.formats[0];

		for (size_t i = 0; i < caps.formatCount; i++)
			if (caps.formats[i] == WGPUTextureFormat_BGRA8Unorm)
				d->format = caps.formats[i];
		wgpuSurfaceCapabilitiesFreeMembers(caps);
	}

	return h;
}
DEFINE_PRIM(THANDLE, open, TWIN _BOOL);
HL_PRIM void HL_NAME(close)(webgpu_handle* h) {
	release_handle(h);
}
DEFINE_PRIM(_VOID, close, THANDLE);
HL_PRIM int HL_NAME(format)(webgpu_handle* h) {
	return device(h)->format;
}
DEFINE_PRIM(_I32, format, THANDLE);
HL_PRIM int HL_NAME(alignment)(webgpu_handle* h) {
	WGPULimits v = WGPU_LIMITS_INIT;
	wgpuDeviceGetLimits(device(h)->device, &v);

	return v.minUniformBufferOffsetAlignment;
}
DEFINE_PRIM(_I32, alignment, THANDLE);
HL_PRIM bool HL_NAME(software)(webgpu_handle* h) {
	WGPUAdapterInfo a = WGPU_ADAPTER_INFO_INIT;
	wgpuAdapterGetInfo(device(h)->adapter, &a);
	bool r = a.adapterType == WGPUAdapterType_CPU;
	wgpuAdapterInfoFreeMembers(a);

	return r;
}
DEFINE_PRIM(_BOOL, software, THANDLE);
HL_PRIM void HL_NAME(configure)(webgpu_handle* h, int width, int height) {
	webgpu_device* d = device(h);

	if (!d->surface)
		return;
	WGPUSurfaceConfiguration cfg = WGPU_SURFACE_CONFIGURATION_INIT;
	cfg.device = d->device;
	cfg.width = width;
	cfg.height = height;
	cfg.format = d->format;
	cfg.usage = d->surface_usage;
	cfg.presentMode = WGPUPresentMode_Fifo;
	cfg.alphaMode = WGPUCompositeAlphaMode_Auto;
	wgpuSurfaceConfigure(d->surface, &cfg);
}
DEFINE_PRIM(_VOID, configure, THANDLE _I32 _I32);
HL_PRIM webgpu_handle* HL_NAME(acquire)(webgpu_handle* h) {
	webgpu_device* d = device(h);

	if (!d->surface)
		return NULL;
	WGPUSurfaceTexture t = WGPU_SURFACE_TEXTURE_INIT;
	wgpuSurfaceGetCurrentTexture(d->surface, &t);

	if (t.status != WGPUSurfaceGetCurrentTextureStatus_SuccessOptimal && t.status != WGPUSurfaceGetCurrentTextureStatus_SuccessSuboptimal) {
		if (t.texture)
			wgpuTextureRelease(t.texture);

		return NULL;
	}

	return wrap(WEBGPU_TEXTURE, t.texture);
}
DEFINE_PRIM(THANDLE, acquire, THANDLE);
HL_PRIM void HL_NAME(present)(webgpu_handle* h) {
	webgpu_device* d = device(h);

	if (d->surface)
		wgpuSurfacePresent(d->surface);
}
DEFINE_PRIM(_VOID, present, THANDLE);
HL_PRIM bool HL_NAME(poll)(webgpu_handle* h, bool wait) {
	return wgpuDevicePoll(device(h)->device, wait, NULL);
}
DEFINE_PRIM(_BOOL, poll, THANDLE _BOOL);

HL_PRIM webgpu_handle* HL_NAME(buffer)(webgpu_handle* h, int size, int usage, bool mapped) {
	WGPUBufferDescriptor d = WGPU_BUFFER_DESCRIPTOR_INIT;
	d.size = size;
	d.usage = usage;
	d.mappedAtCreation = mapped;

	return wrap(WEBGPU_BUFFER, wgpuDeviceCreateBuffer(device(h)->device, &d));
}
DEFINE_PRIM(THANDLE, buffer, THANDLE _I32 _I32 _BOOL);
HL_PRIM void HL_NAME(write_buffer)(webgpu_handle* h, webgpu_handle* b, int offset, vbyte* bytes, int size) {
	wgpuQueueWriteBuffer(device(h)->queue, get(b, WEBGPU_BUFFER), offset, bytes, size);
}
DEFINE_PRIM(_VOID, write_buffer, THANDLE THANDLE _I32 _BYTES _I32);
HL_PRIM void HL_NAME(mapped_write)(webgpu_handle* h, vbyte* bytes, int size) {
	void* p = wgpuBufferGetMappedRange(get(h, WEBGPU_BUFFER), 0, size);

	if (!p)
		hl_error("WebGPU buffer is not mapped");
	memcpy(p, bytes, size);
	wgpuBufferUnmap(get(h, WEBGPU_BUFFER));
}
DEFINE_PRIM(_VOID, mapped_write, THANDLE _BYTES _I32);
HL_PRIM webgpu_handle* HL_NAME(texture)(webgpu_handle* h, int format, int dim, int usage, int w, int he, int layers, int mips) {
	WGPUTextureDescriptor d = WGPU_TEXTURE_DESCRIPTOR_INIT;
	d.format = format;
	d.dimension = dim;
	d.usage = usage;
	d.size = (WGPUExtent3D){ w, he, layers };
	d.mipLevelCount = mips;

	return wrap(WEBGPU_TEXTURE, wgpuDeviceCreateTexture(device(h)->device, &d));
}
DEFINE_PRIM(THANDLE, texture, THANDLE _I32 _I32 _I32 _I32 _I32 _I32 _I32);
HL_PRIM webgpu_handle* HL_NAME(view)(webgpu_handle* h, int dim, int aspect, int mip, int mips, int layer, int layers) {
	WGPUTextureViewDescriptor d = WGPU_TEXTURE_VIEW_DESCRIPTOR_INIT;
	d.dimension = dim;
	d.aspect = aspect;
	d.baseMipLevel = mip;
	d.mipLevelCount = mips < 0 ? WGPU_MIP_LEVEL_COUNT_UNDEFINED : mips;
	d.baseArrayLayer = layer;
	d.arrayLayerCount = layers < 0 ? WGPU_ARRAY_LAYER_COUNT_UNDEFINED : layers;

	return wrap(WEBGPU_VIEW, wgpuTextureCreateView(get(h, WEBGPU_TEXTURE), &d));
}
DEFINE_PRIM(THANDLE, view, THANDLE _I32 _I32 _I32 _I32 _I32 _I32);
HL_PRIM void HL_NAME(write_texture)(webgpu_handle* h, webgpu_handle* t, vbyte* bytes, int size, int mip, int x, int y, int z, int row, int rows, int width, int height, int layers) {
	WGPUTexelCopyTextureInfo dst = WGPU_TEXEL_COPY_TEXTURE_INFO_INIT;
	dst.texture = get(t, WEBGPU_TEXTURE);
	dst.mipLevel = mip;
	dst.origin = (WGPUOrigin3D){ x, y, z };
	WGPUTexelCopyBufferLayout layout = WGPU_TEXEL_COPY_BUFFER_LAYOUT_INIT;
	layout.bytesPerRow = row;
	layout.rowsPerImage = rows;
	WGPUExtent3D extent = { width, height, layers };
	wgpuQueueWriteTexture(device(h)->queue, &dst, bytes, size, &layout, &extent);
}
DEFINE_PRIM(_VOID, write_texture, THANDLE THANDLE _BYTES _I32 _I32 _I32 _I32 _I32 _I32 _I32 _I32 _I32 _I32);
HL_PRIM webgpu_handle* HL_NAME(shader)(webgpu_handle* h, vbyte* code, int size) {
	WGPUShaderSourceWGSL src = WGPU_SHADER_SOURCE_WGSL_INIT;
	src.code = (WGPUStringView){ (char*)code, size };
	WGPUShaderModuleDescriptor d = WGPU_SHADER_MODULE_DESCRIPTOR_INIT;
	d.nextInChain = &src.chain;
	webgpu_device* dev = device(h);
	wgpuDevicePushErrorScope(dev->device, WGPUErrorFilter_Validation);

	return checked(dev, WEBGPU_SHADER, wgpuDeviceCreateShaderModule(dev->device, &d));
}
DEFINE_PRIM(THANDLE, shader, THANDLE _BYTES _I32);
HL_PRIM webgpu_handle* HL_NAME(sampler)(webgpu_handle* h, int u, int v, int w, int mag, int min, int mip, float lod) {
	WGPUSamplerDescriptor d = WGPU_SAMPLER_DESCRIPTOR_INIT;
	d.addressModeU = u;
	d.addressModeV = v;
	d.addressModeW = w;
	d.magFilter = mag;
	d.minFilter = min;
	d.mipmapFilter = mip;
	d.lodMinClamp = lod;

	return wrap(WEBGPU_SAMPLER, wgpuDeviceCreateSampler(device(h)->device, &d));
}
DEFINE_PRIM(THANDLE, sampler, THANDLE _I32 _I32 _I32 _I32 _I32 _I32 _F32);
HL_PRIM webgpu_handle* HL_NAME(group_layout)(webgpu_handle* h, varray* data) {
	int* v = hl_aptr(data, int);
	int count = data->size / 7;

	if (count > 64 || data->size % 7)
		hl_error("Invalid WebGPU layout");
	WGPUBindGroupLayoutEntry entries[64];

	for (int i = 0; i < count; i++, v += 7) {
		const WGPUBindGroupLayoutEntry entry = WGPU_BIND_GROUP_LAYOUT_ENTRY_INIT;
		entries[i] = entry;
		entries[i].binding = v[0];
		entries[i].visibility = v[1];

		if (v[2] == 0) {
			entries[i].buffer.type = v[3];
			entries[i].buffer.hasDynamicOffset = v[4];
			entries[i].buffer.minBindingSize = v[5];
		} else if (v[2] == 1) {
			entries[i].texture.sampleType = v[3];
			entries[i].texture.viewDimension = v[4];
		} else if (v[2] == 2) {
			entries[i].sampler.type = v[3];
		} else
			hl_error("Unsupported WebGPU layout entry");
	}

	WGPUBindGroupLayoutDescriptor d = WGPU_BIND_GROUP_LAYOUT_DESCRIPTOR_INIT;
	d.entryCount = count;
	d.entries = entries;
	webgpu_device* dev = device(h);
	wgpuDevicePushErrorScope(dev->device, WGPUErrorFilter_Validation);

	return checked(dev, WEBGPU_GROUP_LAYOUT, wgpuDeviceCreateBindGroupLayout(dev->device, &d));
}
DEFINE_PRIM(THANDLE, group_layout, THANDLE _ARR);
HL_PRIM webgpu_handle* HL_NAME(pipeline_layout)(webgpu_handle* h, varray* arr) {
	int n = arr->size;

	if (n > 8)
		hl_error("Invalid WebGPU pipeline layout");
	WGPUBindGroupLayout layouts[8];
	webgpu_handle** v = hl_aptr(arr, webgpu_handle*);

	for (int i = 0; i < n; i++)
		layouts[i] = get(v[i], WEBGPU_GROUP_LAYOUT);
	WGPUPipelineLayoutDescriptor d = WGPU_PIPELINE_LAYOUT_DESCRIPTOR_INIT;
	d.bindGroupLayoutCount = n;
	d.bindGroupLayouts = layouts;
	webgpu_device* dev = device(h);
	wgpuDevicePushErrorScope(dev->device, WGPUErrorFilter_Validation);

	return checked(dev, WEBGPU_PIPELINE_LAYOUT, wgpuDeviceCreatePipelineLayout(dev->device, &d));
}
DEFINE_PRIM(THANDLE, pipeline_layout, THANDLE _ARR);
HL_PRIM webgpu_handle* HL_NAME(group)(webgpu_handle* h, webgpu_handle* layout, varray* arr, varray* data) {
	int count = arr->size;

	if (count > 64 || data->size != count * 3)
		hl_error("Invalid WebGPU group");
	WGPUBindGroupEntry entries[64];
	webgpu_handle** r = hl_aptr(arr, webgpu_handle*);
	int* v = hl_aptr(data, int);

	for (int i = 0; i < count; i++, v += 3) {
		const WGPUBindGroupEntry entry = WGPU_BIND_GROUP_ENTRY_INIT;
		entries[i] = entry;
		entries[i].binding = v[0];

		if (r[i]->kind == WEBGPU_BUFFER) {
			entries[i].buffer = get(r[i], WEBGPU_BUFFER);
			entries[i].offset = v[1];
			entries[i].size = v[2] < 0 ? WGPU_WHOLE_SIZE : v[2];
		} else if (r[i]->kind == WEBGPU_VIEW)
			entries[i].textureView = get(r[i], WEBGPU_VIEW);
		else if (r[i]->kind == WEBGPU_SAMPLER)
			entries[i].sampler = get(r[i], WEBGPU_SAMPLER);
		else
			hl_error("Invalid WebGPU binding");
	}

	WGPUBindGroupDescriptor d = WGPU_BIND_GROUP_DESCRIPTOR_INIT;
	d.layout = get(layout, WEBGPU_GROUP_LAYOUT);
	d.entries = entries;
	d.entryCount = count;

	return wrap(WEBGPU_GROUP, wgpuDeviceCreateBindGroup(device(h)->device, &d));
}
DEFINE_PRIM(THANDLE, group, THANDLE THANDLE _ARR _ARR);
HL_PRIM webgpu_handle* HL_NAME(render_pipeline)(webgpu_handle* h, webgpu_handle* layout, webgpu_handle* vs, webgpu_handle* fs, varray* vertices, varray* colors, varray* settings, float slope) {
	int vn = vertices->size / 5, cn = colors->size / 8;

	if (vn > 32 || cn > 8 || vertices->size % 5 || colors->size % 8 || settings->size != 17)
		hl_error("Invalid WebGPU pipeline descriptor");
	WGPUVertexBufferLayout vb[8];
	WGPUVertexAttribute va[32];
	int* v = hl_aptr(vertices, int);
	int slots = 0;

	for (int i = 0; i < vn; i++, v += 5) {
		int slot = v[0];

		if (slot < 0 || slot >= 8 || slot > slots)
			hl_error("Invalid WebGPU vertex slot");
		const WGPUVertexAttribute attribute = WGPU_VERTEX_ATTRIBUTE_INIT;
		va[i] = attribute;
		va[i].shaderLocation = v[1];
		va[i].offset = v[2];
		va[i].format = v[3];

		if (slot == slots) {
			const WGPUVertexBufferLayout buffer = WGPU_VERTEX_BUFFER_LAYOUT_INIT;
			vb[slot] = buffer;
			vb[slot].arrayStride = v[4];
			vb[slot].stepMode = WGPUVertexStepMode_Vertex;
			vb[slot].attributes = &va[i];
			slots++;
		}

		vb[slot].attributeCount++;
	}

	WGPUColorTargetState ct[8];
	WGPUBlendState bl[8];
	v = hl_aptr(colors, int);

	for (int i = 0; i < cn; i++, v += 8) {
		const WGPUColorTargetState target = WGPU_COLOR_TARGET_STATE_INIT;
		ct[i] = target;
		ct[i].format = v[0];
		ct[i].writeMask = v[1];
		const WGPUBlendState blend = WGPU_BLEND_STATE_INIT;
		bl[i] = blend;
		bl[i].color = (WGPUBlendComponent){ v[2], v[3], v[4] };
		bl[i].alpha = (WGPUBlendComponent){ v[5], v[6], v[7] };
		ct[i].blend = v[2] ? &bl[i] : NULL;
	}

	int* p = hl_aptr(settings, int);
	WGPUFragmentState frag = WGPU_FRAGMENT_STATE_INIT;
	frag.module = get(fs, WEBGPU_SHADER);
	frag.entryPoint = (WGPUStringView){ "main", 4 };
	frag.targets = ct;
	frag.targetCount = cn;
	WGPUDepthStencilState depth = WGPU_DEPTH_STENCIL_STATE_INIT;
	depth.format = p[3];
	depth.depthWriteEnabled = p[4] ? WGPUOptionalBool_True : WGPUOptionalBool_False;
	depth.depthCompare = p[5];
	depth.depthBias = p[6];
	depth.depthBiasSlopeScale = slope;
	depth.stencilReadMask = p[7];
	depth.stencilWriteMask = p[8];
	depth.stencilFront.compare = p[9];
	depth.stencilFront.failOp = p[10];
	depth.stencilFront.depthFailOp = p[11];
	depth.stencilFront.passOp = p[12];
	depth.stencilBack.compare = p[13];
	depth.stencilBack.failOp = p[14];
	depth.stencilBack.depthFailOp = p[15];
	depth.stencilBack.passOp = p[16];
	WGPURenderPipelineDescriptor d = WGPU_RENDER_PIPELINE_DESCRIPTOR_INIT;
	d.layout = get(layout, WEBGPU_PIPELINE_LAYOUT);
	d.vertex.module = get(vs, WEBGPU_SHADER);
	d.vertex.entryPoint = (WGPUStringView){ "main", 4 };
	d.vertex.buffers = vb;
	d.vertex.bufferCount = slots;
	d.fragment = &frag;
	d.primitive.topology = p[0];
	d.primitive.frontFace = p[1];
	d.primitive.cullMode = p[2];
	d.depthStencil = p[3] ? &depth : NULL;
	webgpu_device* dev = device(h);
	wgpuDevicePushErrorScope(dev->device, WGPUErrorFilter_Validation);

	return checked(dev, WEBGPU_PIPELINE, wgpuDeviceCreateRenderPipeline(dev->device, &d));
}
DEFINE_PRIM(THANDLE, render_pipeline, THANDLE THANDLE THANDLE THANDLE _ARR _ARR _ARR _F32);
HL_PRIM webgpu_handle* HL_NAME(encoder)(webgpu_handle* h) {
	return wrap(WEBGPU_ENCODER, wgpuDeviceCreateCommandEncoder(device(h)->device, NULL));
}
DEFINE_PRIM(THANDLE, encoder, THANDLE);
HL_PRIM webgpu_handle* HL_NAME(render_pass)(webgpu_handle* h, varray* views, varray* ops, varray* vals, webgpu_handle* depth, varray* ds, float clearDepth) {
	int n = views->size;

	if (n > 8 || ops->size != n * 2 || vals->size != n * 4 || ds->size != 7)
		hl_error("Invalid WebGPU render pass");
	WGPURenderPassColorAttachment colors[8];
	webgpu_handle** a = hl_aptr(views, webgpu_handle*);
	int* v = hl_aptr(ops, int);
	float* f = hl_aptr(vals, float);

	for (int i = 0; i < n; i++, v += 2, f += 4) {
		const WGPURenderPassColorAttachment attachment = WGPU_RENDER_PASS_COLOR_ATTACHMENT_INIT;
		colors[i] = attachment;
		colors[i].view = get(a[i], WEBGPU_VIEW);
		colors[i].loadOp = v[0];
		colors[i].storeOp = v[1];
		colors[i].clearValue = (WGPUColor){ f[0], f[1], f[2], f[3] };
	}

	WGPURenderPassDepthStencilAttachment d = WGPU_RENDER_PASS_DEPTH_STENCIL_ATTACHMENT_INIT;
	v = hl_aptr(ds, int);

	if (depth) {
		d.view = get(depth, WEBGPU_VIEW);
		d.depthLoadOp = v[0];
		d.depthStoreOp = v[1];
		d.depthClearValue = clearDepth;
		d.depthReadOnly = v[2];
		d.stencilLoadOp = v[3];
		d.stencilStoreOp = v[4];
		d.stencilReadOnly = v[5];
		d.stencilClearValue = v[6];
	}

	WGPURenderPassDescriptor desc = WGPU_RENDER_PASS_DESCRIPTOR_INIT;
	desc.colorAttachments = colors;
	desc.colorAttachmentCount = n;
	desc.depthStencilAttachment = depth ? &d : NULL;

	return wrap(WEBGPU_PASS, wgpuCommandEncoderBeginRenderPass(get(h, WEBGPU_ENCODER), &desc));
}
DEFINE_PRIM(THANDLE, render_pass, THANDLE _ARR _ARR _ARR THANDLE _ARR _F32);
HL_PRIM void HL_NAME(set_pipeline)(webgpu_handle* h, webgpu_handle* p) {
	wgpuRenderPassEncoderSetPipeline(get(h, WEBGPU_PASS), get(p, WEBGPU_PIPELINE));
}
DEFINE_PRIM(_VOID, set_pipeline, THANDLE THANDLE);
HL_PRIM void HL_NAME(set_group)(webgpu_handle* h, int slot, webgpu_handle* g, varray* offsets) {
	wgpuRenderPassEncoderSetBindGroup(get(h, WEBGPU_PASS), slot, get(g, WEBGPU_GROUP), offsets->size, (uint32_t*)hl_aptr(offsets, int));
}
DEFINE_PRIM(_VOID, set_group, THANDLE _I32 THANDLE _ARR);
HL_PRIM void HL_NAME(vertex)(webgpu_handle* h, int slot, webgpu_handle* b) {
	wgpuRenderPassEncoderSetVertexBuffer(get(h, WEBGPU_PASS), slot, get(b, WEBGPU_BUFFER), 0, WGPU_WHOLE_SIZE);
}
DEFINE_PRIM(_VOID, vertex, THANDLE _I32 THANDLE);
HL_PRIM void HL_NAME(index)(webgpu_handle* h, webgpu_handle* b, int fmt) {
	wgpuRenderPassEncoderSetIndexBuffer(get(h, WEBGPU_PASS), get(b, WEBGPU_BUFFER), fmt, 0, WGPU_WHOLE_SIZE);
}
DEFINE_PRIM(_VOID, index, THANDLE THANDLE _I32);
HL_PRIM void HL_NAME(scissor)(webgpu_handle* h, int x, int y, int w, int he) {
	wgpuRenderPassEncoderSetScissorRect(get(h, WEBGPU_PASS), x, y, w, he);
}
DEFINE_PRIM(_VOID, scissor, THANDLE _I32 _I32 _I32 _I32);
HL_PRIM void HL_NAME(draw)(webgpu_handle* h, int count, int instances, int start, int base, int first) {
	wgpuRenderPassEncoderDrawIndexed(get(h, WEBGPU_PASS), count, instances, start, base, first);
}
DEFINE_PRIM(_VOID, draw, THANDLE _I32 _I32 _I32 _I32 _I32);
HL_PRIM void HL_NAME(end_pass)(webgpu_handle* h) {
	wgpuRenderPassEncoderEnd(get(h, WEBGPU_PASS));
	release_handle(h);
}
DEFINE_PRIM(_VOID, end_pass, THANDLE);
HL_PRIM void HL_NAME(copy_buffer)(webgpu_handle* h, webgpu_handle* a, int aoff, webgpu_handle* b, int boff, int size) {
	wgpuCommandEncoderCopyBufferToBuffer(get(h, WEBGPU_ENCODER), get(a, WEBGPU_BUFFER), aoff, get(b, WEBGPU_BUFFER), boff, size);
}
DEFINE_PRIM(_VOID, copy_buffer, THANDLE THANDLE _I32 THANDLE _I32 _I32);
HL_PRIM webgpu_handle* HL_NAME(finish)(webgpu_handle* devh, webgpu_handle* h) {
	webgpu_device* d = device(devh);
	wgpuDevicePushErrorScope(d->device, WGPUErrorFilter_Validation);
	WGPUCommandBuffer b = wgpuCommandEncoderFinish(get(h, WEBGPU_ENCODER), NULL);
	release_handle(h);

	return checked(d, WEBGPU_COMMAND, b);
}
DEFINE_PRIM(THANDLE, finish, THANDLE THANDLE);
HL_PRIM void HL_NAME(submit)(webgpu_handle* h, varray* a) {
	int n = a->size;

	if (n > 16)
		hl_error("Too many WebGPU command buffers");
	WGPUCommandBuffer b[16];
	webgpu_handle** v = hl_aptr(a, webgpu_handle*);

	for (int i = 0; i < n; i++)
		b[i] = get(v[i], WEBGPU_COMMAND);
	wgpuQueueSubmit(device(h)->queue, n, b);

	for (int i = 0; i < n; i++)
		release_handle(v[i]);
}
DEFINE_PRIM(_VOID, submit, THANDLE _ARR);

HL_PRIM void HL_NAME(copy_texture_buffer)(webgpu_handle* h, webgpu_handle* t, webgpu_handle* b, int width, int height, int row, int mip, int layer, int x, int y) {
	WGPUTexelCopyTextureInfo src = WGPU_TEXEL_COPY_TEXTURE_INFO_INIT;
	src.texture = get(t, WEBGPU_TEXTURE);
	src.mipLevel = mip;
	src.origin = (WGPUOrigin3D){ x, y, layer };
	WGPUTexelCopyBufferInfo dst = WGPU_TEXEL_COPY_BUFFER_INFO_INIT;
	dst.buffer = get(b, WEBGPU_BUFFER);
	dst.layout.bytesPerRow = row;
	dst.layout.rowsPerImage = height;
	WGPUExtent3D size = { width, height, 1 };
	wgpuCommandEncoderCopyTextureToBuffer(get(h, WEBGPU_ENCODER), &src, &dst, &size);
}
DEFINE_PRIM(_VOID, copy_texture_buffer, THANDLE THANDLE THANDLE _I32 _I32 _I32 _I32 _I32 _I32 _I32);
static void map_callback(WGPUMapAsyncStatus status, WGPUStringView msg, void* data, void* unused) {
	*(WGPUMapAsyncStatus*)data = status;
}
HL_PRIM bool HL_NAME(read_buffer)(webgpu_handle* h, webgpu_handle* buf, vbyte* bytes, int size) {
	WGPUBuffer b = get(buf, WEBGPU_BUFFER);
	WGPUMapAsyncStatus status = 0;
	WGPUBufferMapCallbackInfo cb = WGPU_BUFFER_MAP_CALLBACK_INFO_INIT;
	cb.mode = WGPUCallbackMode_AllowProcessEvents;
	cb.callback = map_callback;
	cb.userdata1 = &status;
	wgpuBufferMapAsync(b, WGPUMapMode_Read, 0, size, cb);

	while (!status) {
		wgpuDevicePoll(device(h)->device, true, NULL);
		wgpuInstanceProcessEvents(device(h)->instance);
	}

	if (status != WGPUMapAsyncStatus_Success)
		return false;
	const void* p = wgpuBufferGetConstMappedRange(b, 0, size);

	if (p)
		memcpy(bytes, p, size);
	wgpuBufferUnmap(b);

	return p != NULL;
}
DEFINE_PRIM(_BOOL, read_buffer, THANDLE THANDLE _BYTES _I32);

HL_PRIM void HL_NAME(stencil_reference)(webgpu_handle* h, int reference) {
	wgpuRenderPassEncoderSetStencilReference(get(h, WEBGPU_PASS), reference);
}
DEFINE_PRIM(_VOID, stencil_reference, THANDLE _I32);
HL_PRIM webgpu_handle* HL_NAME(compute_pipeline)(webgpu_handle* h, webgpu_handle* layout, webgpu_handle* shader) {
	WGPUComputePipelineDescriptor d = WGPU_COMPUTE_PIPELINE_DESCRIPTOR_INIT;
	d.layout = get(layout, WEBGPU_PIPELINE_LAYOUT);
	d.compute.module = get(shader, WEBGPU_SHADER);
	d.compute.entryPoint = (WGPUStringView){ "main", 4 };
	webgpu_device* dev = device(h);
	wgpuDevicePushErrorScope(dev->device, WGPUErrorFilter_Validation);

	return checked(dev, WEBGPU_COMPUTE, wgpuDeviceCreateComputePipeline(dev->device, &d));
}
DEFINE_PRIM(THANDLE, compute_pipeline, THANDLE THANDLE THANDLE);
HL_PRIM webgpu_handle* HL_NAME(compute_pass)(webgpu_handle* h) {
	return wrap(WEBGPU_COMPUTE_PASS, wgpuCommandEncoderBeginComputePass(get(h, WEBGPU_ENCODER), NULL));
}
DEFINE_PRIM(THANDLE, compute_pass, THANDLE);
HL_PRIM void HL_NAME(compute_set_pipeline)(webgpu_handle* h, webgpu_handle* p) {
	wgpuComputePassEncoderSetPipeline(get(h, WEBGPU_COMPUTE_PASS), get(p, WEBGPU_COMPUTE));
}
DEFINE_PRIM(_VOID, compute_set_pipeline, THANDLE THANDLE);
HL_PRIM void HL_NAME(compute_set_group)(webgpu_handle* h, int slot, webgpu_handle* g, varray* offsets) {
	wgpuComputePassEncoderSetBindGroup(get(h, WEBGPU_COMPUTE_PASS), slot, get(g, WEBGPU_GROUP), offsets->size, (uint32_t*)hl_aptr(offsets, int));
}
DEFINE_PRIM(_VOID, compute_set_group, THANDLE _I32 THANDLE _ARR);
HL_PRIM void HL_NAME(dispatch)(webgpu_handle* h, int x, int y, int z) {
	wgpuComputePassEncoderDispatchWorkgroups(get(h, WEBGPU_COMPUTE_PASS), x, y, z);
}
DEFINE_PRIM(_VOID, dispatch, THANDLE _I32 _I32 _I32);
HL_PRIM void HL_NAME(end_compute)(webgpu_handle* h) {
	wgpuComputePassEncoderEnd(get(h, WEBGPU_COMPUTE_PASS));
	release_handle(h);
}
DEFINE_PRIM(_VOID, end_compute, THANDLE);
