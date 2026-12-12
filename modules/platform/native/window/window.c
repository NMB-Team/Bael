#include "platform_internal.h"
#include "native_window.h"
#include <float.h>

#ifdef HL_WIN_DESKTOP
#undef _GUID
#include <windows.h>
#include "windows/borderless.h"
#include "windows/icon.h"
#include "windows/theme.h"
#endif

typedef enum {
	BAEL_WINDOWED,
	BAEL_FULLSCREEN_EXCLUSIVE,
	BAEL_FULLSCREEN_WINDOWED,
	BAEL_FULLSCREEN_DESKTOP,
} bael_fullscreen_mode;

static bael_fullscreen_mode fullscreen_mode_from_int(int mode) {
	switch (mode) {
		case 1:
			return BAEL_FULLSCREEN_EXCLUSIVE;
		case 2:
			return BAEL_FULLSCREEN_WINDOWED;
		case 3:
			return BAEL_FULLSCREEN_DESKTOP;
		default:
			return BAEL_WINDOWED;
	}
}

static void sync_window_state(SDL_Window* window) {
#if SDL_VERSION_ATLEAST(3, 2, 0)
	SDL_SyncWindow(window);
#endif
}

#ifdef BAEL_BUILD_TESTS
static int64_t last_window_flags;

HL_PRIM int64_t HL_NAME(test_last_window_flags)(void) {
	return last_window_flags;
}
DEFINE_PRIM(_I64, test_last_window_flags, _NO_ARG);
#endif

#define BAEL_WINDOW_NO_ACTIVATE INT64_C(0x08000000)
#define BAEL_WINDOW_BACKGROUND "bael.background"

static void show_background_window(SDL_Window* window) {
#ifdef HL_WIN_DESKTOP
	HWND wnd = (HWND)SDL_GetPointerProperty(SDL_GetWindowProperties(window), SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr);
	HWND foreground = GetForegroundWindow();
	LONG_PTR style = GetWindowLongPtr(wnd, GWL_EXSTYLE);
	SetWindowLongPtr(wnd, GWL_EXSTYLE, style | WS_EX_NOACTIVATE);
#endif
	const char* activate = SDL_GetHint(SDL_HINT_WINDOW_ACTIVATE_WHEN_SHOWN);
	char* previous = activate ? SDL_strdup(activate) : nullptr;
	SDL_SetHint(SDL_HINT_WINDOW_ACTIVATE_WHEN_SHOWN, "0");
	SDL_ShowWindow(window);

	if (previous) {
		SDL_SetHint(SDL_HINT_WINDOW_ACTIVATE_WHEN_SHOWN, previous);
		SDL_free(previous);
	} else {
		SDL_ResetHint(SDL_HINT_WINDOW_ACTIVATE_WHEN_SHOWN);
	}

#ifdef HL_WIN_DESKTOP
	SetWindowLongPtr(wnd, GWL_EXSTYLE, style);
	SetWindowPos(wnd, foreground ? foreground : HWND_BOTTOM, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW);
#endif
}

HL_PRIM SDL_Window* HL_NAME(win_create_ex)(int x, int y, int width, int height, int64_t flags) {
	bool background = (flags & BAEL_WINDOW_NO_ACTIVATE) != 0;
	SDL_WindowFlags window_flags = (SDL_WindowFlags)(flags & ~BAEL_WINDOW_NO_ACTIVATE);
	bool hidden = (window_flags & SDL_WINDOW_HIDDEN) != 0;
	if (background)
		window_flags |= SDL_WINDOW_HIDDEN;
#ifdef BAEL_BUILD_TESTS
	last_window_flags = flags;
#endif
#ifdef HL_MOBILE
	SDL_Window* window = SDL_CreateWindow("", width, height, SDL_WINDOW_BORDERLESS | window_flags);
#else
	SDL_PropertiesID properties = SDL_CreateProperties();

	if (properties == 0)
		return nullptr;

	SDL_SetStringProperty(properties, SDL_PROP_WINDOW_CREATE_TITLE_STRING, "");
	SDL_SetNumberProperty(properties, SDL_PROP_WINDOW_CREATE_WIDTH_NUMBER, width);
	SDL_SetNumberProperty(properties, SDL_PROP_WINDOW_CREATE_HEIGHT_NUMBER, height);
	SDL_SetNumberProperty(properties, SDL_PROP_WINDOW_CREATE_X_NUMBER, x);
	SDL_SetNumberProperty(properties, SDL_PROP_WINDOW_CREATE_Y_NUMBER, y);
	SDL_SetNumberProperty(properties, SDL_PROP_WINDOW_CREATE_FLAGS_NUMBER, (Sint64)window_flags);

	SDL_Window* window = SDL_CreateWindowWithProperties(properties);
	SDL_DestroyProperties(properties);
#endif
	if (window == nullptr)
		return nullptr;

	SDL_SetBooleanProperty(SDL_GetWindowProperties(window), BAEL_WINDOW_BACKGROUND, background);
	if (background && !hidden)
		show_background_window(window);

#ifdef HL_WIN
	if (!background && !hidden && !(SDL_GetWindowFlags(window) & SDL_WINDOW_INPUT_FOCUS)) {
		SDL_HideWindow(window);
		SDL_ShowWindow(window);
	}

	if (!background && !hidden)
		SDL_RaiseWindow(window);
#endif

#ifndef HL_ANDROID
	SDL_StartTextInput(window);
#endif
	return window;
}
DEFINE_PRIM(TWIN, win_create_ex, _I32 _I32 _I32 _I32 _I64);

HL_PRIM SDL_Window* HL_NAME(win_create)(int width, int height) {
	return HL_NAME(win_create_ex)(SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, width, height, 0);
}
DEFINE_PRIM(TWIN, win_create, _I32 _I32);

HL_PRIM bool HL_NAME(win_set_fullscreen)(SDL_Window* window, int mode) {
	bael_fullscreen_mode requested_mode = fullscreen_mode_from_int(mode);
#ifdef HL_WIN_DESKTOP
	if (!bael_windows_prepare_fullscreen(window, mode))
		return false;
#endif
	if (requested_mode == BAEL_WINDOWED) {
		bool result = SDL_SetWindowFullscreen(window, false);

		if (result) {
			sync_window_state(window);
			SDL_SetWindowFullscreenMode(window, nullptr);
#ifdef HL_WIN_DESKTOP
			bael_apply_restored_aspect_ratio(window);
#endif
		}

		return result;
	}

	if (requested_mode == BAEL_FULLSCREEN_EXCLUSIVE) {
		const SDL_DisplayMode* fullscreen_mode = SDL_GetWindowFullscreenMode(window);

		if (fullscreen_mode == nullptr) {
			SDL_DisplayID display = bael_display_for_window(window);
			fullscreen_mode = SDL_GetDesktopDisplayMode(display);

			if (fullscreen_mode != nullptr)
				SDL_SetWindowFullscreenMode(window, fullscreen_mode);
		}

		bool result = SDL_SetWindowFullscreen(window, true);

		if (result)
			sync_window_state(window);

		return result;
	}

	if (requested_mode == BAEL_FULLSCREEN_WINDOWED) {
#ifdef HL_WIN_DESKTOP
		return bael_windows_set_borderless_fixed(window);
#else
		// alias to desktop fullscreen
		// TODO: add native X11 EWMH support
		SDL_SetWindowFullscreenMode(window, nullptr);

		return SDL_SetWindowFullscreen(window, true);
#endif
	}

	SDL_SetWindowFullscreenMode(window, nullptr);

	return SDL_SetWindowFullscreen(window, true);
}
DEFINE_PRIM(_BOOL, win_set_fullscreen, TWIN _I32);

HL_PRIM bool HL_NAME(win_set_display_mode)(SDL_Window* window, int width, int height, double refresh_rate) {
	SDL_DisplayMode mode;
	SDL_DisplayID display = bael_display_for_window(window);

	if (!SDL_GetClosestFullscreenDisplayMode(display, width, height, (float)refresh_rate, true, &mode)) {
		return false;
	}

	bool result = SDL_SetWindowFullscreenMode(window, &mode);

	if (result)
		sync_window_state(window);

	return result;
}
DEFINE_PRIM(_BOOL, win_set_display_mode, TWIN _I32 _I32 _F64);

HL_PRIM int HL_NAME(win_display_handle)(SDL_Window* window) {
	return bael_display_index_from_id(bael_display_for_window(window));
}
DEFINE_PRIM(_I32, win_display_handle, TWIN);

HL_PRIM bool HL_NAME(win_get_native_window_info)(SDL_Window* window, int* type, int64_t* display, int64_t* handle, int64_t* extra) {
	if (window == nullptr || type == nullptr || display == nullptr || handle == nullptr || extra == nullptr)
		return false;

	bael_native_window info;

	if (!bael_get_native_window(window, &info))
		return false;

	*type = (int)info.type;
	*display = 0;
	*handle = 0;
	*extra = 0;

	switch (info.type) {
		case BAEL_NATIVE_WIN32:
			*handle = (int64_t)(uintptr_t)info.win32.window;
			*extra = (int64_t)(uintptr_t)info.win32.instance;
			break;
		case BAEL_NATIVE_COCOA:
			*handle = (int64_t)(uintptr_t)info.cocoa.window;
			break;
		case BAEL_NATIVE_X11:
			*display = (int64_t)(uintptr_t)info.x11.display;
			*handle = (int64_t)info.x11.window;
			break;
		case BAEL_NATIVE_WAYLAND:
			*display = (int64_t)(uintptr_t)info.wayland.display;
			*handle = (int64_t)(uintptr_t)info.wayland.surface;
			break;
		case BAEL_NATIVE_ANDROID:
			*handle = (int64_t)(uintptr_t)info.android.window;
			break;
		default:
			return false;
	}

	return true;
}
DEFINE_PRIM(_BOOL, win_get_native_window_info, TWIN _REF(_I32) _REF(_I64) _REF(_I64) _REF(_I64));

HL_PRIM void HL_NAME(win_set_title)(SDL_Window* window, vbyte* title) {
	SDL_SetWindowTitle(window, (char*)title);
}
DEFINE_PRIM(_VOID, win_set_title, TWIN _BYTES);

HL_PRIM void HL_NAME(win_set_icon)(SDL_Window* window, SDL_Surface* surface) {
#ifdef HL_WIN_DESKTOP
	bael_windows_set_icon(window, surface);
#else
	SDL_SetWindowIcon(window, surface);
#endif
}
DEFINE_PRIM(_VOID, win_set_icon, TWIN _SURF);

HL_PRIM void HL_NAME(win_set_position)(SDL_Window* window, int x, int y) {
	SDL_SetWindowPosition(window, x, y);
}
DEFINE_PRIM(_VOID, win_set_position, TWIN _I32 _I32);

HL_PRIM void HL_NAME(win_get_position)(SDL_Window* window, int* x, int* y) {
	SDL_GetWindowPosition(window, x, y);
}
DEFINE_PRIM(_VOID, win_get_position, TWIN _REF(_I32) _REF(_I32));

HL_PRIM void HL_NAME(win_center)(SDL_Window* window, bool primary) {
	SDL_DisplayID display = primary ? SDL_GetPrimaryDisplay() : bael_display_for_window(window);
	int centered = SDL_WINDOWPOS_CENTERED_DISPLAY(display);
	SDL_SetWindowPosition(window, centered, centered);
}
DEFINE_PRIM(_VOID, win_center, TWIN _BOOL);

HL_PRIM void HL_NAME(win_set_size)(SDL_Window* window, int width, int height) {
	SDL_SetWindowSize(window, width, height);
}
DEFINE_PRIM(_VOID, win_set_size, TWIN _I32 _I32);

HL_PRIM bool HL_NAME(win_set_aspect_ratio)(SDL_Window* window, double min_aspect, double max_aspect) {
	if (!(min_aspect >= 0.0 && min_aspect <= FLT_MAX && max_aspect >= 0.0 && max_aspect <= FLT_MAX))
		return SDL_SetError("Aspect ratio limits must be finite and nonnegative");

	if (max_aspect > 0.0 && min_aspect > max_aspect)
		return SDL_SetError("Minimum aspect ratio exceeds maximum aspect ratio");

	float min_ratio = (float)min_aspect;
	float max_ratio = (float)max_aspect;
	if ((min_aspect > 0.0 && min_ratio == 0.0f) || (max_aspect > 0.0 && max_ratio == 0.0f))
		return SDL_SetError("Aspect ratio limit is too small");

#ifdef HL_WIN_DESKTOP
	if (window != nullptr && bael_windows_defer_aspect_ratio(window, min_ratio, max_ratio))
		return true;
#endif

	return SDL_SetWindowAspectRatio(window, min_ratio, max_ratio);
}
DEFINE_PRIM(_BOOL, win_set_aspect_ratio, TWIN _F64 _F64);

#ifdef HL_WIN_DESKTOP
void bael_apply_restored_aspect_ratio(SDL_Window* window) {
	if (window == nullptr || (SDL_GetWindowFlags(window) & (SDL_WINDOW_FULLSCREEN | SDL_WINDOW_MAXIMIZED | SDL_WINDOW_MINIMIZED)))
		return;

	float min_aspect, max_aspect;
	if (!SDL_GetWindowAspectRatio(window, &min_aspect, &max_aspect) || (min_aspect == 0.0f && max_aspect == 0.0f))
		return;

	int width, height;
	if (SDL_GetWindowSize(window, &width, &height) &&
	    ((min_aspect > 0.0f && width + 1.0f < height * min_aspect) ||
	     (max_aspect > 0.0f && width - 1.0f > height * max_aspect))) {
		// windows sdl keeps the limits but discards the deferred resize
		SDL_SetWindowAspectRatio(window, min_aspect, max_aspect);
	}
}
#endif

HL_PRIM void HL_NAME(win_set_min_size)(SDL_Window* window, int width, int height) {
	SDL_SetWindowMinimumSize(window, width, height);
}
DEFINE_PRIM(_VOID, win_set_min_size, TWIN _I32 _I32);

HL_PRIM void HL_NAME(win_set_max_size)(SDL_Window* window, int width, int height) {
	SDL_SetWindowMaximumSize(window, width, height);
}
DEFINE_PRIM(_VOID, win_set_max_size, TWIN _I32 _I32);

HL_PRIM bool HL_NAME(win_maximized)(SDL_Window* win) {
	SDL_WindowFlags flags = SDL_GetWindowFlags(win);

	return (flags & SDL_WINDOW_MAXIMIZED) != 0;
}
DEFINE_PRIM(_BOOL, win_maximized, TWIN);

HL_PRIM void HL_NAME(win_set_maximized)(SDL_Window* win, bool maximize) {
#ifdef HL_WIN_DESKTOP
	HWND wnd = (HWND)SDL_GetPointerProperty(SDL_GetWindowProperties(win), SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr);
	HWND foreground = GetForegroundWindow();
	bool inactive = SDL_GetBooleanProperty(SDL_GetWindowProperties(win), BAEL_WINDOW_BACKGROUND, false) && foreground && foreground != wnd;
	LONG_PTR style = GetWindowLongPtr(wnd, GWL_EXSTYLE);
	if (inactive)
		SetWindowLongPtr(wnd, GWL_EXSTYLE, style | WS_EX_NOACTIVATE);
#endif
	if (maximize)
		SDL_MaximizeWindow(win);
	else
		SDL_RestoreWindow(win);

#ifdef HL_WIN_DESKTOP
	if (inactive) {
		SetWindowLongPtr(wnd, GWL_EXSTYLE, style);
		if (GetForegroundWindow() == wnd)
			SetForegroundWindow(foreground);
		SetWindowPos(wnd, foreground, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
	}
#endif
}
DEFINE_PRIM(_VOID, win_set_maximized, TWIN _BOOL);

HL_PRIM void HL_NAME(win_get_pixel_size)(SDL_Window* window, int* width, int* height) {
	SDL_GetWindowSizeInPixels(window, width, height);
}
DEFINE_PRIM(_VOID, win_get_pixel_size, TWIN _REF(_I32) _REF(_I32));

HL_PRIM void HL_NAME(win_get_size)(SDL_Window* window, int* width, int* height) {
	SDL_GetWindowSize(window, width, height);
}
DEFINE_PRIM(_VOID, win_get_size, TWIN _REF(_I32) _REF(_I32));

HL_PRIM void HL_NAME(win_get_min_size)(SDL_Window* window, int* width, int* height) {
	SDL_GetWindowMinimumSize(window, width, height);
}
DEFINE_PRIM(_VOID, win_get_min_size, TWIN _REF(_I32) _REF(_I32));

HL_PRIM void HL_NAME(win_get_max_size)(SDL_Window* window, int* width, int* height) {
	SDL_GetWindowMaximumSize(window, width, height);
}
DEFINE_PRIM(_VOID, win_get_max_size, TWIN _REF(_I32) _REF(_I32));

HL_PRIM double HL_NAME(win_get_display_scale)(SDL_Window* window) {
	return SDL_GetWindowDisplayScale(window);
}
DEFINE_PRIM(_F64, win_get_display_scale, TWIN);

HL_PRIM double HL_NAME(win_get_opacity)(SDL_Window* window) {
	return SDL_GetWindowOpacity(window);
}
DEFINE_PRIM(_F64, win_get_opacity, TWIN);

HL_PRIM bool HL_NAME(win_set_opacity)(SDL_Window* window, double opacity) {
	return SDL_SetWindowOpacity(window, (float)opacity);
}
DEFINE_PRIM(_BOOL, win_set_opacity, TWIN _F64);

HL_PRIM bool HL_NAME(win_set_dark_mode)(SDL_Window* window, bool enabled) {
#ifdef HL_WIN_DESKTOP
	return bael_windows_set_dark_mode(window, enabled);
#else
	(void)window;
	(void)enabled;

	return false;
#endif
}
DEFINE_PRIM(_BOOL, win_set_dark_mode, TWIN _BOOL);

HL_PRIM void HL_NAME(win_resize)(SDL_Window* window, int mode) {
	switch (mode) {
		case 0:
			SDL_MaximizeWindow(window);
			break;
		case 1:
			SDL_MinimizeWindow(window);
			break;
		case 2:
			SDL_RestoreWindow(window);
			break;
		case 3:
			if (SDL_GetBooleanProperty(SDL_GetWindowProperties(window), BAEL_WINDOW_BACKGROUND, false))
				show_background_window(window);
			else
				SDL_ShowWindow(window);
			break;
		case 4:
			SDL_HideWindow(window);
			break;
		default:
			break;
	}
}
DEFINE_PRIM(_VOID, win_resize, TWIN _I32);

HL_PRIM void HL_NAME(win_raise)(SDL_Window* window) {
	SDL_RaiseWindow(window);
}
DEFINE_PRIM(_VOID, win_raise, TWIN);

HL_PRIM bool HL_NAME(win_set_always_on_top)(SDL_Window* window, bool enabled) {
	return SDL_SetWindowAlwaysOnTop(window, enabled);
}
DEFINE_PRIM(_BOOL, win_set_always_on_top, TWIN _BOOL);

HL_PRIM int HL_NAME(win_get_id)(SDL_Window* window) {
	return SDL_GetWindowID(window);
}
DEFINE_PRIM(_I32, win_get_id, TWIN);

HL_PRIM void HL_NAME(window_destroy)(SDL_Window* window) {
#ifdef HL_WIN_DESKTOP
	bael_windows_cleanup_icons(window);
	bael_windows_cleanup_borderless(window);
#endif
	SDL_DestroyWindow(window);
}
DEFINE_PRIM(_VOID, window_destroy, TWIN);

HL_PRIM const char* HL_NAME(win_error)() {
	return SDL_GetError();
}
DEFINE_PRIM(_BYTES, win_error, _NO_ARG);
