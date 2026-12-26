#if defined(__linux__) && !defined(_GNU_SOURCE)
#define _GNU_SOURCE
#endif
#include "hrtf.h"
#include <math.h>

static float dot(const float a[3], const float b[3]) {
	return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}

static void cross(const float a[3], const float b[3], float out[3]) {
	out[0] = a[1] * b[2] - a[2] * b[1];
	out[1] = a[2] * b[0] - a[0] * b[2];
	out[2] = a[0] * b[1] - a[1] * b[0];
}

static bool unit(float v[3]) {
	float n = sqrtf(dot(v, v));

	if (!(n > 1e-8f) || !isfinite(n))
		return false;

	for (unsigned i = 0; i < 3; i++)
		v[i] /= n;

	return true;
}
float bael_hrtf_relative(const float source[3], const float listener[3], const float forward[3], const float up[3], float direction[3]) {
	float f[3] = { forward[0], forward[1], forward[2] };

	if (!unit(f)) {
		f[0] = f[1] = 0;
		f[2] = -1;
	}

	float right[3], u[3];
	cross(f, up, right);

	if (!unit(right)) {
		const float alternate[3] = { 0, fabsf(f[1]) < .99f ? 1.f : 0.f, fabsf(f[1]) < .99f ? 0.f : 1.f };
		cross(f, alternate, right);

		if (!unit(right)) {
			right[0] = 1;
			right[1] = right[2] = 0;
		}
	}

	cross(right, f, u);
	float delta[3] = { source[0] - listener[0], source[1] - listener[1], source[2] - listener[2] };

	float distance = sqrtf(dot(delta, delta));

	if (!unit(delta)) {
		direction[0] = direction[1] = 0;
		direction[2] = -1;

		return isfinite(distance) ? distance : 0;
	}

	direction[0] = dot(delta, right);
	direction[1] = dot(delta, u);
	direction[2] = -dot(delta, f);

	return distance;
}

#ifdef BAEL_HAS_STEAMAUDIO
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <malloc.h>
#else
#include <dlfcn.h>
#include <limits.h>
#endif
#include <phonon.h>
#include <phonon_version.h>

#define HRTF_BLOCK 128u

// load Steam Audio at runtime so the panner works without it
#ifdef _WIN32
typedef HMODULE hrtf_module;
static hrtf_module open_module(void) {
	HMODULE self = NULL;
	wchar_t path[32768];

	if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCWSTR)(uintptr_t)&open_module, &self))
		return NULL;

	DWORD length = GetModuleFileNameW(self, path, 32768);

	if (!length || length >= 32768)
		return NULL;

	while (length && path[length - 1] != L'\\' && path[length - 1] != L'/')
		--length;
	static const wchar_t name[] = L"phonon.dll";

	if (length + sizeof(name) / sizeof(name[0]) > 32768)
		return NULL;

	memcpy(path + length, name, sizeof(name));

	return LoadLibraryExW(path, NULL, LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);
}
#define hrtf_symbol(m, n) GetProcAddress((m), (n))
#define close_module(m) FreeLibrary(m)
#else
typedef void* hrtf_module;
static hrtf_module open_module(void) {
	Dl_info info;
	char path[PATH_MAX];
#ifdef __APPLE__
	static const char name[] = "libphonon.dylib";
#else
	static const char name[] = "libphonon.so";
#endif
	// load the SDK beside this module to avoid picking up a different ABI
	if (!dladdr((void*)(uintptr_t)&open_module, &info) || !info.dli_fname)
		return NULL;

	const char* slash = strrchr(info.dli_fname, '/');
	size_t length = slash ? (size_t)(slash - info.dli_fname + 1) : 2;

	if (length + sizeof(name) > sizeof(path))
		return NULL;

	if (slash)
		memcpy(path, info.dli_fname, length);
	else
		memcpy(path, "./", 2);
	memcpy(path + length, name, sizeof(name));

	return dlopen(path, RTLD_NOW | RTLD_LOCAL);
}
#define hrtf_symbol(m, n) dlsym((m), (n))
#define close_module(m) dlclose(m)
#endif

typedef struct hrtf_api {
	IPLerror(IPLCALL* context_create)(IPLContextSettings*, IPLContext*);
	void(IPLCALL* context_release)(IPLContext*);
	IPLerror(IPLCALL* hrtf_create)(IPLContext, IPLAudioSettings*, IPLHRTFSettings*, IPLHRTF*);
	void(IPLCALL* hrtf_release)(IPLHRTF*);
	IPLerror(IPLCALL* effect_create)(IPLContext, IPLAudioSettings*, IPLBinauralEffectSettings*, IPLBinauralEffect*);
	void(IPLCALL* effect_release)(IPLBinauralEffect*);
	void(IPLCALL* effect_reset)(IPLBinauralEffect);
	IPLAudioEffectState(IPLCALL* effect_apply)(IPLBinauralEffect, IPLBinauralEffectParams*, IPLAudioBuffer*, IPLAudioBuffer*);
	IPLint32(IPLCALL* tail_size)(IPLBinauralEffect);
} hrtf_api;

#ifdef _MSC_VER
typedef volatile LONG hrtf_atomic;
static uint32_t load(hrtf_atomic* a) {
	return (uint32_t)InterlockedCompareExchange(a, 0, 0);
}

static void store(hrtf_atomic* a, uint32_t v) {
	InterlockedExchange(a, (LONG)v);
}
#else
typedef uint32_t hrtf_atomic;
static uint32_t load(hrtf_atomic* a) {
	return __atomic_load_n(a, __ATOMIC_SEQ_CST);
}

static void store(hrtf_atomic* a, uint32_t v) {
	__atomic_store_n(a, v, __ATOMIC_SEQ_CST);
}
#endif
#ifdef BAEL_HRTF_ALLOC_TEST
// count allocations and frees after warm-up
static hrtf_atomic allocator_operations;
static void count_allocator(void) {
#ifdef _MSC_VER
	InterlockedIncrement(&allocator_operations);
#else
	__atomic_add_fetch(&allocator_operations, 1, __ATOMIC_SEQ_CST);
#endif
}

static void* IPLCALL test_allocate(IPLsize size, IPLsize alignment) {
	count_allocator();
#ifdef _WIN32
	return _aligned_malloc(size, alignment);
#else
	void* memory = NULL;

	if (alignment < sizeof(void*))
		alignment = sizeof(void*);

	return posix_memalign(&memory, alignment, size) == 0 ? memory : NULL;
#endif
}

static void IPLCALL test_free(void* memory) {
	count_allocator();
#ifdef _WIN32
	_aligned_free(memory);
#else
	free(memory);
#endif
}
uint32_t bael_hrtf_test_allocations(void) {
	return load(&allocator_operations);
}
#endif
static uint32_t float_bits(float v) {
	uint32_t b;
	memcpy(&b, &v, 4);

	return b;
}

static float bits_float(uint32_t b) {
	float v;
	memcpy(&v, &b, 4);

	return v;
}

typedef struct hrtf_params {
	float x, y, z, gain;
	bool spatial;
} hrtf_params;
struct bael_hrtf_context {
	hrtf_module module;
	hrtf_api api;
	IPLContext context;
	IPLHRTF hrtf;
	IPLAudioSettings settings;
};
struct bael_hrtf_source {
	bael_hrtf_context* context;
	IPLBinauralEffect effect;
	hrtf_atomic revision, x, y, z, gain, spatial;
	hrtf_params params;
	float input[2][HRTF_BLOCK], output[2][HRTF_BLOCK];
	uint32_t index, latency;
	bool was_spatial;
	float current_gain;
};

bael_hrtf_context* bael_hrtf_create(uint32_t sample_rate) {
	if (!sample_rate || sample_rate > 192000u)
		return NULL;

	bael_hrtf_context* c = calloc(1, sizeof(*c));

	if (!c)
		return NULL;

	c->module = open_module();

	if (!c->module)
		goto fail;
#define LOAD(member, type)                                      \
	do {                                                        \
		void* symbol = (void*)hrtf_symbol(c->module, #type);    \
		if (!symbol || sizeof(symbol) != sizeof(c->api.member)) \
			goto fail;                                          \
		memcpy(&c->api.member, &symbol, sizeof(symbol));        \
	} while (0)
	LOAD(context_create, iplContextCreate);
	LOAD(context_release, iplContextRelease);
	LOAD(hrtf_create, iplHRTFCreate);
	LOAD(hrtf_release, iplHRTFRelease);
	LOAD(effect_create, iplBinauralEffectCreate);
	LOAD(effect_release, iplBinauralEffectRelease);
	LOAD(effect_reset, iplBinauralEffectReset);
	LOAD(effect_apply, iplBinauralEffectApply);
	LOAD(tail_size, iplBinauralEffectGetTailSize);
#undef LOAD
	IPLContextSettings settings = { 0 };
	settings.version = STEAMAUDIO_VERSION;
#ifdef BAEL_HRTF_ALLOC_TEST
	settings.allocateCallback = test_allocate;
	settings.freeCallback = test_free;
#endif
	if (c->api.context_create(&settings, &c->context) != IPL_STATUS_SUCCESS)
		goto fail;

	c->settings.samplingRate = (IPLint32)sample_rate;
	c->settings.frameSize = HRTF_BLOCK;

	IPLHRTFSettings hrtf = { 0 };
	hrtf.type = IPL_HRTFTYPE_DEFAULT;
	hrtf.volume = 1;
	hrtf.normType = IPL_HRTFNORMTYPE_NONE;

	if (c->api.hrtf_create(c->context, &c->settings, &hrtf, &c->hrtf) != IPL_STATUS_SUCCESS)
		goto fail;

	return c;
fail:
	bael_hrtf_destroy(c);

	return NULL;
}
void bael_hrtf_destroy(bael_hrtf_context* c) {
	if (!c)
		return;

	if (c->hrtf)
		c->api.hrtf_release(&c->hrtf);

	if (c->context)
		c->api.context_release(&c->context);

	if (c->module)
		close_module(c->module);

	free(c);
}

static void render(bael_hrtf_source* s) {
	uint32_t start = load(&s->revision);

	if (!(start & 1u)) {
		hrtf_params p = { bits_float(load(&s->x)), bits_float(load(&s->y)), bits_float(load(&s->z)), bits_float(load(&s->gain)), load(&s->spatial) != 0 };

		if (start == load(&s->revision))
			s->params = p;
	}

	if (s->params.spatial) {
		float *in[2] = { s->input[0], s->input[1] }, *out[2] = { s->output[0], s->output[1] };

		IPLAudioBuffer ib = { 2, HRTF_BLOCK, in }, ob = { 2, HRTF_BLOCK, out };
		IPLBinauralEffectParams p = { 0 };
		p.direction.x = s->params.x;
		p.direction.y = s->params.y;
		p.direction.z = s->params.z;
		p.interpolation = IPL_HRTFINTERPOLATION_BILINEAR;
		p.spatialBlend = 1;
		p.hrtf = s->context->hrtf;
		s->context->api.effect_apply(s->effect, &p, &ib, &ob);
	} else {
		if (s->was_spatial)
			s->context->api.effect_reset(s->effect);

		memcpy(s->output, s->input, sizeof(s->output));
	}

	s->was_spatial = s->params.spatial;

	float step = (s->params.gain - s->current_gain) / (float)HRTF_BLOCK;

	for (uint32_t i = 0; i < HRTF_BLOCK; i++) {
		s->current_gain += step;
		s->output[0][i] *= s->current_gain;
		s->output[1][i] *= s->current_gain;
	}

	s->current_gain = s->params.gain;
}
bael_hrtf_source* bael_hrtf_source_create(bael_hrtf_context* c) {
	if (!c)
		return NULL;

	bael_hrtf_source* s = calloc(1, sizeof(*s));

	if (!s)
		return NULL;

	s->context = c;

	IPLBinauralEffectSettings settings = { c->hrtf };

	if (c->api.effect_create(c->context, &c->settings, &settings, &s->effect) != IPL_STATUS_SUCCESS) {
		free(s);

		return NULL;
	}

	bael_hrtf_set(s, true, 0, 0, -1, 1);

	// measure the convolution tail before attaching to the mixer
	s->input[0][0] = s->input[1][0] = 1.f;
	render(s);

	IPLint32 tail = c->api.tail_size(s->effect);
	s->latency = HRTF_BLOCK + (tail > 0 ? (uint32_t)tail : 0u);
	bael_hrtf_reset(s);
	bael_hrtf_set(s, false, 0, 0, -1, 1);

	return s;
}
void bael_hrtf_source_destroy(bael_hrtf_source* s) {
	if (!s)
		return;

	s->context->api.effect_release(&s->effect);
	free(s);
}
void bael_hrtf_reset(bael_hrtf_source* s) {
	if (!s)
		return;

	s->context->api.effect_reset(s->effect);
	memset(s->input, 0, sizeof(s->input));
	memset(s->output, 0, sizeof(s->output));
	s->index = 0;
	s->was_spatial = false;
	s->current_gain = bits_float(load(&s->gain));
}
void bael_hrtf_set(bael_hrtf_source* s, bool spatial, float x, float y, float z, float gain) {
	if (!s)
		return;

	float d[3] = { x, y, z };

	if (!unit(d)) {
		d[0] = d[1] = 0;
		d[2] = -1;
	}

	if (!isfinite(gain))
		gain = 1;

	uint32_t rev = load(&s->revision);
	store(&s->revision, rev + 1);
	store(&s->x, float_bits(d[0]));
	store(&s->y, float_bits(d[1]));
	store(&s->z, float_bits(d[2]));
	store(&s->gain, float_bits(fmaxf(0, fminf(1, gain))));
	store(&s->spatial, spatial ? 1u : 0u);
	store(&s->revision, rev + 2);
}
void bael_hrtf_process(bael_hrtf_source* s, float* stereo, uint32_t frames) {
	if (!s || !stereo)
		return;

	for (uint32_t i = 0; i < frames; i++) {
		uint32_t n = s->index;
		s->input[0][n] = stereo[i * 2];
		s->input[1][n] = stereo[i * 2 + 1];
		stereo[i * 2] = s->output[0][n];
		stereo[i * 2 + 1] = s->output[1][n];

		if (++s->index == HRTF_BLOCK) {
			render(s);
			s->index = 0;
		}
	}
}
uint32_t bael_hrtf_latency(bael_hrtf_source* s) {
	return s ? s->latency : 0u;
}

#else
#include <stddef.h>
bael_hrtf_context* bael_hrtf_create(uint32_t rate) {
	(void)rate;

	return NULL;
}
void bael_hrtf_destroy(bael_hrtf_context* c) {
	(void)c;
}
bael_hrtf_source* bael_hrtf_source_create(bael_hrtf_context* c) {
	(void)c;

	return NULL;
}
void bael_hrtf_source_destroy(bael_hrtf_source* s) {
	(void)s;
}
void bael_hrtf_reset(bael_hrtf_source* s) {
	(void)s;
}
void bael_hrtf_set(bael_hrtf_source* s, bool spatial, float x, float y, float z, float gain) {
	(void)s;
	(void)spatial;
	(void)x;
	(void)y;
	(void)z;
	(void)gain;
}
void bael_hrtf_process(bael_hrtf_source* s, float* pcm, uint32_t frames) {
	(void)s;
	(void)pcm;
	(void)frames;
}
uint32_t bael_hrtf_latency(bael_hrtf_source* s) {
	(void)s;

	return 0;
}
#endif
