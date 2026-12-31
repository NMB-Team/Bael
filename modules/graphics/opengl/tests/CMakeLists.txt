if(WIN32 AND NOT MINGW)
	add_executable(bael_opengl_capabilities_test opengl_capabilities.c)
	bael_use_allocator(bael_opengl_capabilities_test)
	bael_enable_c23_nullptr(bael_opengl_capabilities_test)
	target_include_directories(bael_opengl_capabilities_test PRIVATE
		"${BAEL_SOURCE_DIR}/modules/platform/native"
		"${BAEL_SOURCE_DIR}/modules/graphics/opengl/native/include"
	)
	target_link_libraries(bael_opengl_capabilities_test PRIVATE libminta opengl32)
	add_test(NAME bael_opengl_capabilities COMMAND bael_opengl_capabilities_test)
	set_tests_properties(bael_opengl_capabilities PROPERTIES
		LABELS opengl
		TIMEOUT 60
		ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:libminta>"
	)
endif()

find_program(BAEL_GLSLANG_VALIDATOR NAMES glslangValidator HINTS "$ENV{VULKAN_SDK}/Bin")
if(BAEL_HAXE_EXECUTABLE AND BAEL_GLSLANG_VALIDATOR)
	add_test(NAME bael_opengl_validation_shaders
		COMMAND "${BAEL_HAXE_EXECUTABLE}" -cp "${CMAKE_CURRENT_SOURCE_DIR}"
			--run OpenGLValidationTest
			"${BAEL_SOURCE_DIR}/modules/graphics/opengl/src/bael/opengl/OpenGL.hx"
			"${BAEL_GLSLANG_VALIDATOR}"
			"${CMAKE_CURRENT_BINARY_DIR}/opengl-validation"
	)
	set_tests_properties(bael_opengl_validation_shaders PROPERTIES LABELS opengl)
endif()

add_executable(bael_opengl_sdl_failures_test opengl_sdl_failures.c)
bael_enable_c23_nullptr(bael_opengl_sdl_failures_test)
target_include_directories(bael_opengl_sdl_failures_test PRIVATE "${BAEL_SOURCE_DIR}/modules/platform/native")
target_link_libraries(bael_opengl_sdl_failures_test PRIVATE ${BAEL_SDL3_TARGET})
add_test(NAME bael_opengl_sdl_failures COMMAND bael_opengl_sdl_failures_test)
set_tests_properties(bael_opengl_sdl_failures PROPERTIES LABELS opengl)
