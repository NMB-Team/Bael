#pragma once

#include "bael_native.h"
#include <SDL3/SDL.h>
#include <SDL3/SDL_gamepad.h>
#include <stdint.h>
#include <string.h>

#ifndef SDL_MAJOR_VERSION
#error "SDL3 SDK not found"
#endif

#define TWIN _ABSTRACT(bael_window)
#define TGL _ABSTRACT(bael_gl)
#define _SURF _ABSTRACT(bael_surface)

typedef enum {
	Quit,
	MouseMove,
	MouseLeave,
	MouseDown,
	MouseUp,
	MouseWheel,
	WindowState,
	KeyDown,
	KeyUp,
	TextInput,
	GControllerAdded = 100,
	GControllerRemoved,
	GControllerDown,
	GControllerUp,
	GControllerAxis,
	TouchDown = 200,
	TouchUp,
	TouchMove,
	TouchCanceled,
	JoystickAxisMotion = 300,
	JoystickBallMotion,
	JoystickHatMotion,
	JoystickButtonDown,
	JoystickButtonUp,
	JoystickAdded,
	JoystickRemoved,
	DropStart = 400,
	DropFile,
	DropText,
	DropEnd,
	KeyMapChanged = 500,
	PenProximityIn = 600,
	PenProximityOut,
	PenDown,
	PenUp,
	PenMove,
	PenButtonDown,
	PenButtonUp,
	PenAxis,
} bael_event_type;

typedef enum {
	Show,
	Hide,
	Expose,
	Move,
	Resize,
	Minimize,
	Maximize,
	Restore,
	Enter,
	Leave,
	Focus,
	Blur,
	Close,
	PixelResize,
} bael_window_state_change;

typedef struct {
	hl_type* t;
	bael_event_type type;
	int mouseX;
	int mouseY;
	int mouseXRel;
	int mouseYRel;
	int button;
	int wheelDelta;
	bael_window_state_change state;
	int keyCode;
	int scanCode;
	int modifier;
	bool keyRepeat;
	int reference;
	int value;
	int __unused;
	int window;
	vbyte* dropFile;
	uchar* inputChar;
	int64_t timestamp;
	int64_t touchId;
	int64_t fingerId;
	double touchX;
	double touchY;
	double touchDX;
	double touchDY;
	double pressure;
	int penId;
	int penState;
	double penX;
	double penY;
	int penAxis;
	double penValue;
	bool penEraser;
} bael_event;

extern bool bael_hint_window_grab_keyboard;

enum { EVENT_READY = 1, EVENT_DEFERRED = 2 };

void bael_set_event_watch(vclosure* callback, bael_event* event, bool queued);
bool bael_in_event_watch(void);
bool bael_translate_event(const SDL_Event* source, bael_event* destination);
int bael_take_queued_event(bael_event* target, bael_event* deferred, bool (*should_defer)(void));
SDL_DisplayID bael_display_id_from_index(int index);
SDL_DisplayID bael_display_for_window(SDL_Window* window);
int bael_display_index_from_id(SDL_DisplayID display);
#ifdef HL_WIN_DESKTOP
void bael_apply_restored_aspect_ratio(SDL_Window* window);
#endif
void bael_tray_clear_callbacks(void);
bool bael_tray_has_callbacks(void);
