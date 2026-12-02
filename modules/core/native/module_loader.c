#include "module_loader.h"
#include <SDL3/SDL.h>

typedef void* (*bael_primitive_resolver)(const char** signature);

typedef struct bael_module {
	struct bael_module* next;
	char* name;
	void* handle;
	bool load_attempted;
} bael_module;

typedef struct bael_primitive {
	struct bael_primitive* next;
	bael_module* module;
	char* name;
	void* function;
	const char* signature;
} bael_primitive;

static bael_module* bael_modules;
static bael_primitive* bael_primitives;

static void bael_primitive_not_loaded(void) {
	hl_error("The BAEL module primitive is not loaded");
}

static bael_module* bael_module_get(const char* name) {
	for (bael_module* module = bael_modules; module != nullptr; module = module->next) {
		if (SDL_strcmp(module->name, name) == 0)
			return module;
	}

	bael_module* module = SDL_malloc(sizeof(*module));
	module->next = bael_modules;
	module->name = SDL_strdup(name);
	module->handle = nullptr;
	module->load_attempted = false;
	bael_modules = module;

	return module;
}

void* bael_module_load(const char* name) {
	bael_module* module = bael_module_get(name);

	if (!module->load_attempted) {
		module->load_attempted = true;
		module->handle = SDL_LoadObject(name);
	}

	return module->handle;
}

void* bael_module_resolve(const char* module_name, const char* primitive_name, const char** signature) {
	bael_module* module = bael_module_get(module_name);

	for (bael_primitive* primitive = bael_primitives; primitive != nullptr; primitive = primitive->next) {
		if (primitive->module == module && SDL_strcmp(primitive->name, primitive_name) == 0) {
			*signature = primitive->signature;
			return primitive->function;
		}
	}

	bael_primitive* primitive = SDL_malloc(sizeof(*primitive));
	primitive->next = bael_primitives;
	primitive->module = module;
	primitive->name = SDL_strdup(primitive_name);
	primitive->function = (void*)&bael_primitive_not_loaded;
	primitive->signature = nullptr;
	bael_primitives = primitive;

	void* handle = bael_module_load(module_name);

	if (handle != nullptr) {
		size_t symbol_length = SDL_strlen(primitive_name) + sizeof("hlp_");
		char* symbol = SDL_malloc(symbol_length);
		SDL_snprintf(symbol, symbol_length, "hlp_%s", primitive_name);

		bael_primitive_resolver resolver = (bael_primitive_resolver)SDL_LoadFunction(handle, symbol);
		SDL_free(symbol);

		if (resolver != nullptr) {
			void* function = resolver(&primitive->signature);

			if (function != nullptr)
				primitive->function = function;
		}
	}

	SDL_ClearError();
	*signature = primitive->signature;
	return primitive->function;
}

void bael_modules_unload(void) {
	while (bael_primitives != nullptr) {
		bael_primitive* primitive = bael_primitives;
		bael_primitives = primitive->next;
		SDL_free(primitive->name);
		SDL_free(primitive);
	}

	while (bael_modules != nullptr) {
		bael_module* module = bael_modules;
		bael_modules = module->next;

		if (module->handle != nullptr)
			SDL_UnloadObject(module->handle);

		SDL_free(module->name);
		SDL_free(module);
	}
}
