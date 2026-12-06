#include "borderless.h"
#include <SDL3/SDL.h>
#include <stdlib.h>
#include <windows.h>

#define BAEL_BORDERLESS_SAVE_PROPERTY "bael.borderless_save"

typedef struct {
	WINDOWPLACEMENT placement;
	LONG style;
	bool aspect_ratio_pending;
	float min_aspect;
	float max_aspect;
} bael_saved_window;

static HWND get_native_window(SDL_Window* window) {
	return (HWND)SDL_GetPointerProperty(SDL_GetWindowProperties(window), SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr);
}

bool bael_windows_prepare_fullscreen(SDL_Window* window, int mode) {
	SDL_PropertiesID properties = SDL_GetWindowProperties(window);
	bael_saved_window* saved = (bael_saved_window*)SDL_GetPointerProperty(properties, BAEL_BORDERLESS_SAVE_PROPERTY, nullptr);
	HWND native = get_native_window(window);

	if (native == nullptr)
		return false;

	// mode == 2 means we're ENTERING WindowedFullscreen, so nothing should be restored yet
	if (saved == nullptr || mode == 2)
		return true;

	SetWindowLong(native, GWL_STYLE, saved->style);

	WINDOWPLACEMENT placement = saved->placement;
	placement.length = sizeof(WINDOWPLACEMENT);

	SetWindowPlacement(native, &placement);

	SetWindowPos(native, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_FRAMECHANGED | SWP_SHOWWINDOW);

	SDL_SetPointerProperty(properties, BAEL_BORDERLESS_SAVE_PROPERTY, nullptr);
	if (saved->aspect_ratio_pending)
		SDL_SetWindowAspectRatio(window, saved->min_aspect, saved->max_aspect);

	free(saved);

	return true;
}

bool bael_windows_defer_aspect_ratio(SDL_Window* window, float min_aspect, float max_aspect) {
	SDL_PropertiesID properties = SDL_GetWindowProperties(window);
	bael_saved_window* saved = (bael_saved_window*)SDL_GetPointerProperty(properties, BAEL_BORDERLESS_SAVE_PROPERTY, nullptr);
	if (saved == nullptr)
		return false;

	// sdl sees this fullscreen mode as windowed and would resize it immediately
	saved->aspect_ratio_pending = true;
	saved->min_aspect = min_aspect;
	saved->max_aspect = max_aspect;
	return true;
}

bool bael_windows_set_borderless_fixed(SDL_Window* window) {
	SDL_PropertiesID properties = SDL_GetWindowProperties(window);
	bael_saved_window* saved = (bael_saved_window*)SDL_GetPointerProperty(properties, BAEL_BORDERLESS_SAVE_PROPERTY, nullptr);
	HWND native = get_native_window(window);

	if (native == nullptr)
		return false;

	HMONITOR monitor = MonitorFromWindow(native, MONITOR_DEFAULTTONEAREST);
	MONITORINFO monitor_info = { sizeof(monitor_info) };

	if (!GetMonitorInfo(monitor, &monitor_info))
		return false;

	if (saved == nullptr) {
		saved = (bael_saved_window*)malloc(sizeof(*saved));

		if (saved == nullptr)
			return false;

		saved->placement.length = sizeof(WINDOWPLACEMENT);

		if (!GetWindowPlacement(native, &saved->placement)) {
			free(saved);

			return false;
		}

		saved->style = GetWindowLong(native, GWL_STYLE);
		saved->aspect_ratio_pending = false;
		SDL_SetPointerProperty(properties, BAEL_BORDERLESS_SAVE_PROPERTY, saved);
	}

	SDL_SetWindowFullscreen(window, false);

	if (IsZoomed(native))
		ShowWindow(native, SW_RESTORE);

	SetWindowLong(native, GWL_STYLE, WS_POPUP | WS_VISIBLE);
	SetWindowPos(native, nullptr, monitor_info.rcMonitor.left, monitor_info.rcMonitor.top, monitor_info.rcMonitor.right - monitor_info.rcMonitor.left, monitor_info.rcMonitor.bottom - monitor_info.rcMonitor.top + 2,
	             SWP_NOOWNERZORDER | SWP_FRAMECHANGED | SWP_SHOWWINDOW);

	return true;
}

void bael_windows_cleanup_borderless(SDL_Window* window) {
	SDL_PropertiesID properties = SDL_GetWindowProperties(window);
	bael_saved_window* saved = (bael_saved_window*)SDL_GetPointerProperty(properties, BAEL_BORDERLESS_SAVE_PROPERTY, nullptr);

	if (saved != nullptr) {
		free(saved);
		SDL_SetPointerProperty(properties, BAEL_BORDERLESS_SAVE_PROPERTY, nullptr);
	}
}
