package bael.internal;

class NativeCast {
	public static inline function unsafeCastTo<T, R>(v:T):R {
		#if (haxe_ver < 5)
		var arr = new hl.NativeArray<T>(1);
		arr[0] = v;
		return (cast arr : hl.NativeArray<R>)[0];
		#else
		return hl.Api.unsafeCast(v);
		#end
	}
}
