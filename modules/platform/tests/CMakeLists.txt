add_executable(bael_event_translation_test
	event_translation.c
	../native/input/events.c
)
bael_enable_c23_nullptr(bael_event_translation_test)
target_include_directories(bael_event_translation_test PRIVATE
	"${BAEL_SOURCE_DIR}/modules/core/native"
	"${BAEL_SOURCE_DIR}/modules/platform/native"
)
target_link_libraries(bael_event_translation_test PRIVATE libminta SDL3::SDL3)

add_executable(bael_window_flags_test window_flags.c)
bael_enable_c23_nullptr(bael_window_flags_test)
target_include_directories(bael_window_flags_test PRIVATE
	"${BAEL_SOURCE_DIR}/modules/core/native"
	"${BAEL_SOURCE_DIR}/modules/platform/native"
)
target_link_libraries(bael_window_flags_test PRIVATE bael libminta SDL3::Headers)

set(_BAEL_PLATFORM_TESTS bael_window_flags)
if(BAEL_HAXE_EXECUTABLE AND BAEL_MINTA_EXECUTABLE)
	file(GLOB_RECURSE _BAEL_HAXE_SOURCES CONFIGURE_DEPENDS
		"${BAEL_SOURCE_DIR}/modules/platform/src/bael/*.hx"
		"${BAEL_SOURCE_DIR}/modules/graphics/common/src/bael/*.hx"
	)
	set(_BAEL_WINDOW_FLAGS_HL "${CMAKE_CURRENT_BINARY_DIR}/window_flags.hl")
	add_custom_command(
		OUTPUT "${_BAEL_WINDOW_FLAGS_HL}"
		COMMAND "${BAEL_HAXE_EXECUTABLE}"
			--cwd "${BAEL_SOURCE_DIR}" workspace.hxml
			-cp "${CMAKE_CURRENT_SOURCE_DIR}"
			-main WindowFlagsTest
			-hl "${_BAEL_WINDOW_FLAGS_HL}"
		DEPENDS
			WindowFlagsTest.hx
			"${BAEL_SOURCE_DIR}/workspace.hxml"
			${_BAEL_HAXE_SOURCES}
		VERBATIM
	)
	add_custom_target(bael_window_flags_haxe_test ALL
		DEPENDS "${_BAEL_WINDOW_FLAGS_HL}"
	)
	add_dependencies(bael_window_flags_haxe_test bael)
	if(WIN32)
		set(_BAEL_MINTA_TEST_COMMAND "$<TARGET_FILE_DIR:bael>/minta.exe")
	else()
		set(_BAEL_MINTA_TEST_COMMAND "${BAEL_MINTA_EXECUTABLE}")
	endif()
	add_test(NAME bael_window_flags_haxe
		COMMAND "${_BAEL_MINTA_TEST_COMMAND}" "${_BAEL_WINDOW_FLAGS_HL}"
	)
	set_tests_properties(bael_window_flags_haxe PROPERTIES
		WORKING_DIRECTORY "$<TARGET_FILE_DIR:bael>"
	)
	list(APPEND _BAEL_PLATFORM_TESTS bael_window_flags_haxe)

	set(_BAEL_INPUT_EVENTS_HL "${CMAKE_CURRENT_BINARY_DIR}/input_events.hl")
	add_custom_command(
		OUTPUT "${_BAEL_INPUT_EVENTS_HL}"
		COMMAND "${BAEL_HAXE_EXECUTABLE}"
			--cwd "${BAEL_SOURCE_DIR}" workspace.hxml
			-cp "${CMAKE_CURRENT_SOURCE_DIR}"
			-main InputEventsTest
			-hl "${_BAEL_INPUT_EVENTS_HL}"
		DEPENDS
			InputEventsTest.hx
			"${BAEL_SOURCE_DIR}/workspace.hxml"
			${_BAEL_HAXE_SOURCES}
		VERBATIM
	)
	add_custom_target(bael_input_events_haxe_test ALL DEPENDS "${_BAEL_INPUT_EVENTS_HL}")
	add_dependencies(bael_input_events_haxe_test bael_window_flags_haxe_test)
	add_test(NAME bael_input_events_haxe COMMAND "${_BAEL_MINTA_TEST_COMMAND}" "${_BAEL_INPUT_EVENTS_HL}")
	set_tests_properties(bael_input_events_haxe PROPERTIES
		WORKING_DIRECTORY "$<TARGET_FILE_DIR:bael>"
	)
	list(APPEND _BAEL_PLATFORM_TESTS bael_input_events_haxe)
endif()

if(WIN32)
	get_target_property(_BAEL_LIBMINTA_IMPORTED libminta IMPORTED)
	if(_BAEL_LIBMINTA_IMPORTED)
		get_target_property(_BAEL_LIBMINTA_LINK_LIBRARY libminta IMPORTED_LOCATION)
		get_filename_component(_BAEL_LIBMINTA_DIRECTORY "${_BAEL_LIBMINTA_LINK_LIBRARY}" DIRECTORY)
		unset(_BAEL_LIBMINTA_RUNTIME CACHE)
		find_file(_BAEL_LIBMINTA_RUNTIME
			NAMES libminta.dll
			HINTS "${_BAEL_LIBMINTA_DIRECTORY}"
			NO_DEFAULT_PATH
			REQUIRED
		)
	else()
		set(_BAEL_LIBMINTA_RUNTIME "$<TARGET_FILE:libminta>")
	endif()
	add_custom_command(TARGET bael_event_translation_test POST_BUILD
		COMMAND "${CMAKE_COMMAND}" -E copy_if_different
			"${_BAEL_LIBMINTA_RUNTIME}"
			"$<TARGET_FILE_DIR:bael_event_translation_test>"
		COMMAND "${CMAKE_COMMAND}" -E copy_if_different
			"$<TARGET_FILE:SDL3::SDL3>"
			"$<TARGET_FILE_DIR:bael_event_translation_test>"
	)
	add_custom_command(TARGET bael_window_flags_test POST_BUILD
		COMMAND "${CMAKE_COMMAND}" -E copy_if_different
			"${_BAEL_LIBMINTA_RUNTIME}"
			"$<TARGET_FILE_DIR:bael_window_flags_test>"
		COMMAND "${CMAKE_COMMAND}" -E copy_if_different
			"$<TARGET_FILE:bael>"
			"$<TARGET_FILE_DIR:bael_window_flags_test>"
	)
	if(TARGET bael_window_flags_haxe_test)
		add_custom_command(TARGET bael_window_flags_haxe_test POST_BUILD
			COMMAND "${CMAKE_COMMAND}" -E copy_if_different
				"${_BAEL_LIBMINTA_RUNTIME}"
				"$<TARGET_FILE_DIR:bael>"
			COMMAND "${CMAKE_COMMAND}" -E copy_if_different
				"${BAEL_MINTA_EXECUTABLE}"
				"$<TARGET_FILE_DIR:bael>/minta.exe"
		)
	endif()
endif()

add_test(NAME bael_event_translation COMMAND bael_event_translation_test)
add_test(NAME bael_window_flags COMMAND bael_window_flags_test)
set_tests_properties(${_BAEL_PLATFORM_TESTS} PROPERTIES
	ENVIRONMENT "SDL_VIDEODRIVER=dummy"
)
if(APPLE)
	set_tests_properties(bael_event_translation PROPERTIES
		ENVIRONMENT "DYLD_LIBRARY_PATH=$<TARGET_FILE_DIR:libminta>:$ENV{DYLD_LIBRARY_PATH}"
	)
	set_tests_properties(${_BAEL_PLATFORM_TESTS} PROPERTIES
		ENVIRONMENT "SDL_VIDEODRIVER=dummy;DYLD_LIBRARY_PATH=$<TARGET_FILE_DIR:libminta>:$ENV{DYLD_LIBRARY_PATH}"
	)
elseif(NOT WIN32)
	set_tests_properties(bael_event_translation PROPERTIES
		ENVIRONMENT "LD_LIBRARY_PATH=$<TARGET_FILE_DIR:libminta>:$ENV{LD_LIBRARY_PATH}"
	)
	set_tests_properties(${_BAEL_PLATFORM_TESTS} PROPERTIES
		ENVIRONMENT "SDL_VIDEODRIVER=dummy;LD_LIBRARY_PATH=$<TARGET_FILE_DIR:libminta>:$ENV{LD_LIBRARY_PATH}"
	)
endif()

set_tests_properties(bael_event_translation ${_BAEL_PLATFORM_TESTS} PROPERTIES LABELS platform)
