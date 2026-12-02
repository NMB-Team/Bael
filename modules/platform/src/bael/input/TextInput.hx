package bael.input;

import bael.internal.SDLBindings;

class TextInput {
	public static inline function isShown():Bool {
		return SDLBindings.isTextInputShown();
	}
}
