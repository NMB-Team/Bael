package bael.dlss.resource;

import bael.postprocess.TextureResource;

@:keep @:struct
class DLSSResource {
	public var res:TextureResource;
	public var width:Int;
	public var height:Int;
	public var type:DLSSBufferType;
	public var lifecycle:DLSSResourceLifecycle;

	public function new() {}
}
