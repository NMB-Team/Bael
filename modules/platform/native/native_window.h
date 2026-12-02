#pragma once

#include <stdint.h>

#if defined(_WIN32)
#if defined(BAEL_PLATFORM_BUILD)
#define BAEL_PLATFORM_API __declspec(dllexport)
#else
#define BAEL_PLATFORM_API __declspec(dllimport)
#endif
#else
#define BAEL_PLATFORM_API __attribute__((visibility("default")))
#endif

typedef enum {
	BAEL_NATIVE_UNKNOWN,
	BAEL_NATIVE_WIN32,
	BAEL_NATIVE_COCOA,
	BAEL_NATIVE_X11,
	BAEL_NATIVE_WAYLAND,
	BAEL_NATIVE_ANDROID,
} bael_native_window_type;

typedef struct {
	bael_native_window_type type;
	union {
		struct {
			void* window;
			void* instance;
		} win32;
		struct {
			void* window;
		} cocoa;
		struct {
			void* display;
			uint64_t window;
		} x11;
		struct {
			void* display;
			void* surface;
		} wayland;
		struct {
			void* window;
		} android;
	};
} bael_native_window;

#ifdef __cplusplus
extern "C" {
#endif

BAEL_PLATFORM_API bool bael_get_native_window(void* window, bael_native_window* out);

BAEL_PLATFORM_API void* bael_gl_create_context(void* window);
BAEL_PLATFORM_API bool bael_gl_swap_window(void* window);
BAEL_PLATFORM_API bool bael_gl_make_current(void* window, void* context);
BAEL_PLATFORM_API void* bael_gl_current_context(void);
BAEL_PLATFORM_API bool bael_gl_context_current(void* window, void* context);
BAEL_PLATFORM_API bool bael_gl_context_error(const char* message);
BAEL_PLATFORM_API void bael_gl_destroy_context(void* context);
BAEL_PLATFORM_API bool bael_gl_configure(int major, int minor, int depth, int stencil, int flags, int samples);
BAEL_PLATFORM_API const char* bael_gl_get_context_info(void);
BAEL_PLATFORM_API bool bael_gl_set_swap_interval(int interval);
BAEL_PLATFORM_API void* bael_gl_get_proc_address(const char* name);

BAEL_PLATFORM_API bool bael_get_cache_directory(char* path, int capacity);

BAEL_PLATFORM_API bool bael_metal_create_view(void* window, void** view, void** layer);
BAEL_PLATFORM_API void bael_metal_destroy_view(void* view);
BAEL_PLATFORM_API bool bael_metal_get_pixel_size(void* window, int* width, int* height);
// Diagnostic bits: focused=1, occluded=2, hidden=4, minimized=8.
BAEL_PLATFORM_API int bael_metal_window_state(void* window);

BAEL_PLATFORM_API bool bael_vulkan_create_surface(void* window, void* instance, uint64_t* surface);

#ifdef __cplusplus
}
#endif
