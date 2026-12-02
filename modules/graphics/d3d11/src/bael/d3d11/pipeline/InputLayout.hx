package bael.d3d11.pipeline;

import bael.d3d11.Types.Format;
import bael.d3d11.Types.Pointer;
import bael.d3d11.resource.Resources;

abstract Layout(Pointer) {
	public inline function release() {
		Resources.releasePointer(this);
	}
}

enum abstract LayoutClassification(Int) {
	final PerVertexData = 0;
	final PerInstanceData = 1;
}

@:keep
class LayoutElement {
	public var semanticName:hl.Bytes;
	public var semanticIndex:Int;
	public var format:Format;
	public var inputSlot:Int;
	public var alignedByteOffset:Int;
	public var inputSlotClass:LayoutClassification;
	public var instanceDataStepRate:Int;

	public function new() {}
}

@:hlNative("bael", "d3d11_")
class InputLayout {
	public static function createInputLayout(elements:hl.NativeArray<LayoutElement>, shaderBytes:hl.Bytes, shaderSize:Int):Layout {
		return null;
	}
}
