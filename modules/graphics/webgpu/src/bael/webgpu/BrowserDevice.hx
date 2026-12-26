package bael.webgpu;

#if js
import bael.webgpu.WebGpuApi;

import js.lib.Promise;
import js.html.CanvasElement;

/** Browser WebGPU device and presentation surface. No engine dependency. */
final class BrowserDevice {
	public final adapter:GPUAdapter;
	public final device:GPUDevice;
	public final context:GPUCanvasContext;
	public final format:GPUTextureFormat;
	public final canvas:CanvasElement;

	function new(adapter, device, canvas, context, format) {
		this.adapter = adapter;
		this.device = device;
		this.canvas = canvas;
		this.context = context;
		this.format = format;
	}

	public static function available():Bool {
		return js.Browser.supported && GPU.get() != null;
	}

	public static function request(canvas:CanvasElement, forceSoftware = false):Promise<BrowserDevice> {
		if (!available())
			return Promise.reject("WebGPU is not available in this browser or context");

		final gpu = GPU.get();

		return gpu.requestAdapter({powerPreference: HighPerformance, forceFallbackAdapter: forceSoftware}).then(adapter -> {
			if (adapter == null)
				throw "No compatible WebGPU adapter";

			final ctx:GPUCanvasContext = cast canvas.getContext("webgpu");

			if (ctx == null)
				throw "Canvas could not create a WebGPU context";

			// enable only optional features known to be supported
			final features:Array<GPUFeatureName> = [];

			for (feature in ["texture-compression-bc", "float32-filterable", "float32-blendable"]) {
				if (untyped adapter.features.has(feature))
					features.push(cast feature);
			}

			return adapter.requestDevice({requiredFeatures: features})
				.then(device -> new BrowserDevice(adapter, device, canvas, ctx, gpu.getPreferredCanvasFormat()));
		});
	}

	public function resize(width:Int, height:Int):Void {
		canvas.width = width;
		canvas.height = height;
		context.configure({
			device: device,
			format: format,
			usage: (RENDER_ATTACHMENT : GPUTextureUsageFlags) | COPY_SRC,
			alphaMode: Opaque
		});
	}

	public function acquire():GPUTexture
		return context.getCurrentTexture();

	public function dispose():Void {
		context.unconfigure();
		device.destroy();
	}
}
#end
