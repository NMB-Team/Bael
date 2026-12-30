set(_sources native/driver.cpp)
if(BAEL_BUILD_D3D12MA)
	list(APPEND _sources native/memory_allocator.cpp)
endif()
list(APPEND _sources native/debug.cpp)
bael_register_module(d3d12 ${_sources})
if(NOT (BAEL_WINDOWS_X64 AND BAEL_BUILD_D3D12))
	return()
endif()

if(CMAKE_GENERATOR_PLATFORM STREQUAL "ARM64" OR CMAKE_SYSTEM_PROCESSOR MATCHES "^(ARM64|aarch64)$")
	set(_BAEL_DXC_ARCH arm64)
elseif(CMAKE_SIZEOF_VOID_P EQUAL 8)
	set(_BAEL_DXC_ARCH x64)
else()
	set(_BAEL_DXC_ARCH x86)
endif()
set(_BAEL_DXC_RUNTIME_HINTS
	"${CMAKE_SOURCE_DIR}/include/dx/bin/${_BAEL_DXC_ARCH}"
	"${BAEL_MINTA_ROOT}/include/dx/bin/${_BAEL_DXC_ARCH}"
)
set(_BAEL_DXC_LIBRARY_HINTS
	"${CMAKE_SOURCE_DIR}/include/dx/lib/${_BAEL_DXC_ARCH}"
	"${BAEL_MINTA_ROOT}/include/dx/lib/${_BAEL_DXC_ARCH}"
)
if(_BAEL_DXC_ARCH STREQUAL "arm64")
	list(APPEND _BAEL_DXC_RUNTIME_HINTS "$ENV{VULKAN_SDK}/Bin-ARM64")
	list(APPEND _BAEL_DXC_LIBRARY_HINTS "$ENV{VULKAN_SDK}/Lib-ARM64")
else()
	list(APPEND _BAEL_DXC_RUNTIME_HINTS "$ENV{VULKAN_SDK}/Bin")
	list(APPEND _BAEL_DXC_LIBRARY_HINTS "$ENV{VULKAN_SDK}/Lib")
endif()
set(_BAEL_DXC_VERSION "1.10.2611")
if(BAEL_DXC_PACKAGE_DIR AND NOT BAEL_DXC_PACKAGE_VERSION STREQUAL _BAEL_DXC_VERSION)
	# refresh automatically fetched paths without changing explicit SDK selections
	foreach(_path BAEL_DXCOMPILER_LIBRARY BAEL_DXCOMPILER_RUNTIME_DLL BAEL_DXIL_RUNTIME_DLL)
		if(${_path})
			cmake_path(IS_PREFIX BAEL_DXC_PACKAGE_DIR "${${_path}}" NORMALIZE _fetched)
			if(_fetched)
				unset(${_path} CACHE)
			endif()
		endif()
	endforeach()
	unset(BAEL_DXC_PACKAGE_DIR CACHE)
	unset(BAEL_DXC_PACKAGE_VERSION CACHE)
endif()
if(NOT BAEL_DXCOMPILER_LIBRARY)
	unset(BAEL_DXCOMPILER_LIBRARY CACHE)
	find_library(BAEL_DXCOMPILER_LIBRARY
		NAMES dxcompiler
		HINTS ${_BAEL_DXC_LIBRARY_HINTS}
	)
endif()
if(NOT BAEL_DXCOMPILER_RUNTIME_DLL)
	unset(BAEL_DXCOMPILER_RUNTIME_DLL CACHE)
	find_file(BAEL_DXCOMPILER_RUNTIME_DLL
		NAMES dxcompiler.dll
		HINTS ${_BAEL_DXC_RUNTIME_HINTS}
	)
endif()
if(NOT BAEL_DXIL_RUNTIME_DLL)
	unset(BAEL_DXIL_RUNTIME_DLL CACHE)
	find_file(BAEL_DXIL_RUNTIME_DLL
		NAMES dxil.dll
		HINTS ${_BAEL_DXC_RUNTIME_HINTS}
	)
endif()

if(NOT BAEL_DXCOMPILER_LIBRARY OR NOT BAEL_DXCOMPILER_RUNTIME_DLL OR NOT BAEL_DXIL_RUNTIME_DLL)
	FetchContent_Declare(bael_dxc
		URL https://github.com/microsoft/DirectXShaderCompiler/releases/download/v${_BAEL_DXC_VERSION}/dxc_2026_11_26.zip
		URL_HASH SHA256=c3a3a2ae487b80907671eb2b141749a875fe316f50de228d1bf20eb96374f113
		SOURCE_SUBDIR bael-unused
	)
	FetchContent_MakeAvailable(bael_dxc)
	set(BAEL_DXC_PACKAGE_DIR "${bael_dxc_SOURCE_DIR}" CACHE INTERNAL "Fetched DXC package directory")
	set(BAEL_DXC_PACKAGE_VERSION "${_BAEL_DXC_VERSION}" CACHE INTERNAL "Fetched DXC package version")

	if(NOT BAEL_DXCOMPILER_LIBRARY)
		set(BAEL_DXCOMPILER_LIBRARY "${bael_dxc_SOURCE_DIR}/lib/${_BAEL_DXC_ARCH}/dxcompiler.lib" CACHE FILEPATH "DXC import library" FORCE)
	endif()
	if(NOT BAEL_DXCOMPILER_RUNTIME_DLL)
		set(BAEL_DXCOMPILER_RUNTIME_DLL "${bael_dxc_SOURCE_DIR}/bin/${_BAEL_DXC_ARCH}/dxcompiler.dll" CACHE FILEPATH "DXC runtime" FORCE)
	endif()
	if(NOT BAEL_DXIL_RUNTIME_DLL)
		set(BAEL_DXIL_RUNTIME_DLL "${bael_dxc_SOURCE_DIR}/bin/${_BAEL_DXC_ARCH}/dxil.dll" CACHE FILEPATH "DXIL runtime" FORCE)
	endif()
endif()

if(BAEL_BUILD_AFTERMATH)
	if(_BAEL_DXC_ARCH STREQUAL "arm64")
		message(FATAL_ERROR "NVIDIA Nsight Aftermath is not supported by the Windows ARM64 build.")
	endif()
	set(_BAEL_AFTERMATH_ROOT_HINTS
		"${CMAKE_CURRENT_SOURCE_DIR}/native/include/aftermath"
		"${CMAKE_SOURCE_DIR}/include/aftermath"
	)
	if(BAEL_MINTA_ROOT)
		list(APPEND _BAEL_AFTERMATH_ROOT_HINTS "${BAEL_MINTA_ROOT}/include/aftermath")
	endif()
	set(_BAEL_AFTERMATH_INCLUDE_HINTS ${_BAEL_AFTERMATH_ROOT_HINTS})
	if(BAEL_AFTERMATH_SDK_ROOT)
		list(APPEND _BAEL_AFTERMATH_ROOT_HINTS "${BAEL_AFTERMATH_SDK_ROOT}")
		list(APPEND _BAEL_AFTERMATH_INCLUDE_HINTS "${BAEL_AFTERMATH_SDK_ROOT}/include")
	endif()
	if(DEFINED ENV{NSIGHT_AFTERMATH_SDK})
		list(APPEND _BAEL_AFTERMATH_ROOT_HINTS "$ENV{NSIGHT_AFTERMATH_SDK}")
		list(APPEND _BAEL_AFTERMATH_INCLUDE_HINTS "$ENV{NSIGHT_AFTERMATH_SDK}/include")
	endif()
	find_path(BAEL_AFTERMATH_INCLUDE_DIR
		NAMES GFSDK_Aftermath.h
		HINTS ${_BAEL_AFTERMATH_INCLUDE_HINTS}
		REQUIRED
	)
	if(_BAEL_DXC_ARCH STREQUAL "x64")
		set(_BAEL_AFTERMATH_LIBRARY_NAME GFSDK_Aftermath_Lib.x64)
	else()
		set(_BAEL_AFTERMATH_LIBRARY_NAME GFSDK_Aftermath_Lib.x86)
	endif()
	if(NOT BAEL_AFTERMATH_LIBRARY)
		unset(BAEL_AFTERMATH_LIBRARY CACHE)
		find_library(BAEL_AFTERMATH_LIBRARY
			NAMES ${_BAEL_AFTERMATH_LIBRARY_NAME}
			HINTS ${_BAEL_AFTERMATH_ROOT_HINTS}
			PATH_SUFFIXES "lib/${_BAEL_DXC_ARCH}" ${_BAEL_DXC_ARCH}
			REQUIRED
		)
	endif()
	if(NOT BAEL_AFTERMATH_RUNTIME_DLL)
		unset(BAEL_AFTERMATH_RUNTIME_DLL CACHE)
		find_file(BAEL_AFTERMATH_RUNTIME_DLL
			NAMES "${_BAEL_AFTERMATH_LIBRARY_NAME}.dll"
			HINTS ${_BAEL_AFTERMATH_ROOT_HINTS}
			PATH_SUFFIXES "bin/${_BAEL_DXC_ARCH}" "lib/${_BAEL_DXC_ARCH}" ${_BAEL_DXC_ARCH}
			REQUIRED
		)
	endif()
endif()

bael_add_module(d3d12 ${_sources})
if(BAEL_BUILD_D3D12MA)
	include(D3D12MA)
	bael_resolve_d3d12ma()
	target_compile_definitions(bael_d3d12 PRIVATE BAEL_D3D12MA)
	target_link_libraries(bael_d3d12 PRIVATE bael_d3d12ma)
endif()
target_include_directories(bael_d3d12 PRIVATE
	"${BAEL_SOURCE_DIR}/modules/platform/native"
)
if(BAEL_DXC_PACKAGE_DIR)
	target_include_directories(bael_d3d12 PRIVATE "${BAEL_DXC_PACKAGE_DIR}/inc")
	foreach(_license LLVM MS)
		install(FILES "${BAEL_DXC_PACKAGE_DIR}/LICENSE-${_license}.txt"
			DESTINATION "${BAEL_HDLL_DESTINATION}" RENAME "LICENSE_DXC_${_license}.txt")
	endforeach()
	install(FILES "${BAEL_DXC_PACKAGE_DIR}/LICENCE-MIT.txt"
		DESTINATION "${BAEL_HDLL_DESTINATION}" RENAME "LICENSE_DXC_MIT.txt")
endif()

target_link_libraries(bael_d3d12 PRIVATE libminta bael d3d12 dxgi "${BAEL_DXCOMPILER_LIBRARY}")
if(BAEL_BUILD_AFTERMATH)
	target_compile_definitions(bael_d3d12 PRIVATE BAEL_AFTERMATH)
	target_include_directories(bael_d3d12 PRIVATE "${BAEL_AFTERMATH_INCLUDE_DIR}")
	target_link_libraries(bael_d3d12 PRIVATE "${BAEL_AFTERMATH_LIBRARY}")
endif()
set(_runtimes "${BAEL_DXCOMPILER_RUNTIME_DLL}" "${BAEL_DXIL_RUNTIME_DLL}")
if(BAEL_BUILD_AFTERMATH)
	list(APPEND _runtimes "${BAEL_AFTERMATH_RUNTIME_DLL}")
endif()
bael_stage_runtime(bael_d3d12 ${_runtimes})
