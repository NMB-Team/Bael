#include "graphics_driver.h"
#include "bael_native.h"
#include "module_loader.h"
#include <SDL3/SDL.h>

static const char* bael_graphics_modules[BAEL_GRAPHICS_DRIVER_COUNT] = {
	nullptr, "opengl.bael", "vulkan.bael", "d3d11.bael", "d3d12.bael", "metal.bael", "webgpu.bael",
};

static bael_graphics_driver bael_selected_graphics_driver;

static bool bael_load_graphics_driver(bael_graphics_driver driver) {
	if (driver <= BAEL_GRAPHICS_NONE || driver >= BAEL_GRAPHICS_DRIVER_COUNT)
		return false;

	void* module = bael_module_load(bael_graphics_modules[driver]);
	if (module == nullptr)
		return false;

	if (driver == BAEL_GRAPHICS_METAL) {
		typedef bool (*is_available_fn)(void);
		is_available_fn is_available = (is_available_fn)SDL_LoadFunction(module, "bael_metal_is_available");
		return is_available != nullptr && is_available();
	}
	return true;
}

HL_PRIM int HL_NAME(select_graphics_driver)(int preferred, int supported) {
	static const bael_graphics_driver fallback_order[] = {
		BAEL_GRAPHICS_OPENGL,
		BAEL_GRAPHICS_VULKAN,
		BAEL_GRAPHICS_D3D11,
		BAEL_GRAPHICS_D3D12,
		BAEL_GRAPHICS_METAL,
		BAEL_GRAPHICS_WEBGPU,
	};

	if (preferred > BAEL_GRAPHICS_NONE && preferred < BAEL_GRAPHICS_DRIVER_COUNT
		&& (supported & (1 << preferred)) != 0 && bael_load_graphics_driver((bael_graphics_driver)preferred)) {
		SDL_ClearError();
		bael_selected_graphics_driver = (bael_graphics_driver)preferred;

		return preferred;
	}

	for (int i = 0; i < sizeof(fallback_order) / sizeof(fallback_order[0]); i++) {
		bael_graphics_driver driver = fallback_order[i];

		if (driver == preferred || (supported & (1 << driver)) == 0)
			continue;
		if (bael_load_graphics_driver(driver)) {
			SDL_ClearError();
			bael_selected_graphics_driver = driver;

			return driver;
		}
	}

	bael_selected_graphics_driver = BAEL_GRAPHICS_NONE;
	SDL_SetError("No BAEL graphics driver was found");

	return BAEL_GRAPHICS_NONE;
}
DEFINE_PRIM(_I32, select_graphics_driver, _I32 _I32);

static bool bael_postprocess_available(const char* module_name) {
	if (bael_selected_graphics_driver < BAEL_GRAPHICS_VULKAN || bael_selected_graphics_driver > BAEL_GRAPHICS_D3D12)
		return false;

	void* module = bael_module_load(module_name);

	if (module == nullptr) {
		SDL_ClearError();

		return false;
	}

	typedef void* (*resolver_type)(const char**);
	typedef bool (*supported_type)(int);

	resolver_type resolver = (resolver_type)SDL_LoadFunction(module, "hlp_is_backend_supported");
	const char* signature = nullptr;
	supported_type supported = resolver == nullptr ? nullptr : (supported_type)resolver(&signature);
	bool available = supported != nullptr && supported(bael_selected_graphics_driver);
	SDL_ClearError();

	return available;
}

HL_PRIM bool HL_NAME(is_dlss_available)() {
	return bael_postprocess_available("dlss.bael");
}
DEFINE_PRIM(_BOOL, is_dlss_available, _NO_ARG);

HL_PRIM bool HL_NAME(is_fsr_available)() {
	return bael_postprocess_available("fsr.bael");
}
DEFINE_PRIM(_BOOL, is_fsr_available, _NO_ARG);
