#define HL_NAME(n) bael_opengl_##n
#include <hl.h>
#include "native_window.h"

#define TWIN _ABSTRACT(bael_window)
#define TGL _ABSTRACT(bael_gl)

void* bael_gl_new_context(void* window);
bool bael_gl_activate_context(void* window, void* context);
bool bael_gl_delete_context(void* context);

HL_PRIM void* HL_NAME(win_get_glcontext)(void* window) {
	return bael_gl_new_context(window);
}

HL_PRIM bool HL_NAME(win_swap_window)(void* window) {
	return bael_gl_swap_window(window);
}

HL_PRIM bool HL_NAME(win_render_to)(void* window, void* context) {
	return bael_gl_activate_context(window, context);
}

HL_PRIM bool HL_NAME(gl_options)(int major, int minor, int depth, int stencil, int flags, int samples) {
	return bael_gl_configure(major, minor, depth, stencil, flags, samples);
}

HL_PRIM const char* HL_NAME(gl_context_info)() {
	return bael_gl_get_context_info();
}

HL_PRIM bool HL_NAME(set_swap_interval)(int interval) {
	return bael_gl_set_swap_interval(interval);
}

HL_PRIM void HL_NAME(gl_context_destroy)(void* context) {
	if (!bael_gl_delete_context(context)) hl_error("Could not destroy OpenGL context: it is current on another thread");
}

DEFINE_PRIM(_BOOL, gl_options, _I32 _I32 _I32 _I32 _I32 _I32);
DEFINE_PRIM(_BYTES, gl_context_info, _NO_ARG);
DEFINE_PRIM(_BOOL, set_swap_interval, _I32);
DEFINE_PRIM(_VOID, gl_context_destroy, TGL);
DEFINE_PRIM(TGL, win_get_glcontext, TWIN);
DEFINE_PRIM(_BOOL, win_swap_window, TWIN);
DEFINE_PRIM(_BOOL, win_render_to, TWIN TGL);
