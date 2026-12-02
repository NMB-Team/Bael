package bael.cursor;

import bael.Surface;
import bael.internal.SDLBindings;
import bael.internal.CursorPtr;

abstract Cursor(CursorPtr) {
	public static function create(surface:Surface, hotX:Int, hotY:Int):Cursor {
		return cast SDLBindings.cursorCreate(cast surface, hotX, hotY);
	}

	public static function createSystem(kind:CursorKind):Cursor {
		return cast SDLBindings.cursorCreateSystem(cast kind);
	}

	public inline function free() {
		destroy();
	}

	public inline function destroy() {
		SDLBindings.freeCursor(this);
		this = null;
	}

	public function set() {
		SDLBindings.setCursor(this);
	}

	public static inline function show(visible:Bool) {
		SDLBindings.showCursor(visible);
	}

	public static inline function isVisible():Bool {
		return SDLBindings.isCursorVisible();
	}
}
