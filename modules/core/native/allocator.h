#ifndef BAEL_ALLOCATOR_H
#define BAEL_ALLOCATOR_H

// use only for memory allocated and released inside the same native module
#ifdef BAEL_USE_MIMALLOC
#include <mimalloc.h>
#define bael_malloc mi_malloc
#define bael_calloc mi_calloc
#define bael_realloc mi_realloc
#define bael_free mi_free
#else
#include <stdlib.h>
#define bael_malloc malloc
#define bael_calloc calloc
#define bael_realloc realloc
#define bael_free free
#endif

#endif
