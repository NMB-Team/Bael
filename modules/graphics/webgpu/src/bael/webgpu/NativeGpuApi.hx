package bael.webgpu;

#if hl
import bael.webgpu.WebGpuApi;
import haxe.io.Bytes;
import hl.NativeArray;

typedef NativeHandle = hl.Abstract<"bael_webgpu_handle">;

private class Native {
	@:hlNative("bael", "webgpu_open") public static function open(window:bael.internal.WinPtr, software:Bool):NativeHandle {
		return cast null;
	}

	@:hlNative("bael", "webgpu_close") public static function close(h:NativeHandle):Void {}

	@:hlNative("bael", "webgpu_format") public static function format(h:NativeHandle):Int {
		return cast null;
	}

	@:hlNative("bael", "webgpu_alignment") public static function alignment(h:NativeHandle):Int {
		return cast null;
	}

	@:hlNative("bael", "webgpu_software") public static function software(h:NativeHandle):Bool {
		return cast null;
	}

	@:hlNative("bael", "webgpu_configure") public static function configure(h:NativeHandle, width:Int, height:Int):Void {}

	@:hlNative("bael", "webgpu_acquire") public static function acquire(h:NativeHandle):NativeHandle {
		return cast null;
	}

	@:hlNative("bael", "webgpu_present") public static function present(h:NativeHandle):Void {}

	@:hlNative("bael", "webgpu_poll") public static function poll(h:NativeHandle, wait:Bool):Bool {
		return cast null;
	}

	@:hlNative("bael", "webgpu_buffer") public static function buffer(h:NativeHandle, size:Int, usage:Int, mapped:Bool):NativeHandle {
		return cast null;
	}

	@:hlNative("bael", "webgpu_write_buffer") public static function write_buffer(h:NativeHandle, b:NativeHandle, offset:Int, bytes:hl.Bytes, size:Int):Void {}

	@:hlNative("bael", "webgpu_mapped_write") public static function mapped_write(h:NativeHandle, bytes:hl.Bytes, size:Int):Void {}

	@:hlNative("bael", "webgpu_texture") public static function texture(h:NativeHandle, format:Int, dim:Int, usage:Int, w:Int, he:Int, layers:Int, mips:Int):NativeHandle {
		return cast null;
	}

	@:hlNative("bael", "webgpu_view") public static function view(h:NativeHandle, dim:Int, aspect:Int, mip:Int, mips:Int, layer:Int, layers:Int):NativeHandle {
		return cast null;
	}

	@:hlNative("bael", "webgpu_write_texture") public static function write_texture(h:NativeHandle, t:NativeHandle, bytes:hl.Bytes, size:Int, mip:Int, x:Int, y:Int, z:Int, row:Int, rows:Int, width:Int, height:Int, layers:Int):Void {}

	@:hlNative("bael", "webgpu_shader") public static function shader(h:NativeHandle, code:hl.Bytes, size:Int):NativeHandle {
		return cast null;
	}

	@:hlNative("bael", "webgpu_sampler") public static function sampler(h:NativeHandle, u:Int, v:Int, w:Int, mag:Int, min:Int, mip:Int, lod:Single):NativeHandle {
		return cast null;
	}

	@:hlNative("bael", "webgpu_group_layout") public static function group_layout(h:NativeHandle, data:NativeArray<Int>):NativeHandle {
		return cast null;
	}

	@:hlNative("bael", "webgpu_pipeline_layout") public static function pipeline_layout(h:NativeHandle, arr:NativeArray<NativeHandle>):NativeHandle {
		return cast null;
	}

	@:hlNative("bael", "webgpu_group") public static function group(h:NativeHandle, layout:NativeHandle, arr:NativeArray<NativeHandle>, data:NativeArray<Int>):NativeHandle {
		return cast null;
	}

	@:hlNative("bael", "webgpu_render_pipeline") public static function render_pipeline(h:NativeHandle, layout:NativeHandle, vs:NativeHandle, fs:NativeHandle, vertices:NativeArray<Int>, colors:NativeArray<Int>, settings:NativeArray<Int>,
			slope:Single):NativeHandle {
		return cast null;
	}

	@:hlNative("bael", "webgpu_encoder") public static function encoder(h:NativeHandle):NativeHandle {
		return cast null;
	}

	@:hlNative("bael", "webgpu_render_pass") public static function render_pass(h:NativeHandle, views:NativeArray<NativeHandle>, ops:NativeArray<Int>, vals:NativeArray<Single>, depth:NativeHandle, ds:NativeArray<Int>,
			clearDepth:Single):NativeHandle {
		return cast null;
	}

	@:hlNative("bael", "webgpu_set_pipeline") public static function set_pipeline(h:NativeHandle, p:NativeHandle):Void {}

	@:hlNative("bael", "webgpu_set_group") public static function set_group(h:NativeHandle, slot:Int, g:NativeHandle, offsets:NativeArray<Int>):Void {}

	@:hlNative("bael", "webgpu_vertex") public static function vertex(h:NativeHandle, slot:Int, b:NativeHandle):Void {}

	@:hlNative("bael", "webgpu_index") public static function index(h:NativeHandle, b:NativeHandle, fmt:Int):Void {}

	@:hlNative("bael", "webgpu_scissor") public static function scissor(h:NativeHandle, x:Int, y:Int, w:Int, he:Int):Void {}

	@:hlNative("bael", "webgpu_draw") public static function draw(h:NativeHandle, count:Int, instances:Int, start:Int, base:Int, first:Int):Void {}

	@:hlNative("bael", "webgpu_end_pass") public static function end_pass(h:NativeHandle):Void {}

	@:hlNative("bael", "webgpu_copy_buffer") public static function copy_buffer(h:NativeHandle, a:NativeHandle, aoff:Int, b:NativeHandle, boff:Int, size:Int):Void {}

	@:hlNative("bael", "webgpu_finish") public static function finish(dev:NativeHandle, h:NativeHandle):NativeHandle {
		return cast null;
	}

	@:hlNative("bael", "webgpu_submit") public static function submit(h:NativeHandle, a:NativeArray<NativeHandle>):Void {}

	@:hlNative("bael", "webgpu_copy_texture_buffer") public static function copy_texture_buffer(h:NativeHandle, t:NativeHandle, b:NativeHandle, width:Int, height:Int, row:Int, mip:Int, layer:Int, x:Int, y:Int):Void {}

	@:hlNative("bael", "webgpu_read_buffer") public static function read_buffer(h:NativeHandle, b:NativeHandle, bytes:hl.Bytes, size:Int):Bool {
		return false;
	}

	@:hlNative("bael", "webgpu_stencil_reference") public static function stencil_reference(h:NativeHandle, reference:Int):Void {}

	@:hlNative("bael", "webgpu_compute_pipeline") public static function compute_pipeline(h:NativeHandle, layout:NativeHandle, shader:NativeHandle):NativeHandle {
		return null;
	}

	@:hlNative("bael", "webgpu_compute_pass") public static function compute_pass(h:NativeHandle):NativeHandle {
		return null;
	}

	@:hlNative("bael", "webgpu_compute_set_pipeline") public static function compute_set_pipeline(h:NativeHandle, p:NativeHandle):Void {}

	@:hlNative("bael", "webgpu_compute_set_group") public static function compute_set_group(h:NativeHandle, slot:Int, g:NativeHandle, offsets:NativeArray<Int>):Void {}

	@:hlNative("bael", "webgpu_dispatch") public static function dispatch(h:NativeHandle, x:Int, y:Int, z:Int):Void {}

	@:hlNative("bael", "webgpu_end_compute") public static function end_compute(h:NativeHandle):Void {}
}

@:allow(bael.webgpu)
class Handle {
	public final raw:NativeHandle;

	public function new(raw)
		this.raw = raw;

	public function destroy()
		Native.close(raw);
}

class Buffer extends Handle {
	public final size:Int;

	public function new(raw, size) {
		super(raw);
		this.size = size;
	}

	public function writeMapped(data:Bytes)
		Native.mapped_write(raw, data.getData(), data.length);
}

class Texture extends Handle {
	public function createView(?d:GPUTextureViewDescriptor):GPUTextureView {
		if (d == null)
			d = {};

		return new Handle(Native.view(raw, NativeEnums.get("TextureViewDimension", d.dimension), NativeEnums.get("TextureAspect", d.aspect), d.baseMipLevel ?? 0, d.mipLevelCount ?? -1, d.baseArrayLayer ?? 0, d.arrayLayerCount ?? -1));
	}
}

private function ints(a:Array<Int>):NativeArray<Int> {
	var out = new NativeArray<Int>(a.length);
	for (i in 0...a.length)
		out[i] = a[i];

	return out;
}

private function handles(a:Array<NativeHandle>):NativeArray<NativeHandle> {
	var out = new NativeArray<NativeHandle>(a.length);
	for (i in 0...a.length)
		out[i] = a[i];

	return out;
}

private function floats(a:Array<Single>):NativeArray<Single> {
	var out = new NativeArray<Single>(a.length);
	for (i in 0...a.length)
		out[i] = a[i];

	return out;
}

class Device extends Handle {
	public final queue:Queue;
	public final alignment:Int;
	public final software:Bool;
	public final format:GPUTextureFormat;
	public var headless(default, null):Bool;

	var window:bael.Window;
	var headlessTexture:Texture;

	public function new(raw) {
		super(raw);
		queue = new Queue(this);
		alignment = Native.alignment(raw);
		software = Native.software(raw);
		format = cast NativeEnums.textureFormatName(Native.format(raw));
	}

	public static function open(?window:bael.Window, software = false):Device {
		var d = new Device(Native.open(window == null ? null : window.nativeHandle, software));
		d.window = window;
		d.headless = window == null;

		return d;
	}

	public function configure(width:Int, height:Int) {
		if (headless) {
			if (headlessTexture != null)
				headlessTexture.destroy();
			headlessTexture = createTexture({size: {width: width, height: height}, format: format, usage: (RENDER_ATTACHMENT : GPUTextureUsageFlags) | COPY_SRC});
		} else
			Native.configure(raw, width, height);
	}

	public function acquire():Null<Texture> {
		if (headless)
			return headlessTexture;
		var t = Native.acquire(raw);
		return t == null ? null : new Texture(t);
	}

	public function present() {
		if (!headless)
			Native.present(raw);
	}

	override function destroy() {
		if (headlessTexture != null) {
			headlessTexture.destroy();
			headlessTexture = null;
		}
		super.destroy();
		window = null;
	}

	public function poll(wait = false):Bool
		return Native.poll(raw, wait);

	public function readBuffer(buffer:Buffer, bytes:Bytes):Bool
		return Native.read_buffer(raw, buffer.raw, bytes.getData(), bytes.length);

	public function createBuffer(d:GPUBufferDescriptor):Buffer
		return new Buffer(Native.buffer(raw, d.size, d.usage.toInt(), d.mappedAtCreation == true), d.size);

	public function createTexture(d:GPUTextureDescriptor):Texture {
		var size:Dynamic = d.size;

		return new Texture(Native.texture(raw, NativeEnums.get("TextureFormat", d.format), NativeEnums.get("TextureDimension", d.dimension ?? D2), d.usage.toInt(), size.width, size.height ?? 1, size.depthOrArrayLayers ?? 1, d.mipLevelCount ?? 1));
	}

	public function createShaderModule(d:GPUShaderModuleDescriptor):Handle {
		var bytes = Bytes.ofString(d.code);

		return new Handle(Native.shader(raw, bytes.getData(), bytes.length));
	}

	public function createSampler(?d:GPUSamplerDescriptor):Handle {
		if (d == null)
			d = {};

		return new Handle(Native.sampler(raw, NativeEnums.get("AddressMode", d.addressModeU ?? Clamp_to_edge), NativeEnums.get("AddressMode", d.addressModeV ?? Clamp_to_edge), NativeEnums.get("AddressMode", d.addressModeW ?? Clamp_to_edge),
			NativeEnums.get("FilterMode", d.magFilter ?? Nearest), NativeEnums.get("FilterMode", d.minFilter ?? Nearest), NativeEnums.get("MipmapFilterMode", d.mipmapFilter ?? Nearest), d.lodMinClamp ?? 0));
	}

	public function createBindGroupLayout(d:GPUBindGroupLayoutDescriptor):Handle {
		var data:Array<Int> = [];
		for (e in d.entries) {
			var a = [e.binding, e.visibility.toInt()];
			if (e.buffer != null)
				a = a.concat([
					0,
					NativeEnums.get("BufferBindingType", e.buffer.type ?? Uniform),
					e.buffer.hasDynamicOffset == true ? 1 : 0,
					e.buffer.minBindingSize ?? 0,
					0
				]);
			else if (e.texture != null)
				a = a.concat([
					1,
					NativeEnums.get("TextureSampleType", e.texture.sampleType ?? Float),
					NativeEnums.get("TextureViewDimension", e.texture.viewDimension ?? D2),
					0,
					0
				]);
			else if (e.sampler != null)
				a = a.concat([2, NativeEnums.get("SamplerBindingType", e.sampler.type ?? Filtering), 0, 0, 0]);
			else
				throw "Unsupported WebGPU bind group layout";
			data = data.concat(a);
		}

		return new Handle(Native.group_layout(raw, ints(data)));
	}

	public function createPipelineLayout(d:GPUPipelineLayoutDescriptor):Handle
		return new Handle(Native.pipeline_layout(raw, handles([for (l in d.bindGroupLayouts) l.raw])));

	public function createBindGroup(d:GPUBindGroupDescriptor):Handle {
		var refs:Array<NativeHandle> = [];
		var data:Array<Int> = [];
		for (e in d.entries) {
			var resource:Dynamic = e.resource;
			if (Std.isOfType(resource, Handle)) {
				refs.push(cast(resource, Handle).raw);
				data = data.concat([e.binding, 0, -1]);
			} else {
				var b:GPUBufferBinding = cast resource;
				refs.push(b.buffer.raw);
				data = data.concat([e.binding, b.offset ?? 0, b.size ?? -1]);
			}
		}

		return new Handle(Native.group(raw, d.layout.raw, handles(refs), ints(data)));
	}

	public function createRenderPipeline(d:GPURenderPipelineDescriptor):Handle {
		var v:Array<Int> = [];
		for (i => b in d.vertex.buffers)
			for (a in b.attributes)
				v = v.concat([
					i,
					a.shaderLocation,
					a.offset,
					NativeEnums.get("VertexFormat", a.format),
					b.arrayStride
				]);

		var colors:Array<Int> = [];
		for (c in d.fragment.targets) {
			var blend = c.blend;
			if (blend == null) {
				colors = colors.concat([NativeEnums.get("TextureFormat", c.format), c.writeMask ?? 15, 0, 0, 0, 0, 0, 0]);
				continue;
			}
			colors = colors.concat([
				NativeEnums.get("TextureFormat", c.format),
				c.writeMask ?? 15,
				NativeEnums.get("BlendOperation", blend.color.operation ?? Add),
				NativeEnums.get("BlendFactor", blend.color.srcFactor ?? One),
				NativeEnums.get("BlendFactor", blend.color.dstFactor ?? Zero),
				NativeEnums.get("BlendOperation", blend.alpha.operation ?? Add),
				NativeEnums.get("BlendFactor", blend.alpha.srcFactor ?? One),
				NativeEnums.get("BlendFactor", blend.alpha.dstFactor ?? Zero)
			]);
		}

		var ds = d.depthStencil;
		var settings = [
			NativeEnums.get("PrimitiveTopology", d.primitive.topology ?? Triangle_list),
			NativeEnums.get("FrontFace", d.primitive.frontFace ?? CCW),
			NativeEnums.get("CullMode", d.primitive.cullMode ?? None),
			ds == null ? 0 : NativeEnums.get("TextureFormat", ds.format),
			ds != null && ds.depthWriteEnabled ? 1 : 0,
			ds == null ? 0 : NativeEnums.get("CompareFunction", ds.depthCompare),
			ds == null ? 0 : Std.int(ds.depthBias ?? 0)
		];
		var front = ds == null ? null : ds.stencilFront;
		var back = ds == null ? null : ds.stencilBack;
		settings = settings.concat([
			ds == null ? 0 : ds.stencilReadMask ?? 255,
			ds == null ? 0 : ds.stencilWriteMask ?? 255
		]);
		for (st in [front, back]) {
			settings = settings.concat([
				NativeEnums.get("CompareFunction", st == null ? Always : st.compare ?? Always),
				NativeEnums.get("StencilOperation", st == null ? Keep : st.failOp ?? Keep),
				NativeEnums.get("StencilOperation", st == null ? Keep : st.depthFailOp ?? Keep),
				NativeEnums.get("StencilOperation", st == null ? Keep : st.passOp ?? Keep)
			]);
		}

		return new Handle(Native.render_pipeline(raw, cast(d.layout, Handle).raw, d.vertex.module.raw, d.fragment.module.raw, ints(v), ints(colors), ints(settings), ds == null ? 0 : ds.depthBiasSlopeScale ?? 0));
	}

	public function createComputePipeline(d:GPUComputePipelineDescriptor):Handle
		return new Handle(Native.compute_pipeline(raw, cast(d.layout, Handle).raw, d.compute.module.raw));

	public function createCommandEncoder():Encoder
		return new Encoder(this, Native.encoder(raw));
}

class Queue {
	final device:Device;

	public function new(device)
		this.device = device;

	public function writeBuffer(b:Buffer, offset:Int, bytes:Bytes)
		Native.write_buffer(device.raw, b.raw, offset, bytes.getData(), bytes.length);

	public function writeTexture(d:GPUImageCopyTexture, bytes:Bytes, layout:GPUImageDataLayout, extent:GPUExtent3D) {
		var dest:Dynamic = d.origin;
		var size:Dynamic = extent;
		var offset = layout.offset ?? 0;
		var data = bytes.sub(offset, bytes.length - offset);
		Native.write_texture(device.raw, d.texture.raw, data.getData(), data.length, d.mipLevel ?? 0, dest == null ? 0 : dest.x ?? 0, dest == null ? 0 : dest.y ?? 0, dest == null ? 0 : dest.z ?? 0, layout.bytesPerRow,
			layout.rowsPerImage ?? size.height, size.width, size.height ?? 1, size.depthOrArrayLayers ?? 1);
	}

	public function submit(list:Array<GPUCommandBuffer>)
		Native.submit(device.raw, handles([for (b in list) b.raw]));
}

class Encoder extends Handle {
	final device:Device;

	public function new(device, raw) {
		super(raw);
		this.device = device;
	}

	public function beginComputePass():ComputePass
		return new ComputePass(Native.compute_pass(raw));

	public function beginRenderPass(d:GPURenderPassDescriptor):RenderPass {
		var views:Array<NativeHandle> = [];
		var ops:Array<Int> = [];
		var vals:Array<Single> = [];
		for (a in d.colorAttachments) {
			views.push(a.view.raw);
			ops.push(NativeEnums.get("LoadOp", a.loadOp));
			ops.push(NativeEnums.get("StoreOp", a.storeOp));

			var c = a.clearValue;
			vals = vals.concat(c == null ? [0, 0, 0, 0] : [c.r, c.g, c.b, c.a]);
		}

		var ds = d.depthStencilAttachment;
		var dops = ds == null ? [0, 0, 0, 0, 0, 0, 0] : [
			NativeEnums.get("LoadOp", ds.depthLoadOp),
			NativeEnums.get("StoreOp", ds.depthStoreOp),
			ds.depthReadOnly == true ? 1 : 0,
			NativeEnums.get("LoadOp", ds.stencilLoadOp),
			NativeEnums.get("StoreOp", ds.stencilStoreOp),
			ds.stencilReadOnly == true ? 1 : 0,
			ds.stencilClearValue ?? 0
		];

		return new RenderPass(Native.render_pass(raw, handles(views), ints(ops), floats(vals), ds == null ? null : ds.view.raw, ints(dops), ds == null ? 1 : ds.depthClearValue ?? 1));
	}

	public function copyBufferToBuffer(a:Buffer, aoff:Int, b:Buffer, boff:Int, size:Int)
		Native.copy_buffer(raw, a.raw, aoff, b.raw, boff, size);

	public function copyTextureToBuffer(texture:Texture, buffer:Buffer, width:Int, height:Int, row:Int, mip = 0, layer = 0, x = 0, y = 0)
		Native.copy_texture_buffer(raw, texture.raw, buffer.raw, width, height, row, mip, layer, x, y);

	public function finish():Handle
		return new Handle(Native.finish(device.raw, raw));
}

class RenderPass extends Handle {
	public function setPipeline(p:Handle)
		Native.set_pipeline(raw, p.raw);

	public function setBindGroup(slot:Int, g:Handle, offsets:Array<Int>)
		Native.set_group(raw, slot, g.raw, ints(offsets));

	public function setVertexBuffer(slot:Int, b:Buffer)
		Native.vertex(raw, slot, b.raw);

	public function setIndexBuffer(b:Buffer, fmt:GPUIndexFormat)
		Native.index(raw, b.raw, NativeEnums.get("IndexFormat", fmt));

	public function setStencilReference(reference:Int)
		Native.stencil_reference(raw, reference);

	public function setScissorRect(x:Int, y:Int, w:Int, h:Int)
		Native.scissor(raw, x, y, w, h);

	public function drawIndexed(count:Int, instances:Int, start:Int, base:Int, first:Int)
		Native.draw(raw, count, instances, start, base, first);

	public function end()
		Native.end_pass(raw);
}

class ComputePass extends Handle {
	public function setPipeline(p:Handle)
		Native.compute_set_pipeline(raw, p.raw);

	public function setBindGroup(slot:Int, g:Handle, offsets:Array<Int>)
		Native.compute_set_group(raw, slot, g.raw, ints(offsets));

	public function dispatchWorkgroups(x:Int, y:Int, z:Int)
		Native.dispatch(raw, x, y, z);

	public function end()
		Native.end_compute(raw);
}
#end
