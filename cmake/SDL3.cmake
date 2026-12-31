include(FetchContent)
include("${CMAKE_CURRENT_LIST_DIR}/SDLEGL.cmake")

function(bael_resolve_sdl3)
	if(TARGET ${BAEL_SDL3_TARGET})
		bael_patch_sdl_egl()
		return()
	endif()

	if(BAEL_WINDOWS_LEGACY)
		set(SDL_GPU OFF CACHE BOOL "" FORCE)
		set(SDL_RENDER_D3D12 OFF CACHE BOOL "" FORCE)
		set(SDL_VULKAN OFF CACHE BOOL "" FORCE)
	endif()

	set(SDL_TEST OFF CACHE BOOL "" FORCE)
	set(SDL_TESTS OFF CACHE BOOL "" FORCE)
	if(BAEL_SDL3_SHARED)
		set(SDL_SHARED ON CACHE BOOL "" FORCE)
		set(SDL_STATIC OFF CACHE BOOL "" FORCE)
	else()
		set(SDL_SHARED OFF CACHE BOOL "" FORCE)
		set(SDL_STATIC ON CACHE BOOL "" FORCE)
	endif()
	set(SDL_STATIC_PIC ON CACHE BOOL "" FORCE)
	set(CMAKE_POSITION_INDEPENDENT_CODE ON)

	if(BAEL_SDL3_SOURCE_DIR)
		if(NOT EXISTS "${BAEL_SDL3_SOURCE_DIR}/CMakeLists.txt")
			message(FATAL_ERROR "BAEL_SDL3_SOURCE_DIR is not an SDL3 source tree: ${BAEL_SDL3_SOURCE_DIR}")
		endif()
		add_subdirectory("${BAEL_SDL3_SOURCE_DIR}" "${CMAKE_CURRENT_BINARY_DIR}/_deps/sdl3-build" EXCLUDE_FROM_ALL)
	else()
		FetchContent_Declare(
			SDL3
			URL https://github.com/libsdl-org/SDL/releases/download/release-3.4.22/SDL3-3.4.22.tar.gz
			URL_HASH SHA256=60311d7eb782ba4db8dcf29c01c25e04071973a464a31dd96016dcdbe3ec9427
			EXCLUDE_FROM_ALL
		)
		FetchContent_MakeAvailable(SDL3)
	endif()

	if(NOT TARGET ${BAEL_SDL3_TARGET})
		message(FATAL_ERROR "The selected SDL3 target was not created.")
	endif()
	bael_patch_sdl_egl()
endfunction()
