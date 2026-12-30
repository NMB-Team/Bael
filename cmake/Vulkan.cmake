include(FetchContent)

function(bael_resolve_vulkan)
	set(VULKAN_HEADERS_ENABLE_TESTS OFF CACHE BOOL "" FORCE)
	set(VULKAN_HEADERS_ENABLE_INSTALL OFF CACHE BOOL "" FORCE)
	set(VULKAN_HEADERS_ENABLE_MODULE OFF CACHE BOOL "" FORCE)
	FetchContent_Declare(
		VulkanHeaders
		URL https://github.com/KhronosGroup/Vulkan-Headers/archive/refs/tags/v1.4.370.tar.gz
		URL_HASH SHA256=7d26bdd22ada1173c8c537d6bea68e31a2bad9a019419d4572f24a1614d98e87
		EXCLUDE_FROM_ALL
	)
	FetchContent_MakeAvailable(VulkanHeaders)

	if(NOT Vulkan_INCLUDE_DIR)
		set(Vulkan_INCLUDE_DIR "${vulkanheaders_SOURCE_DIR}/include" CACHE PATH "Vulkan headers directory" FORCE)
	endif()
	find_package(Vulkan QUIET)

	if(NOT Vulkan_FOUND AND WIN32)
		set(_loader_dir "${CMAKE_CURRENT_BINARY_DIR}/vulkan-loader-import")
		file(MAKE_DIRECTORY "${_loader_dir}")
		file(DOWNLOAD
			https://raw.githubusercontent.com/KhronosGroup/Vulkan-Loader/v1.4.370/loader/vulkan-1.def
			"${_loader_dir}/vulkan-1.def"
			EXPECTED_HASH SHA256=9ba339b7f5ee2df28487698a6840ecf095fac58b415c2c89ad9f161e9d316378
			TLS_VERIFY ON
			TIMEOUT 60
			STATUS _download_status
		)

		list(GET _download_status 0 _download_code)
		if(NOT _download_code EQUAL 0)
			message(FATAL_ERROR "Vulkan loader export download failed: ${_download_status}")
		endif()

		if(MSVC)
			string(TOUPPER "${CMAKE_C_COMPILER_ARCHITECTURE_ID}" _machine)
			if(_machine STREQUAL "WIN32")
				set(_machine X86)
			endif()

			set(_library "${_loader_dir}/vulkan-1.lib")
			execute_process(
				COMMAND "${CMAKE_AR}" /NOLOGO "/DEF:${_loader_dir}/vulkan-1.def"
					"/OUT:${_library}" "/MACHINE:${_machine}"
				COMMAND_ERROR_IS_FATAL ANY
			)
		else()
			set(_library "${_loader_dir}/libvulkan-1.dll.a")
			execute_process(
				COMMAND "${CMAKE_DLLTOOL}" -d "${_loader_dir}/vulkan-1.def" -l "${_library}"
				COMMAND_ERROR_IS_FATAL ANY
			)
		endif()

		set(Vulkan_LIBRARY "${_library}" CACHE FILEPATH "Vulkan loader import library" FORCE)
	endif()

	find_package(Vulkan REQUIRED)

	set(SHADERC_SKIP_TESTS ON CACHE BOOL "" FORCE)
	set(SHADERC_SKIP_EXAMPLES ON CACHE BOOL "" FORCE)
	set(SHADERC_SKIP_EXECUTABLES ON CACHE BOOL "" FORCE)
	set(SHADERC_SKIP_INSTALL ON CACHE BOOL "" FORCE)
	set(SHADERC_SKIP_COPYRIGHT_CHECK ON CACHE BOOL "" FORCE)
	set(SHADERC_ENABLE_WGSL_OUTPUT OFF CACHE BOOL "" FORCE)
	set(SHADERC_ENABLE_WERROR_COMPILE OFF CACHE BOOL "" FORCE)
	set(SHADERC_ENABLE_SHARED_CRT ON CACHE BOOL "" FORCE)
	set(SPIRV_SKIP_TESTS ON CACHE BOOL "" FORCE)
	set(SPIRV_SKIP_EXECUTABLES ON CACHE BOOL "" FORCE)
	set(SKIP_SPIRV_TOOLS_INSTALL ON CACHE BOOL "" FORCE)
	set(ENABLE_GLSLANG_BINARIES OFF CACHE BOOL "" FORCE)
	set(ENABLE_SPVREMAPPER OFF CACHE BOOL "" FORCE)
	set(GLSLANG_TESTS OFF CACHE BOOL "" FORCE)
	set(GLSLANG_ENABLE_INSTALL OFF CACHE BOOL "" FORCE)
	set(CMAKE_POSITION_INDEPENDENT_CODE ON)

	# keep these revisions in sync with shaderc DEPS
	FetchContent_Declare(bael_glslang
		URL https://github.com/KhronosGroup/glslang/archive/d1af4663be4afac702c852479b233a93272165b9.tar.gz
		URL_HASH SHA256=74806a9792383a064bff66be49fa205aaef241a13b4fb517ccb3a41b0a089413
		SOURCE_SUBDIR _bael_populate_only
	)
	FetchContent_Declare(bael_spirv_headers
		URL https://github.com/KhronosGroup/SPIRV-Headers/archive/fb1379425b16e58dcbdda7be0f8604a7f5cdce78.tar.gz
		URL_HASH SHA256=392a1bdee677e72186fa1bebca50231bc66a3c266ea3288a8aec5f2ff61e0074
		SOURCE_SUBDIR _bael_populate_only
	)
	FetchContent_Declare(bael_spirv_tools
		URL https://github.com/KhronosGroup/SPIRV-Tools/archive/bae21b0eccf2959ae63addd37723403a30eb1070.tar.gz
		URL_HASH SHA256=a8dc95612d2d8f75b3b5a71030043f3bfb72e5038c446d6ca49a997b50482521
		SOURCE_SUBDIR _bael_populate_only
	)
	FetchContent_MakeAvailable(bael_glslang bael_spirv_headers bael_spirv_tools)

	set(SPIRV-Headers_SOURCE_DIR "${bael_spirv_headers_SOURCE_DIR}")
	set(spirv-tools_SOURCE_DIR "${bael_spirv_tools_SOURCE_DIR}")
	set(glslang_SOURCE_DIR "${bael_glslang_SOURCE_DIR}")
	add_subdirectory("${bael_spirv_tools_SOURCE_DIR}" "${CMAKE_CURRENT_BINARY_DIR}/_deps/bael_spirv_tools-build" EXCLUDE_FROM_ALL)
	add_subdirectory("${bael_glslang_SOURCE_DIR}" "${CMAKE_CURRENT_BINARY_DIR}/_deps/bael_glslang-build" EXCLUDE_FROM_ALL)

	set(SHADERC_GLSLANG_DIR "${bael_glslang_SOURCE_DIR}" CACHE PATH "" FORCE)
	set(SHADERC_SPIRV_HEADERS_DIR "${bael_spirv_headers_SOURCE_DIR}" CACHE PATH "" FORCE)
	set(SHADERC_SPIRV_TOOLS_DIR "${bael_spirv_tools_SOURCE_DIR}" CACHE PATH "" FORCE)
	FetchContent_Declare(bael_shaderc
		URL https://github.com/google/shaderc/archive/refs/tags/v2026.5.tar.gz
		URL_HASH SHA256=3fc77a44b18ab866009575675fb0cfd0c2953677d78d78e99b787f898c8b0d4b
		EXCLUDE_FROM_ALL
	)
	FetchContent_MakeAvailable(bael_shaderc)

	set_target_properties(shaderc_shared shaderc_combined PROPERTIES EXCLUDE_FROM_ALL TRUE)

	FetchContent_Declare(bael_spirv_reflect_source
		URL https://github.com/KhronosGroup/SPIRV-Reflect/archive/add6af02277f4dbe88319e90612cdc1721bf9815.tar.gz
		URL_HASH SHA256=4312fd8fcc876b8c1acf8952c5df6999b33d57602b172e8336d54243f6f2380e
		SOURCE_SUBDIR _bael_populate_only
	)
	FetchContent_MakeAvailable(bael_spirv_reflect_source)
	add_library(bael_spirv_reflect STATIC
		"${bael_spirv_reflect_source_SOURCE_DIR}/spirv_reflect.c"
	)
	target_include_directories(bael_spirv_reflect PUBLIC
		"${bael_spirv_reflect_source_SOURCE_DIR}"
	)
	set_target_properties(bael_spirv_reflect PROPERTIES POSITION_INDEPENDENT_CODE ON)
endfunction()

function(bael_resolve_vma)
	FetchContent_Declare(bael_vma
		URL https://github.com/GPUOpen-LibrariesAndSDKs/VulkanMemoryAllocator/archive/refs/tags/v3.5.0.tar.gz
		URL_HASH SHA256=c5f3db848fca9cb9726b41f256cc3007773321fa92a86d1e0902e66474e8a9e3
		SOURCE_SUBDIR bael-unused
	)
	FetchContent_MakeAvailable(bael_vma)
	target_include_directories(bael_vulkan PRIVATE "${bael_vma_SOURCE_DIR}/include")
	install(FILES "${bael_vma_SOURCE_DIR}/LICENSE.txt"
		DESTINATION "${BAEL_HDLL_DESTINATION}" RENAME LICENSE_VMA.txt)
endfunction()
