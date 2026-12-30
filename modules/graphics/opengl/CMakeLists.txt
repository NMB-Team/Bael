set(_sources
	native/context.c
	native/gl.c
)
bael_register_module(opengl ${_sources})
if(NOT BAEL_BUILD_OPENGL)
	return()
endif()

bael_add_module(opengl ${_sources})
bael_use_allocator(bael_opengl)
bael_enable_c23_nullptr(bael_opengl)
target_include_directories(bael_opengl PRIVATE
	"${BAEL_SOURCE_DIR}/modules/platform/native"
	"${CMAKE_CURRENT_SOURCE_DIR}/native"
)
if(WIN32 AND NOT MINGW)
	target_include_directories(bael_opengl PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/native/include")
endif()
target_link_libraries(bael_opengl PRIVATE libminta bael)
find_package(Threads REQUIRED)
target_link_libraries(bael_opengl PRIVATE Threads::Threads)
if(APPLE)
	find_package(OpenGL REQUIRED)
	target_compile_definitions(bael_opengl PRIVATE GL_SILENCE_DEPRECATION)
	target_link_libraries(bael_opengl PRIVATE OpenGL::GL)
elseif(WIN32)
	target_link_libraries(bael_opengl PRIVATE opengl32)
elseif(ANDROID)
	target_link_libraries(bael_opengl PRIVATE GLESv3)
else()
	find_package(OpenGL REQUIRED)
	target_link_libraries(bael_opengl PRIVATE OpenGL::GL)
endif()
