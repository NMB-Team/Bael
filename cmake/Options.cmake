set(BAEL_WINDOWS_X64 OFF)
if(WIN32
	AND CMAKE_SIZEOF_VOID_P EQUAL 8
	AND NOT CMAKE_GENERATOR_PLATFORM MATCHES "^(ARM64|ARM64EC)$"
	AND NOT CMAKE_SYSTEM_PROCESSOR MATCHES "^(ARM64|aarch64)$"
)
	set(BAEL_WINDOWS_X64 ON)
endif()

set(BAEL_ALLOCATOR "auto" CACHE STRING "Native allocator: auto, mimalloc, or system.")
set_property(CACHE BAEL_ALLOCATOR PROPERTY STRINGS auto mimalloc system)

# optional shared SDL for in-process hosts that also use SDL
option(BAEL_SDL3_SHARED "Link against shared SDL3 for host integration." OFF)
if(BAEL_SDL3_SHARED)
	set(BAEL_SDL3_TARGET SDL3::SDL3-shared)
else()
	set(BAEL_SDL3_TARGET SDL3::SDL3-static)
endif()

option(BAEL_WINDOWS_LEGACY "Build the experimental Windows 7 SP1 x64 profile." OFF)

option(BAEL_BUILD_STEAMAUDIO "Enable optional Steam Audio HRTF in audio.bael." OFF)
set(BAEL_STEAMAUDIO_ROOT "" CACHE PATH "Optional extracted Steam Audio 4.8.1 SDK root.")
option(BAEL_BUILD_VIDEO "Build video.bael." OFF)
set(BAEL_VIDEO_CODECS "h264,aac" CACHE STRING "Comma-separated video SDK codecs (h264, vp8, vp9, av1, aac, opus, vorbis).")
set(BAEL_FFMPEG_CACHE_DIR "${BAEL_SOURCE_DIR}/build/deps/video" CACHE PATH "Shared cache for pinned static video SDKs.")
option(BAEL_BUILD_AUDIO "Build audio.bael." ON)
option(BAEL_BUILD_METAL "Build metal.bael." OFF)
option(BAEL_BUILD_OPENGL "Build opengl.bael." ON)
option(BAEL_BUILD_VULKAN "Build vulkan.bael." ON)
option(BAEL_BUILD_VMA "Build Vulkan Memory Allocator support." ${BAEL_BUILD_VULKAN})
option(BAEL_BUILD_SHADERC "Build shaderc support into vulkan.bael." ON)
option(BAEL_BUILD_D3D11 "Build d3d11.bael." ${WIN32})
option(BAEL_BUILD_D3D12 "Build d3d12.bael." ${BAEL_WINDOWS_X64})
option(BAEL_BUILD_D3D12MA "Build static AMD D3D12 Memory Allocator support." OFF)
option(BAEL_BUILD_FSR "Build fsr.bael for enabled D3D12 and Vulkan backends." OFF)
option(BAEL_BUILD_DLSS "Build dlss.bael for enabled Direct3D and Vulkan backends." OFF)
option(BAEL_BUILD_AFTERMATH "Build NVIDIA Nsight Aftermath support into d3d12.bael." OFF)
option(BAEL_BUILD_TESTS "Build Bael tests." OFF)

set(BAEL_SDL3_SOURCE_DIR "" CACHE PATH "Optional SDL3 source tree; otherwise SDL3 is fetched by CMake.")
set(BAEL_MINTA_ROOT "" CACHE PATH "Path to a MintaVM source checkout.")
set(BAEL_MINTA_LIBRARY "" CACHE FILEPATH "Path to the MintaVM library for standalone builds.")
set(BAEL_DXCOMPILER_LIBRARY "" CACHE FILEPATH "Path to the DirectX Shader Compiler import library.")
set(BAEL_DXCOMPILER_RUNTIME_DLL "" CACHE FILEPATH "Path to dxcompiler.dll to package beside the Bael modules.")
set(BAEL_DXIL_RUNTIME_DLL "" CACHE FILEPATH "Path to dxil.dll to package beside the Bael modules.")
set(BAEL_FIDELITYFX_SOURCE_DIR "" CACHE PATH "Optional AMD FSR SDK 2.3.0 source tree; otherwise it is fetched by CMake.")
set(BAEL_FIDELITYFX_TOOLS_DIR "" CACHE PATH "Optional directory containing FidelityFX_SC.exe, dxcompiler.dll, and dxil.dll for shader compilation.")
set(BAEL_STREAMLINE_SDK_ROOT "" CACHE PATH "Path to the NVIDIA Streamline SDK.")
set(BAEL_AFTERMATH_SDK_ROOT "" CACHE PATH "Path to the NVIDIA Nsight Aftermath SDK.")
set(BAEL_AFTERMATH_LIBRARY "" CACHE FILEPATH "Path to the NVIDIA Nsight Aftermath import library.")
set(BAEL_AFTERMATH_RUNTIME_DLL "" CACHE FILEPATH "Path to the NVIDIA Nsight Aftermath runtime DLL.")

set(BAEL_FIDELITYFX_VULKAN_SOURCE_DIR "" CACHE PATH "Optional FidelityFX SDK 1.1.4 source tree for its Vulkan API and runtime.")

function(bael_validate_options)
	if(BAEL_WINDOWS_LEGACY)
		if(NOT BAEL_WINDOWS_X64 OR NOT MSVC OR NOT MSVC_TOOLSET_VERSION EQUAL 143)
			message(FATAL_ERROR "BAEL_WINDOWS_LEGACY requires Windows x64 and the MSVC v143 toolset.")
		endif()
		if(BAEL_BUILD_D3D12 OR BAEL_BUILD_VULKAN OR BAEL_BUILD_VIDEO OR BAEL_BUILD_FSR OR BAEL_BUILD_DLSS OR BAEL_BUILD_STEAMAUDIO OR BAEL_BUILD_AFTERMATH)
			message(FATAL_ERROR "The experimental Windows 7 profile supports only platform, OpenGL, D3D11, and audio.")
		endif()
	endif()
	if(BAEL_BUILD_STEAMAUDIO AND NOT BAEL_BUILD_AUDIO)
		message(FATAL_ERROR "BAEL_BUILD_STEAMAUDIO requires BAEL_BUILD_AUDIO.")
	endif()

	if(BAEL_BUILD_METAL AND NOT APPLE)
		message(FATAL_ERROR "BAEL_BUILD_METAL requires an Apple target.")
	endif()

	if(BAEL_BUILD_D3D11 AND NOT WIN32)
		message(FATAL_ERROR "BAEL_BUILD_D3D11 requires a Windows target.")
	endif()

	if(BAEL_BUILD_D3D12 AND NOT BAEL_WINDOWS_X64)
		message(FATAL_ERROR "BAEL_BUILD_D3D12 is supported only on Windows x64.")
	endif()

	if(BAEL_BUILD_D3D12MA AND NOT (BAEL_WINDOWS_X64 AND BAEL_BUILD_D3D12))
		message(FATAL_ERROR "BAEL_BUILD_D3D12MA requires Windows x64 and D3D12.")
	endif()

	if(BAEL_BUILD_DLSS AND (NOT BAEL_WINDOWS_X64 OR NOT (BAEL_BUILD_D3D12 OR BAEL_BUILD_D3D11 OR BAEL_BUILD_VULKAN)))
		message(FATAL_ERROR "BAEL_BUILD_DLSS requires Windows x64 and a D3D11, D3D12, or Vulkan backend.")
	endif()

	if(BAEL_BUILD_FSR AND (NOT BAEL_WINDOWS_X64 OR NOT (BAEL_BUILD_D3D12 OR BAEL_BUILD_VULKAN) OR NOT MSVC))
		message(FATAL_ERROR "BAEL_BUILD_FSR requires Windows x64, MSVC, and a D3D12 or Vulkan backend.")
	endif()

	if(BAEL_BUILD_VMA AND NOT BAEL_BUILD_VULKAN)
		message(FATAL_ERROR "BAEL_BUILD_VMA requires BAEL_BUILD_VULKAN.")
	endif()

	if(BAEL_BUILD_VULKAN AND NOT BAEL_BUILD_SHADERC)
		message(FATAL_ERROR "BAEL_BUILD_VULKAN requires BAEL_BUILD_SHADERC because the Vulkan backend compiles shaders at runtime.")
	endif()
endfunction()
