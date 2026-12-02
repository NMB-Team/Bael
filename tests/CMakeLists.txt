find_program(BAEL_HAXE_EXECUTABLE NAMES haxe)
find_program(BAEL_MINTA_EXECUTABLE NAMES minta
	HINTS
		"${BAEL_MINTA_ROOT}"
		"${BAEL_MINTA_ROOT}/build"
		"${BAEL_MINTA_ROOT}/build/bin"
)

add_subdirectory("${BAEL_SOURCE_DIR}/modules/platform/tests" platform)

add_executable(bael_jobs_test jobs.cpp "${BAEL_SOURCE_DIR}/modules/core/native/jobs.cpp")
target_include_directories(bael_jobs_test PRIVATE "${BAEL_SOURCE_DIR}/modules/core/native")
target_link_libraries(bael_jobs_test PRIVATE Threads::Threads)
add_test(NAME bael_jobs COMMAND bael_jobs_test)
set_tests_properties(bael_jobs PROPERTIES LABELS core TIMEOUT 30)

add_executable(bael_world_culling_test world_culling.cpp "${BAEL_SOURCE_DIR}/modules/core/native/jobs.cpp")
target_include_directories(bael_world_culling_test PRIVATE "${BAEL_SOURCE_DIR}/modules/core/native")
target_link_libraries(bael_world_culling_test PRIVATE bael_world_culling Threads::Threads)
add_test(NAME bael_world_culling COMMAND bael_world_culling_test)
set_tests_properties(bael_world_culling PROPERTIES LABELS core TIMEOUT 30)

if(BAEL_BUILD_VULKAN OR BAEL_BUILD_D3D12)
	add_executable(bael_indexed_commands_test indexed_commands.c)
	target_link_libraries(bael_indexed_commands_test PRIVATE libminta)
	add_test(NAME bael_indexed_commands COMMAND bael_indexed_commands_test)
	set_tests_properties(bael_indexed_commands PROPERTIES LABELS graphics)
endif()

if(BAEL_BUILD_OPENGL)
	add_subdirectory("${BAEL_SOURCE_DIR}/modules/graphics/opengl/tests" opengl)
endif()
if(BAEL_BUILD_VMA)
	add_subdirectory("${BAEL_SOURCE_DIR}/modules/graphics/vulkan/tests" vulkan)
endif()
if(BAEL_BUILD_D3D12MA)
	add_subdirectory("${BAEL_SOURCE_DIR}/modules/graphics/d3d12/tests" d3d12)
endif()

if(BAEL_BUILD_OPENGL)
	find_program(BAEL_HAXELIB_EXECUTABLE NAMES haxelib)
	if(BAEL_HAXE_EXECUTABLE AND BAEL_HAXELIB_EXECUTABLE)
		execute_process(COMMAND "${BAEL_HAXELIB_EXECUTABLE}" path heaps
			RESULT_VARIABLE _BAEL_HEAPS_RESULT OUTPUT_QUIET ERROR_QUIET
		)
		if(_BAEL_HEAPS_RESULT EQUAL 0)
			add_test(NAME bael_opengl_readback_lifecycle
				COMMAND "${BAEL_HAXE_EXECUTABLE}" --cwd "${BAEL_SOURCE_DIR}" workspace.hxml
					-lib heaps -cp "${CMAKE_CURRENT_SOURCE_DIR}"
					--run OpenGLReadbackTest
			)
			set_tests_properties(bael_opengl_readback_lifecycle PROPERTIES
				LABELS "opengl;integration"
				WORKING_DIRECTORY "${BAEL_SOURCE_DIR}" TIMEOUT 45
			)
		endif()
	endif()
endif()

cmake_path(ABSOLUTE_PATH BAEL_HDLL_DESTINATION BASE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}" NORMALIZE OUTPUT_VARIABLE _destination)
cmake_path(IS_PREFIX CMAKE_CURRENT_BINARY_DIR "${_destination}" NORMALIZE _relative_destination)
if(NOT IS_ABSOLUTE "${BAEL_HDLL_DESTINATION}" AND _relative_destination)
	get_property(_modules DIRECTORY "${BAEL_SOURCE_DIR}" PROPERTY BAEL_NATIVE_MODULES)
	set(_enabled_modules)
	foreach(_module IN LISTS _modules)
		if(TARGET bael_${_module})
			list(APPEND _enabled_modules "${_module}")
		endif()
	endforeach()
	get_property(_runtimes DIRECTORY "${BAEL_SOURCE_DIR}" PROPERTY BAEL_RUNTIME_FILES)

	add_test(NAME bael_native_package
		COMMAND "${CMAKE_COMMAND}"
			"-DBUILD_DIR=${BAEL_BINARY_DIR}"
			"-DCONFIG=$<CONFIG>"
			"-DDESTINATION=${BAEL_HDLL_DESTINATION}"
			"-DMODULES=${_enabled_modules}"
			"-DRUNTIMES=${_runtimes}"
			"-DMSVC_PACKAGE=${MSVC}"
			-P "${CMAKE_CURRENT_SOURCE_DIR}/verify_native_package.cmake"
	)
	set_tests_properties(bael_native_package PROPERTIES LABELS "integration;platform;${_enabled_modules}")
endif()
