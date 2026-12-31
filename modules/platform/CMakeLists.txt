target_sources(bael PRIVATE
	native/init.c
	native/hints.c
	native/system.c
	native/time.c
	native/input/events.c
	native/input/gamepad.c
	native/input/joystick.c
	native/input/keyboard.c
	native/input/mouse.c
	native/input/touch.c
	native/input/pen.c
	native/window/clipboard.c
	native/window/cursor.c
	native/window/display.c
	native/window/dragdrop.c
	native/window/file_dialog.c
	native/window/tray.c
	native/window/window.c
	native/graphics.c
	native/native_window.c
)
target_include_directories(bael PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/native")
target_link_libraries(bael PRIVATE ${BAEL_SDL3_TARGET})

target_compile_definitions(bael PRIVATE BAEL_PLATFORM_BUILD)
if(BAEL_BUILD_METAL)
	target_compile_definitions(bael PRIVATE BAEL_HAS_METAL)
endif()
if(BAEL_BUILD_TESTS)
	target_compile_definitions(bael PRIVATE BAEL_BUILD_TESTS)
endif()

if(WIN32)
	target_sources(bael PRIVATE
		native/windows/borderless.c
		native/windows/icon.c
		native/windows/theme.c
	)
	target_link_libraries(bael PRIVATE winmm dwmapi advapi32)
endif()

if(BAEL_BUILD_VULKAN)
	target_compile_definitions(bael PRIVATE BAEL_HAS_VULKAN)
	target_link_libraries(bael PRIVATE Vulkan::Headers)
endif()
