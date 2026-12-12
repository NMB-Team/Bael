package bael.d3d12.resource;

import bael.d3d12.Types.DxgiFormat;
import bael.d3d12.internal.D3D12Bindings;

class FormatSupport {
	final support1:Int;
	final support2:Int;

	function new(support1, support2) {
		this.support1 = support1;
		this.support2 = support2;
	}

	public static function query(format:DxgiFormat):Null<FormatSupport> {
		// D3D12_FEATURE_DATA_FORMAT_SUPPORT has three 32-bit fields
		var data = new hl.Bytes(12);
		data.setI32(0, cast format);
		data.setI32(4, 0);
		data.setI32(8, 0);
		if (!D3D12Bindings.checkFeatureSupport(FORMAT_SUPPORT, data, 12))
			return null;
		return new FormatSupport(data.getI32(4), data.getI32(8));
	}

	public inline function supportsTexture2D()
		return (support1 & 0x20) != 0;

	public inline function supportsTexture3D()
		return (support1 & 0x40) != 0;

	public inline function supportsShaderLoad()
		return (support1 & 0x100) != 0;

	public inline function supportsMipmaps()
		return (support1 & 0x1000) != 0;

	public inline function supportsRenderTarget()
		return (support1 & 0x4000) != 0;

	public inline function supportsTypedUavStore()
		return (support1 & 0x2000000) != 0 && (support2 & 0x80) != 0;
}
