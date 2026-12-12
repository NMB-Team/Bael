set(BAEL_MINTA_ROOT "" CACHE PATH "Path to a MintaVM source checkout.")
set(BAEL_MINTA_LIBRARY "" CACHE FILEPATH "Path to the MintaVM library for standalone builds.")

function(bael_resolve_minta)
	if(TARGET libminta)
		return()
	endif()

	if(NOT BAEL_MINTA_ROOT)
		message(FATAL_ERROR "BAEL_MINTA_ROOT is required for a standalone build.")
	endif()

	unset(BAEL_MINTA_INCLUDE_DIR CACHE)
	find_path(BAEL_MINTA_INCLUDE_DIR
		NAMES hl.h
		HINTS "${BAEL_MINTA_ROOT}/include"
		NO_DEFAULT_PATH
	)
	if(NOT BAEL_MINTA_INCLUDE_DIR)
		message(FATAL_ERROR "MintaVM headers were not found. Set BAEL_MINTA_ROOT to a MintaVM checkout containing include/hl.h.")
	endif()

	if(NOT BAEL_MINTA_LIBRARY)
		unset(BAEL_MINTA_LIBRARY CACHE)
		find_library(BAEL_MINTA_LIBRARY
			NAMES libminta minta
			HINTS
				"${BAEL_MINTA_ROOT}/build"
				"${BAEL_MINTA_ROOT}/build/bin"
				"${BAEL_MINTA_ROOT}/x64/Release"
		)
	endif()
	if(NOT EXISTS "${BAEL_MINTA_LIBRARY}")
		message(FATAL_ERROR "The MintaVM library was not found. Build MintaVM and set BAEL_MINTA_LIBRARY to the built library or import library.")
	endif()

	add_library(libminta UNKNOWN IMPORTED GLOBAL)
	set_target_properties(libminta PROPERTIES
		IMPORTED_LOCATION "${BAEL_MINTA_LIBRARY}"
		INTERFACE_INCLUDE_DIRECTORIES "${BAEL_MINTA_INCLUDE_DIR}"
	)
endfunction()
