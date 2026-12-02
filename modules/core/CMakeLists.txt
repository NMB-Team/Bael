add_library(bael_jobs OBJECT
	native/jobs.cpp
	native/jobs_bridge.cpp
	native/sprite_geometry.cpp
	native/dxt_jobs.cpp
	native/frustum_jobs.cpp
)
set_target_properties(bael_jobs PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_link_libraries(bael_jobs PRIVATE libminta SDL3::SDL3-static Threads::Threads)
target_compile_options(bael_jobs PRIVATE
	$<$<CXX_COMPILER_ID:MSVC>:/fp:precise>
	$<$<CXX_COMPILER_ID:GNU,Clang,AppleClang>:-ffp-contract=off>
)

add_library(bael_world_culling OBJECT
	native/world_culling_scalar.cpp
	native/world_culling_dispatch.cpp
)
set_target_properties(bael_world_culling PROPERTIES
	POSITION_INDEPENDENT_CODE ON
	INTERPROCEDURAL_OPTIMIZATION OFF
	INTERPROCEDURAL_OPTIMIZATION_RELEASE OFF
)
if(MSVC)
	target_compile_options(bael_world_culling PRIVATE /fp:precise)
	if(CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
		target_compile_options(bael_world_culling PRIVATE /clang:-ffp-contract=off)
	endif()
else()
	target_compile_options(bael_world_culling PRIVATE -ffp-contract=off)
endif()
if(CMAKE_SYSTEM_PROCESSOR MATCHES "^(AMD64|amd64|x86_64|i.86|x86)$")
	target_compile_definitions(bael_world_culling PRIVATE BAEL_CULL_X86)
	target_sources(bael_world_culling PRIVATE
		native/world_culling_sse2.cpp
		native/world_culling_avx2.cpp
		native/world_culling_avx512.cpp
	)
	if(MSVC)
		set_source_files_properties(native/world_culling_avx2.cpp PROPERTIES COMPILE_OPTIONS "/arch:AVX2")
		set_source_files_properties(native/world_culling_avx512.cpp PROPERTIES COMPILE_OPTIONS "/arch:AVX512")
		if(CMAKE_SIZEOF_VOID_P EQUAL 4)
			set_source_files_properties(native/world_culling_sse2.cpp PROPERTIES COMPILE_OPTIONS "/arch:SSE2")
		endif()
	else()
		set_source_files_properties(native/world_culling_sse2.cpp PROPERTIES COMPILE_OPTIONS "-msse2")
		set_source_files_properties(native/world_culling_avx2.cpp PROPERTIES COMPILE_OPTIONS "-mavx2")
		set_source_files_properties(native/world_culling_avx512.cpp PROPERTIES COMPILE_OPTIONS "-mavx512f")
	endif()
elseif(CMAKE_SYSTEM_PROCESSOR MATCHES "^(ARM64|arm64|aarch64)$")
	target_compile_definitions(bael_world_culling PRIVATE BAEL_CULL_NEON)
	target_sources(bael_world_culling PRIVATE native/world_culling_neon.cpp)
endif()

add_library(bael SHARED native/module_loader.c)
bael_set_native_library(bael bael .hdll)
if(MSVC)
	set_target_properties(bael PROPERTIES ARCHIVE_OUTPUT_NAME bael_core)
endif()
bael_enable_c23_nullptr(bael)
target_include_directories(bael PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/native")
target_link_libraries(bael PRIVATE libminta bael_jobs bael_world_culling Threads::Threads)
