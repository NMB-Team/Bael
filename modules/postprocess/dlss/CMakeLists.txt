set(_sources native/dlss.cpp)
bael_register_module(dlss ${_sources})
if(NOT BAEL_BUILD_DLSS)
	return()
endif()

set(_BAEL_STREAMLINE_ROOT_HINTS
	"${CMAKE_CURRENT_SOURCE_DIR}/native/streamline"
)
if(BAEL_STREAMLINE_SDK_ROOT)
	list(APPEND _BAEL_STREAMLINE_ROOT_HINTS "${BAEL_STREAMLINE_SDK_ROOT}")
endif()
if(DEFINED ENV{STREAMLINE_SDK})
	list(APPEND _BAEL_STREAMLINE_ROOT_HINTS "$ENV{STREAMLINE_SDK}")
endif()
set(_BAEL_STREAMLINE_RUNTIME_FILES)
foreach(_runtime_name
	sl.interposer.dll
	sl.common.dll
	sl.pcl.dll
	sl.reflex.dll
	sl.dlss.dll
	sl.dlss_g.dll
	nvngx_dlss.dll
	nvngx_dlssg.dll
)
	unset(_runtime_file)
	find_file(_runtime_file
		NAMES "${_runtime_name}"
		HINTS ${_BAEL_STREAMLINE_ROOT_HINTS}
		PATH_SUFFIXES bin/x64 x64
		NO_CACHE
	)
	if(NOT _runtime_file)
		message(FATAL_ERROR "DLSS requires ${_runtime_name}. Set BAEL_STREAMLINE_SDK_ROOT or STREAMLINE_SDK to a Streamline SDK with the Windows x64 runtime files.")
	endif()
	list(APPEND _BAEL_STREAMLINE_RUNTIME_FILES "${_runtime_file}")
endforeach()

bael_add_module(dlss ${_sources})
target_include_directories(bael_dlss PRIVATE
	"${CMAKE_CURRENT_SOURCE_DIR}/native/streamline"
)
target_link_libraries(bael_dlss PRIVATE
	libminta
	dxgi
	user32
	bael_postprocess_common
)
if(BAEL_BUILD_VULKAN)
	target_compile_definitions(bael_dlss PRIVATE BAEL_POSTPROCESS_VULKAN)
	target_link_libraries(bael_dlss PRIVATE Vulkan::Headers)
endif()
bael_stage_runtime(bael_dlss ${_BAEL_STREAMLINE_RUNTIME_FILES})
install(
	FILES "${CMAKE_CURRENT_SOURCE_DIR}/LICENSE_STREAMLINE"
	DESTINATION "${BAEL_HDLL_DESTINATION}"
)
