#pragma once

#include <hl.h>

HL_EXTERN_C void* bael_module_load(const char* name);
HL_EXTERN_C void* bael_module_resolve(const char* module_name, const char* primitive_name, const char** signature);
HL_EXTERN_C void bael_modules_unload(void);

#define BAEL_MODULE_PROXY(module, primitive)                                        \
	HL_EXTERN_C HL_EXPORT void* hlp_##module##_##primitive(const char** signature) { \
		return bael_module_resolve(#module ".bael", #primitive, signature);        \
	}
