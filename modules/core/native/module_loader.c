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

static bael_module* bael_persistent_modules;
static bael_primitive* bael_persistent_primitives;
static void* bael_persistent_mutex;

static SDL_Mutex* bael_persistent_lock(void) {
	SDL_Mutex* mutex = SDL_GetAtomicPointer(&bael_persistent_mutex);
	if (mutex == nullptr) {
		mutex = SDL_CreateMutex();
		if (mutex == nullptr)
			return nullptr;
		if (!SDL_CompareAndSwapAtomicPointer(&bael_persistent_mutex, nullptr, mutex)) {
			SDL_DestroyMutex(mutex);
			mutex = SDL_GetAtomicPointer(&bael_persistent_mutex);
		}
	}
	SDL_LockMutex(mutex);
	return mutex;
}

static void bael_primitive_not_loaded(void) {
	hl_error("The BAEL module primitive is not loaded");
}

static bael_module* bael_module_get(bael_module** modules, const char* name) {
	for (bael_module* module = *modules; module != nullptr; module = module->next) {
		if (SDL_strcmp(module->name, name) == 0)
			return module;
	}

	bael_module* module = SDL_malloc(sizeof(*module));
	module->next = *modules;
	module->name = SDL_strdup(name);
	module->handle = nullptr;
	module->load_attempted = false;
	*modules = module;

	return module;
}

static void* bael_module_load_entry(bael_module* module) {

	if (!module->load_attempted) {
		module->load_attempted = true;
		module->handle = SDL_LoadObject(module->name);
	}

	return module->handle;
}

void* bael_module_load(const char* name) {
	if (SDL_strcmp(name, "audio.bael") != 0 && SDL_strcmp(name, "video.bael") != 0 && SDL_strcmp(name, "webgpu.bael") != 0)
		return bael_module_load_entry(bael_module_get(&bael_modules, name));
	SDL_Mutex* mutex = bael_persistent_lock();
	if (mutex == nullptr)
		return nullptr;
	void* handle = bael_module_load_entry(bael_module_get(&bael_persistent_modules, name));
	SDL_UnlockMutex(mutex);
	return handle;
}

static void* bael_module_resolve_entry(bael_module* module, bael_primitive** primitives, const char* primitive_name, const char** signature) {

	for (bael_primitive* primitive = *primitives; primitive != nullptr; primitive = primitive->next) {
		if (primitive->module == module && SDL_strcmp(primitive->name, primitive_name) == 0) {
			*signature = primitive->signature;
			return primitive->function;
		}
	}

	bael_primitive* primitive = SDL_malloc(sizeof(*primitive));
	primitive->next = *primitives;
	primitive->module = module;
	primitive->name = SDL_strdup(primitive_name);
	primitive->function = (void*)&bael_primitive_not_loaded;
	primitive->signature = nullptr;
	*primitives = primitive;

	void* handle = bael_module_load_entry(module);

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

void* bael_module_resolve(const char* module_name, const char* primitive_name, const char** signature) {
	if (SDL_strcmp(module_name, "audio.bael") != 0 && SDL_strcmp(module_name, "video.bael") != 0 && SDL_strcmp(module_name, "webgpu.bael") != 0)
		return bael_module_resolve_entry(bael_module_get(&bael_modules, module_name), &bael_primitives, primitive_name, signature);

	SDL_Mutex* mutex = bael_persistent_lock();
	if (mutex == nullptr) {
		*signature = nullptr;
		return (void*)&bael_primitive_not_loaded;
	}
	void* function = bael_module_resolve_entry(bael_module_get(&bael_persistent_modules, module_name), &bael_persistent_primitives, primitive_name, signature);
	SDL_UnlockMutex(mutex);
	return function;
}

void bael_modules_unload(void) {
	// media and WebGPU handles may outlive Platform.quit()
	// keep their dedicated cache and mutex for process lifetime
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
