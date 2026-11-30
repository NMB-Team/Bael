#pragma once

#include <cstdio>

template<typename F>
static ffxReturnCode_t ffxCall(const char* name, F call) {
	try {
		return call();
	} catch (...) {
		printf("[FSR] error: exception thrown by ffx%s\n", name);
		fflush(stdout);

		return static_cast<ffxReturnCode_t>(FsrException);
	}
}

#define FFX_CALL(name, ...) ffxCall(#name, [&]() { return (__VA_ARGS__); })
