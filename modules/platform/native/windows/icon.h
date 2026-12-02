#pragma once

#include <SDL3/SDL_video.h>

bool bael_windows_set_icon(SDL_Window* window, SDL_Surface* surface);
void bael_windows_cleanup_icons(SDL_Window* window);
