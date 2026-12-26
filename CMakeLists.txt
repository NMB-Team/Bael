cmake_minimum_required(VERSION 3.24)

if(TARGET libminta)
	set(BAEL_EMBEDDED ON)
else()
	project(bael LANGUAGES C CXX)
	set(BAEL_EMBEDDED OFF)
endif()

set(BAEL_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
set(BAEL_BINARY_DIR "${CMAKE_CURRENT_BINARY_DIR}")
list(APPEND CMAKE_MODULE_PATH "${BAEL_SOURCE_DIR}/cmake")

include(Compiler)
include(Options)
include(Minta)
include(SDL3)
include(Hdll)
include(NativeModules)
find_package(Threads REQUIRED)

bael_validate_options()
bael_resolve_minta()
bael_resolve_sdl3()
if(BAEL_BUILD_VULKAN)
	include(Vulkan)
	bael_resolve_vulkan()
endif()

if(BAEL_BUILD_TESTS)
	enable_testing()
endif()

add_subdirectory(modules/core)
add_subdirectory(modules/platform)
add_subdirectory(modules/audio)
add_subdirectory(modules/video)
add_subdirectory(modules/graphics/common)
add_subdirectory(modules/postprocess/common)

# configure disabled backends too so their MintaVM proxies remain available
add_subdirectory(modules/graphics/opengl)
add_subdirectory(modules/graphics/vulkan)
add_subdirectory(modules/graphics/d3d11)
add_subdirectory(modules/graphics/d3d12)
add_subdirectory(modules/graphics/metal)
add_subdirectory(modules/postprocess/dlss)
add_subdirectory(modules/postprocess/fsr)

bael_finalize_native_modules()

if(BAEL_BUILD_TESTS)
	add_subdirectory(tests)
endif()
