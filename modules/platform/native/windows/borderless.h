#pragma once

#include <SDL3/SDL_video.h>

bool bael_windows_prepare_fullscreen(SDL_Window* window, int mode);
bool bael_windows_set_borderless_fixed(SDL_Window* window);
void bael_windows_cleanup_borderless(SDL_Window* window);
