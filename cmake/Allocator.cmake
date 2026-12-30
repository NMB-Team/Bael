include(FetchContent)

function(bael_resolve_allocator)
	if(NOT BAEL_ALLOCATOR MATCHES "^(auto|mimalloc|system)$")
		message(FATAL_ERROR "BAEL_ALLOCATOR must be auto, mimalloc, or system.")
	endif()

	set(_supported OFF)
	if((WIN32 OR APPLE OR CMAKE_SYSTEM_NAME STREQUAL "Linux")
		AND CMAKE_SIZEOF_VOID_P EQUAL 8
		AND NOT CMAKE_GENERATOR_PLATFORM MATCHES "^ARM64EC$"
		AND CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|AMD64|amd64|aarch64|ARM64|arm64)$")
		set(_supported ON)
	endif()

	set(_allocator "${BAEL_ALLOCATOR}")
	if(_allocator STREQUAL "auto")
		if(_supported AND NOT BAEL_WINDOWS_LEGACY)
			set(_allocator mimalloc)
		else()
			set(_allocator system)
		endif()
	elseif(_allocator STREQUAL "mimalloc" AND NOT _supported)
		message(FATAL_ERROR "mimalloc is not enabled for this Bael target; use BAEL_ALLOCATOR=system.")
	endif()
	message(STATUS "Bael native allocator: ${_allocator}")

	if(_allocator STREQUAL "mimalloc" AND (BAEL_BUILD_AUDIO OR BAEL_BUILD_OPENGL OR BAEL_BUILD_VULKAN))
		# use the upstream single translation unit without overriding the CRT
		FetchContent_Declare(bael_mimalloc_source
			URL https://github.com/microsoft/mimalloc/archive/refs/tags/v3.7.3.tar.gz
			URL_HASH SHA256=c588f4c202a6e009258125f163b4964a435aa2c9abc0f158de2a7c8d2682e684
			SOURCE_SUBDIR intentionally-no-cmake)
		FetchContent_MakeAvailable(bael_mimalloc_source)
		add_library(bael_mimalloc STATIC "${bael_mimalloc_source_SOURCE_DIR}/src/static.c")
		set_target_properties(bael_mimalloc PROPERTIES
			C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS ON
			POSITION_INDEPENDENT_CODE ON C_VISIBILITY_PRESET hidden
			INTERPROCEDURAL_OPTIMIZATION OFF INTERPROCEDURAL_OPTIMIZATION_RELEASE OFF)
		target_include_directories(bael_mimalloc PUBLIC "${bael_mimalloc_source_SOURCE_DIR}/include")
		target_compile_definitions(bael_mimalloc PRIVATE MI_STATIC_LIB MI_WIN_NOREDIRECT=1)
		if(WIN32)
			target_link_libraries(bael_mimalloc PRIVATE psapi shell32 user32 advapi32 bcrypt)
		else()
			target_link_libraries(bael_mimalloc PRIVATE Threads::Threads ${CMAKE_DL_LIBS})
		endif()
		install(FILES "${bael_mimalloc_source_SOURCE_DIR}/LICENSE"
			DESTINATION "${BAEL_HDLL_DESTINATION}/licenses" RENAME LICENSE_mimalloc)
	endif()
endfunction()

function(bael_use_allocator target)
	target_include_directories(${target} PRIVATE "${BAEL_SOURCE_DIR}/modules/core/native")
	if(TARGET bael_mimalloc)
		target_compile_definitions(${target} PRIVATE BAEL_USE_MIMALLOC)
		target_link_libraries(${target} PRIVATE bael_mimalloc)
	endif()
endfunction()
