package bael.webgpu;

#if hl
/** Numeric WebGPU ABI values from wgpu-native v29.0.1.1. */
final class NativeEnums {
	static final textureFormat = [
		"r8unorm" => 0x00000001,
		"r8snorm" => 0x00000002,
		"r8uint" => 0x00000003,
		"r8sint" => 0x00000004,
		"r16unorm" => 0x00000005,
		"r16snorm" => 0x00000006,
		"r16uint" => 0x00000007,
		"r16sint" => 0x00000008,
		"r16float" => 0x00000009,
		"rg8unorm" => 0x0000000A,
		"rg8snorm" => 0x0000000B,
		"rg8uint" => 0x0000000C,
		"rg8sint" => 0x0000000D,
		"r32float" => 0x0000000E,
		"r32uint" => 0x0000000F,
		"r32sint" => 0x00000010,
		"rg16unorm" => 0x00000011,
		"rg16snorm" => 0x00000012,
		"rg16uint" => 0x00000013,
		"rg16sint" => 0x00000014,
		"rg16float" => 0x00000015,
		"rgba8unorm" => 0x00000016,
		"rgba8unormsrgb" => 0x00000017,
		"rgba8snorm" => 0x00000018,
		"rgba8uint" => 0x00000019,
		"rgba8sint" => 0x0000001A,
		"bgra8unorm" => 0x0000001B,
		"bgra8unormsrgb" => 0x0000001C,
		"rgb10a2uint" => 0x0000001D,
		"rgb10a2unorm" => 0x0000001E,
		"rg11b10ufloat" => 0x0000001F,
		"rgb9e5ufloat" => 0x00000020,
		"rg32float" => 0x00000021,
		"rg32uint" => 0x00000022,
		"rg32sint" => 0x00000023,
		"rgba16unorm" => 0x00000024,
		"rgba16snorm" => 0x00000025,
		"rgba16uint" => 0x00000026,
		"rgba16sint" => 0x00000027,
		"rgba16float" => 0x00000028,
		"rgba32float" => 0x00000029,
		"rgba32uint" => 0x0000002A,
		"rgba32sint" => 0x0000002B,
		"stencil8" => 0x0000002C,
		"depth16unorm" => 0x0000002D,
		"depth24plus" => 0x0000002E,
		"depth24plusstencil8" => 0x0000002F,
		"depth32float" => 0x00000030,
		"depth32floatstencil8" => 0x00000031,
		"bc1rgbaunorm" => 0x00000032,
		"bc1rgbaunormsrgb" => 0x00000033,
		"bc2rgbaunorm" => 0x00000034,
		"bc2rgbaunormsrgb" => 0x00000035,
		"bc3rgbaunorm" => 0x00000036,
		"bc3rgbaunormsrgb" => 0x00000037,
		"bc4runorm" => 0x00000038,
		"bc4rsnorm" => 0x00000039,
		"bc5rgunorm" => 0x0000003A,
		"bc5rgsnorm" => 0x0000003B,
		"bc6hrgbufloat" => 0x0000003C,
		"bc6hrgbfloat" => 0x0000003D,
		"bc7rgbaunorm" => 0x0000003E,
		"bc7rgbaunormsrgb" => 0x0000003F,
		"etc2rgb8unorm" => 0x00000040,
		"etc2rgb8unormsrgb" => 0x00000041,
		"etc2rgb8a1unorm" => 0x00000042,
		"etc2rgb8a1unormsrgb" => 0x00000043,
		"etc2rgba8unorm" => 0x00000044,
		"etc2rgba8unormsrgb" => 0x00000045,
		"eacr11unorm" => 0x00000046,
		"eacr11snorm" => 0x00000047,
		"eacrg11unorm" => 0x00000048,
		"eacrg11snorm" => 0x00000049,
		"astc4x4unorm" => 0x0000004A,
		"astc4x4unormsrgb" => 0x0000004B,
		"astc5x4unorm" => 0x0000004C,
		"astc5x4unormsrgb" => 0x0000004D,
		"astc5x5unorm" => 0x0000004E,
		"astc5x5unormsrgb" => 0x0000004F,
		"astc6x5unorm" => 0x00000050,
		"astc6x5unormsrgb" => 0x00000051,
		"astc6x6unorm" => 0x00000052,
		"astc6x6unormsrgb" => 0x00000053,
		"astc8x5unorm" => 0x00000054,
		"astc8x5unormsrgb" => 0x00000055,
		"astc8x6unorm" => 0x00000056,
		"astc8x6unormsrgb" => 0x00000057,
		"astc8x8unorm" => 0x00000058,
		"astc8x8unormsrgb" => 0x00000059,
		"astc10x5unorm" => 0x0000005A,
		"astc10x5unormsrgb" => 0x0000005B,
		"astc10x6unorm" => 0x0000005C,
		"astc10x6unormsrgb" => 0x0000005D,
		"astc10x8unorm" => 0x0000005E,
		"astc10x8unormsrgb" => 0x0000005F,
		"astc10x10unorm" => 0x00000060,
		"astc10x10unormsrgb" => 0x00000061,
		"astc12x10unorm" => 0x00000062,
		"astc12x10unormsrgb" => 0x00000063,
		"astc12x12unorm" => 0x00000064,
		"astc12x12unormsrgb" => 0x00000065,
	];
	static final textureDimension = ["1d" => 0x00000001, "2d" => 0x00000002, "3d" => 0x00000003,];
	static final textureViewDimension = [
		"1d" => 0x00000001,
		"2d" => 0x00000002,
		"2darray" => 0x00000003,
		"cube" => 0x00000004,
		"cubearray" => 0x00000005,
		"3d" => 0x00000006,
	];
	static final textureAspect = ["all" => 0x00000001, "stencilonly" => 0x00000002, "depthonly" => 0x00000003,];
	static final addressMode = ["clamptoedge" => 0x00000001, "repeat" => 0x00000002, "mirrorrepeat" => 0x00000003,];
	static final filterMode = ["nearest" => 0x00000001, "linear" => 0x00000002,];
	static final mipmapFilterMode = ["nearest" => 0x00000001, "linear" => 0x00000002,];
	static final bufferBindingType = [
		"bindingnotused" => 0x00000000,
		"uniform" => 0x00000002,
		"storage" => 0x00000003,
		"readonlystorage" => 0x00000004,
	];
	static final textureSampleType = [
		"bindingnotused" => 0x00000000,
		"float" => 0x00000002,
		"unfilterablefloat" => 0x00000003,
		"depth" => 0x00000004,
		"sint" => 0x00000005,
		"uint" => 0x00000006,
	];
	static final samplerBindingType = [
		"bindingnotused" => 0x00000000,
		"filtering" => 0x00000002,
		"nonfiltering" => 0x00000003,
		"comparison" => 0x00000004,
	];
	static final vertexFormat = [
		"uint8" => 0x00000001,
		"uint8x2" => 0x00000002,
		"uint8x4" => 0x00000003,
		"sint8" => 0x00000004,
		"sint8x2" => 0x00000005,
		"sint8x4" => 0x00000006,
		"unorm8" => 0x00000007,
		"unorm8x2" => 0x00000008,
		"unorm8x4" => 0x00000009,
		"snorm8" => 0x0000000A,
		"snorm8x2" => 0x0000000B,
		"snorm8x4" => 0x0000000C,
		"uint16" => 0x0000000D,
		"uint16x2" => 0x0000000E,
		"uint16x4" => 0x0000000F,
		"sint16" => 0x00000010,
		"sint16x2" => 0x00000011,
		"sint16x4" => 0x00000012,
		"unorm16" => 0x00000013,
		"unorm16x2" => 0x00000014,
		"unorm16x4" => 0x00000015,
		"snorm16" => 0x00000016,
		"snorm16x2" => 0x00000017,
		"snorm16x4" => 0x00000018,
		"float16" => 0x00000019,
		"float16x2" => 0x0000001A,
		"float16x4" => 0x0000001B,
		"float32" => 0x0000001C,
		"float32x2" => 0x0000001D,
		"float32x3" => 0x0000001E,
		"float32x4" => 0x0000001F,
		"uint32" => 0x00000020,
		"uint32x2" => 0x00000021,
		"uint32x3" => 0x00000022,
		"uint32x4" => 0x00000023,
		"sint32" => 0x00000024,
		"sint32x2" => 0x00000025,
		"sint32x3" => 0x00000026,
		"sint32x4" => 0x00000027,
		"unorm1010102" => 0x00000028,
		"unorm8x4bgra" => 0x00000029,
	];
	static final blendOperation = [
		"add" => 0x00000001,
		"subtract" => 0x00000002,
		"reversesubtract" => 0x00000003,
		"min" => 0x00000004,
		"max" => 0x00000005,
	];
	static final blendFactor = [
		"zero" => 0x00000001,
		"one" => 0x00000002,
		"src" => 0x00000003,
		"oneminussrc" => 0x00000004,
		"srcalpha" => 0x00000005,
		"oneminussrcalpha" => 0x00000006,
		"dst" => 0x00000007,
		"oneminusdst" => 0x00000008,
		"dstalpha" => 0x00000009,
		"oneminusdstalpha" => 0x0000000A,
		"srcalphasaturated" => 0x0000000B,
		"constant" => 0x0000000C,
		"oneminusconstant" => 0x0000000D,
		"src1" => 0x0000000E,
		"oneminussrc1" => 0x0000000F,
		"src1alpha" => 0x00000010,
		"oneminussrc1alpha" => 0x00000011,
	];
	static final primitiveTopology = [
		"pointlist" => 0x00000001,
		"linelist" => 0x00000002,
		"linestrip" => 0x00000003,
		"trianglelist" => 0x00000004,
		"trianglestrip" => 0x00000005,
	];
	static final frontFace = ["ccw" => 0x00000001, "cw" => 0x00000002,];
	static final cullMode = ["none" => 0x00000001, "front" => 0x00000002, "back" => 0x00000003,];
	static final compareFunction = [
		"never" => 0x00000001,
		"less" => 0x00000002,
		"equal" => 0x00000003,
		"lessequal" => 0x00000004,
		"greater" => 0x00000005,
		"notequal" => 0x00000006,
		"greaterequal" => 0x00000007,
		"always" => 0x00000008,
	];
	static final indexFormat = ["uint16" => 0x00000001, "uint32" => 0x00000002,];
	static final loadOp = ["load" => 0x00000001, "clear" => 0x00000002,];
	static final storeOp = ["store" => 0x00000001, "discard" => 0x00000002,];
	static final stencilOperation = [
		"keep" => 0x00000001,
		"zero" => 0x00000002,
		"replace" => 0x00000003,
		"invert" => 0x00000004,
		"incrementclamp" => 0x00000005,
		"decrementclamp" => 0x00000006,
		"incrementwrap" => 0x00000007,
		"decrementwrap" => 0x00000008,
	];

	public static function get(group:String, value:Dynamic):Int {
		if (value == null)
			return 0;
		final key = ~/[^a-z0-9]/g.replace(Std.string(value).toLowerCase(), "");
		final result = switch (group) {
			case "TextureFormat": textureFormat.get(key);
			case "TextureDimension": textureDimension.get(key);
			case "TextureViewDimension": textureViewDimension.get(key);
			case "TextureAspect": textureAspect.get(key);
			case "AddressMode": addressMode.get(key);
			case "FilterMode": filterMode.get(key);
			case "MipmapFilterMode": mipmapFilterMode.get(key);
			case "BufferBindingType": bufferBindingType.get(key);
			case "TextureSampleType": textureSampleType.get(key);
			case "SamplerBindingType": samplerBindingType.get(key);
			case "VertexFormat": vertexFormat.get(key);
			case "BlendOperation": blendOperation.get(key);
			case "BlendFactor": blendFactor.get(key);
			case "PrimitiveTopology": primitiveTopology.get(key);
			case "FrontFace": frontFace.get(key);
			case "CullMode": cullMode.get(key);
			case "CompareFunction": compareFunction.get(key);
			case "IndexFormat": indexFormat.get(key);
			case "LoadOp": loadOp.get(key);
			case "StoreOp": storeOp.get(key);
			case "StencilOperation": stencilOperation.get(key);
			default: null;
		};
		if (result == null)
			throw "Invalid WebGPU " + group + ": " + value;
		return result;
	}

	public static function textureFormatName(n:Int):String {
		if (n == textureFormat.get("bgra8unorm"))
			return "bgra8unorm";
		if (n == textureFormat.get("rgba8unorm"))
			return "rgba8unorm";
		if (n == textureFormat.get("bgra8unormsrgb"))
			return "bgra8unorm-srgb";
		if (n == textureFormat.get("rgba8unormsrgb"))
			return "rgba8unorm-srgb";
		throw "Unsupported WebGPU surface format " + n;
	}
}
#end
