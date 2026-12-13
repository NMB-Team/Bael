package bael.opengl.resource;

import bael.opengl.resource.Textures.Texture;

typedef TextureFence = hl.Abstract<"gl_texture_fence">;

@:hlNative("bael", "opengl_gl_")
class BindlessTextures {
	public static function supportsBindlessTextures():Bool return false;

	@:hlNative("bael", "opengl_gl_create_texture_view_2d")
	public static function createTextureView2D(src:Texture, format:Int, firstMip:Int, levels:Int):Texture return null;

	public static function makeTextureResident(view:Texture):hl.I64 return 0;

	public static function makeTextureNonResident(handle:hl.I64) {}

	public static function createTextureRetirementFence():TextureFence return null;

	public static function completeTextureRetirementFence(fence:TextureFence, wait:Bool):Bool return false;
}
