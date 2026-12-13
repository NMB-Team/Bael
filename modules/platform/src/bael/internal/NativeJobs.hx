package bael.internal;

@:noDoc
@:noCompletion
@:allow(hxd.Pixels)
@:allow(h2d.SpriteBatch)
@:allow(hxd.System)
@:allow(h3d.scene.World)
class NativeJobs {
	static final workers = readWorkers();

	static function readWorkers():Int {
		final setting = Sys.getEnv("BAEL_JOB_WORKERS");
		final value = setting == null ? null : Std.parseInt(setting);
		return value != null && value >= 0 && value <= 63 ? value : -1;
	}

	@:hlNative("bael", "stop_native_jobs")
	static function stop():Void {}

	@:hlNative("bael", "cull_world_boxes")
	static function cullWorldBoxes(bytes:hl.Bytes, length:Int, count:Int, checkNearFar:Bool, workers:Int):Bool {
		return false;
	}

	@:hlNative("bael", "world_cull_kernels")
	static function worldCullKernels():Int {
		return 1;
	}

	@:hlNative("bael", "cull_world_boxes_soa")
	static function cullWorldBoxesSoa(bytes:hl.Bytes, length:Int, count:Int, checkNearFar:Bool, workers:Int, implementation:Int):Bool {
		return false;
	}

	@:hlNative("bael", "build_sprite_geometry")
	static function buildSpriteGeometry(buffer:hl.Bytes, size:Int, count:Int, workers:Int):Void {
		throw "Bael was built without native sprite geometry";
	}

	@:hlNative("bael", "pack_sprite_instances")
	static function packSpriteInstances(source:hl.Bytes, sourceFloats:Int, selection:hl.Bytes, count:Int,
			output:hl.Bytes, stride:Int):Bool {
		return false;
	}

	@:hlNative("bael", "select_sprite_instances")
	static function selectSpriteInstances(order:hl.Bytes, start:Int, end:Int, textures:hl.Bytes, bounds:hl.Bytes,
			selected:hl.Bytes, blocks:hl.Bytes, left:Float, right:Float, top:Float, bottom:Float):Int {
		return -1;
	}

	@:hlNative("bael", "decode_dxt_jobs")
	static function decodeDxt(input:hl.Bytes, length:Int, offset:Int, output:hl.Bytes, outputLength:Int, width:Int, height:Int, format:Int, workers:Int):Bool {
		return false;
	}
}
