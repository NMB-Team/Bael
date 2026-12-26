#include "module_loader.h"
#include <SDL3/SDL.h>
#include <stdio.h>

static SDL_AtomicInt start;

static int load_audio(void* unused) {
	(void)unused;

	while (!SDL_GetAtomicInt(&start))
		SDL_Delay(1);

	const char* signature = nullptr;
	void* fn = bael_module_resolve("audio.bael", "describe_last_error", &signature);

	if (signature == nullptr || fn == nullptr)
		return 1;

	for (int i = 0; i < 4000; ++i) {
		const char* next_signature = nullptr;

		if (bael_module_resolve("audio.bael", "describe_last_error", &next_signature) != fn || next_signature != signature)
			return 1;

		bael_module_resolve("audio.bael", "engine_get_sample_rate", &next_signature);

		if (next_signature == nullptr)
			return 1;
	}

	return 0;
}

int main(void) {
	SDL_Thread* threads[4];

	for (int i = 0; i < 4; ++i) {
		threads[i] = SDL_CreateThread(load_audio, "audio loader", nullptr);

		if (threads[i] == nullptr)
			return 1;
	}

	SDL_SetAtomicInt(&start, 1);

	for (int i = 0; i < 400; ++i) {
		const char* signature = nullptr;
		bael_module_resolve("bael-absent-module-for-test.bael", "absent", &signature);
		bael_modules_unload();
	}

	for (int i = 0; i < 4; ++i) {
		int status = 0;
		SDL_WaitThread(threads[i], &status);

		if (status != 0)
			return 1;
	}

	bael_modules_unload();

	const char* signature = nullptr;
	bael_module_resolve("audio.bael", "describe_last_error", &signature);

	if (signature == nullptr)
		return 1;

	puts("Concurrent audio module resolution and platform-cache unload passed.");

	return 0;
}
