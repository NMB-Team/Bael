set(_sources
    native/extension.c
    native/engine_api.c
    native/device_api.c
    native/buffer_api.c
    native/decode.c
    native/group_api.c
    native/sound_api.c
    native/stream_api.c
    native/pcm_sink_api.c
    native/pcm_stream_sink_api.c
    native/queue_api.c
    native/dsp.c
    native/hrtf.c
)
bael_register_module(audio ${_sources})
if(NOT BAEL_BUILD_AUDIO)
    return()
endif()

include(FetchContent)
set(CMAKE_POLICY_VERSION_MINIMUM 3.5)
set(CMAKE_POLICY_DEFAULT_CMP0077 NEW)
set(BUILD_SHARED_LIBS OFF)
set(BUILD_TESTING OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
# keep codec extensions such as alloca local to audio
set(CMAKE_C_STANDARD 99)
set(CMAKE_C_EXTENSIONS ON)
set(INSTALL_CMAKE_PACKAGE_MODULE OFF)
set(MINIAUDIO_INSTALL OFF)
set(MINIAUDIO_NO_EXTRA_NODES ON)
set(OPUS_BUILD_TESTING OFF)
set(OPUS_BUILD_PROGRAMS OFF)
if(MSVC)
    # keep the Opus 1.6.1 AVX workaround from the original binding
    set(OPUS_X86_MAY_HAVE_AVX2 OFF CACHE BOOL "Enable Opus AVX2 runtime dispatch")
endif()

function(bael_audio_disable_msvc_warnings target)
    if(MSVC AND TARGET ${target})
        target_compile_options(${target} PRIVATE /wd4244 /wd4267 /wd4305 /wd4996)
    endif()
endfunction()

# pin static codecs so playback stays independent of host libraries
if(NOT TARGET ogg)
    FetchContent_Declare(ogg
        URL https://downloads.xiph.org/releases/ogg/libogg-1.3.6.tar.xz
        URL_HASH SHA256=5c8253428e181840cd20d41f3ca16557a9cc04bad4a3d04cce84808677fa1061
        EXCLUDE_FROM_ALL)
    FetchContent_MakeAvailable(ogg)
endif()
set(OGG_FOUND TRUE)
if(TARGET ogg AND DEFINED ogg_SOURCE_DIR)
    set(OGG_INCLUDE_DIR "${ogg_SOURCE_DIR}/include")
endif()
set(OGG_LIBRARY ogg)
if(NOT TARGET vorbisfile)
    FetchContent_Declare(vorbis
        URL https://downloads.xiph.org/releases/vorbis/libvorbis-1.3.7.tar.xz
        URL_HASH SHA256=b33cc4934322bcbf6efcbacf49e3ca01aadbea4114ec9589d1b1e9d20f72954b
        EXCLUDE_FROM_ALL)
    FetchContent_MakeAvailable(vorbis)
endif()
if(NOT TARGET opus)
    FetchContent_Declare(opus
        URL https://codeload.github.com/xiph/opus/tar.gz/refs/tags/v1.6.1
        URL_HASH SHA256=bf0b97ec7a65890b8db90ef94c4d6c18de12584c3085031953a10986f5917745
        EXCLUDE_FROM_ALL)
    FetchContent_MakeAvailable(opus)
endif()
if(CMAKE_C_COMPILER_ID STREQUAL "MSVC")
    # opus 1.6.1 may pass a clang-specific option to cl
    get_target_property(opus_sources opus SOURCES)
    foreach(opus_source IN LISTS opus_sources)
        get_filename_component(opus_source_path "${opus_source}" ABSOLUTE BASE_DIR "${opus_SOURCE_DIR}")
        get_property(opus_source_flags SOURCE "${opus_source_path}" TARGET_DIRECTORY opus PROPERTY COMPILE_FLAGS)
        if(opus_source_flags STREQUAL "-msse4.1")
            set_property(SOURCE "${opus_source_path}" TARGET_DIRECTORY opus PROPERTY COMPILE_FLAGS "")
        endif()
    endforeach()
endif()
if(NOT TARGET opusfile)
    FetchContent_Declare(opusfile_source
        URL https://codeload.github.com/xiph/opusfile/tar.gz/refs/tags/v0.12
        URL_HASH SHA256=a20a1dff1cdf0719d1e995112915e9966debf1470ee26bb31b2f510ccf00ef40
        EXCLUDE_FROM_ALL)
    FetchContent_MakeAvailable(opusfile_source)
    add_library(opusfile STATIC
        "${opusfile_source_SOURCE_DIR}/src/info.c"
        "${opusfile_source_SOURCE_DIR}/src/internal.c"
        "${opusfile_source_SOURCE_DIR}/src/opusfile.c"
        "${opusfile_source_SOURCE_DIR}/src/stream.c")
    target_include_directories(opusfile PUBLIC
        "${opusfile_source_SOURCE_DIR}/include"
        "${opusfile_source_SOURCE_DIR}/src")
    target_link_libraries(opusfile PUBLIC opus ogg)
    if(WIN32)
        target_compile_definitions(opusfile PRIVATE _CRT_SECURE_NO_WARNINGS)
    endif()
endif()

FetchContent_Declare(miniaudio_source
    URL https://codeload.github.com/mackron/miniaudio/tar.gz/877ea4a7c2601c7b0f2a44e83dfac42e6470fea6
    URL_HASH SHA256=b142cefa199ec27cfe77c5da7514d4a82fdc208444dd0abef947efeada14b60d
    EXCLUDE_FROM_ALL)
FetchContent_MakeAvailable(miniaudio_source)

if(BAEL_BUILD_STEAMAUDIO)
    if(WIN32 AND BAEL_WINDOWS_X64)
        set(_phonon_lib "lib/windows-x64/phonon.dll")
    elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|AMD64|amd64)$")
        set(_phonon_lib "lib/linux-x64/libphonon.so")
    elseif(APPLE)
        set(_phonon_lib "lib/osx/libphonon.dylib")
    else()
        message(FATAL_ERROR "Steam Audio 4.8.1 SDK does not provide a compatible desktop binary for this target.")
    endif()
    if(BAEL_STEAMAUDIO_ROOT)
        set(_phonon_root "${BAEL_STEAMAUDIO_ROOT}")
    else()
        FetchContent_Declare(steamaudio
            URL https://github.com/ValveSoftware/steam-audio/releases/download/v4.8.1/steamaudio_4.8.1.zip
            URL_HASH SHA256=4a0aa5ec1176f38f0b0993a37c2259d9e86f27e22d5e24f83ec4c3cb9a1d5449
            SOURCE_SUBDIR intentionally-no-cmake)
        FetchContent_MakeAvailable(steamaudio)
        set(_phonon_root "${steamaudio_SOURCE_DIR}")
    endif()
    if(EXISTS "${_phonon_root}/steamaudio/include/phonon.h")
        string(APPEND _phonon_root "/steamaudio")
    endif()
    if(NOT EXISTS "${_phonon_root}/include/phonon.h" OR
        NOT EXISTS "${_phonon_root}/${_phonon_lib}" OR NOT EXISTS "${_phonon_root}/THIRDPARTY.md")
        message(FATAL_ERROR "Steam Audio SDK headers, desktop runtime, or third-party notices missing: ${_phonon_root}")
    endif()
    file(READ "${_phonon_root}/include/phonon_version.h" _phonon_version)
    if(NOT _phonon_version MATCHES "STEAMAUDIO_VERSION_MAJOR 4" OR
        NOT _phonon_version MATCHES "STEAMAUDIO_VERSION_MINOR 8" OR
        NOT _phonon_version MATCHES "STEAMAUDIO_VERSION_PATCH 1")
        message(FATAL_ERROR "Bael requires the pinned Steam Audio 4.8.1 SDK.")
    endif()
    add_compile_definitions(BAEL_HAS_STEAMAUDIO)
    include_directories("${_phonon_root}/include")
endif()

set(_libraries libminta miniaudio miniaudio_common_options
    miniaudio_libvorbis miniaudio_libopus libvorbis_interface libopus_interface ${CMAKE_DL_LIBS})
foreach(_target IN ITEMS ogg vorbis vorbisfile vorbisenc opus opusfile miniaudio miniaudio_libvorbis miniaudio_libopus)
    bael_audio_disable_msvc_warnings(${_target})
endforeach()
bael_add_module(audio ${_sources})
bael_use_allocator(bael_audio)
target_include_directories(bael_audio PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/native")
target_link_libraries(bael_audio PRIVATE ${_libraries})
set_target_properties(bael_audio PROPERTIES C_STANDARD 99 C_STANDARD_REQUIRED ON)
bael_audio_disable_msvc_warnings(bael_audio)
if(BAEL_BUILD_STEAMAUDIO)
    bael_stage_runtime(bael_audio "${_phonon_root}/${_phonon_lib}")
    install(FILES LICENSE_STEAMAUDIO DESTINATION "${BAEL_HDLL_DESTINATION}/licenses/audio")
    install(FILES "${_phonon_root}/THIRDPARTY.md" DESTINATION "${BAEL_HDLL_DESTINATION}/licenses/audio" RENAME STEAMAUDIO_THIRDPARTY.md)
endif()

install(FILES LICENSE_MINIAUDIO DESTINATION "${BAEL_HDLL_DESTINATION}/licenses/audio")
foreach(_codec IN ITEMS ogg vorbis opus opusfile_source)
    if(DEFINED ${_codec}_SOURCE_DIR AND EXISTS "${${_codec}_SOURCE_DIR}/COPYING")
        install(FILES "${${_codec}_SOURCE_DIR}/COPYING" DESTINATION "${BAEL_HDLL_DESTINATION}/licenses/audio" RENAME LICENSE_${_codec})
    endif()
endforeach()

if(BAEL_BUILD_TESTS)
    function(bael_audio_stage_test_runtime target)
        if(WIN32)
            get_target_property(_imported libminta IMPORTED)
            if(_imported)
                get_target_property(_import_library libminta IMPORTED_LOCATION)
                get_filename_component(_runtime_dir "${_import_library}" DIRECTORY)
                set(_runtime "${_runtime_dir}/libminta.dll")
            else()
                set(_runtime "$<TARGET_FILE:libminta>")
            endif()
            add_custom_command(TARGET ${target} POST_BUILD
                COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${_runtime}" "$<TARGET_FILE_DIR:${target}>"
                VERBATIM)
        endif()
    endfunction()
    add_executable(bael_audio_hrtf_test tests/hrtf.c native/hrtf.c)
    target_include_directories(bael_audio_hrtf_test PRIVATE native)
    if(BAEL_BUILD_STEAMAUDIO)
        target_compile_definitions(bael_audio_hrtf_test PRIVATE BAEL_HRTF_ALLOC_TEST)
    endif()
    target_link_libraries(bael_audio_hrtf_test PRIVATE ${CMAKE_DL_LIBS})
    if(UNIX)
        target_link_libraries(bael_audio_hrtf_test PRIVATE m)
    endif()
    add_executable(bael_audio_hrtf_queue_test tests/hrtf_queue.c ${_sources})
    bael_use_allocator(bael_audio_hrtf_queue_test)
    target_include_directories(bael_audio_hrtf_queue_test PRIVATE native)
    target_link_libraries(bael_audio_hrtf_queue_test PRIVATE ${_libraries})
    bael_audio_stage_test_runtime(bael_audio_hrtf_queue_test)
    foreach(_test IN ITEMS bael_audio_hrtf_test bael_audio_hrtf_queue_test)
        add_test(NAME ${_test} COMMAND ${_test})
        set_tests_properties(${_test} PROPERTIES LABELS audio TIMEOUT 60)
        if(BAEL_BUILD_STEAMAUDIO)
            add_custom_command(TARGET ${_test} POST_BUILD
                COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${_phonon_root}/${_phonon_lib}" "$<TARGET_FILE_DIR:${_test}>" VERBATIM)
            if(APPLE)
                set_target_properties(${_test} PROPERTIES BUILD_RPATH "@loader_path")
            elseif(UNIX)
                set_target_properties(${_test} PROPERTIES BUILD_RPATH "$ORIGIN")
                set_tests_properties(${_test} PROPERTIES ENVIRONMENT "LD_LIBRARY_PATH=$<TARGET_FILE_DIR:${_test}>:$ENV{LD_LIBRARY_PATH}")
            endif()
        endif()
    endforeach()
    add_executable(bael_audio_timing_test tests/timing.c ${_sources})
    bael_use_allocator(bael_audio_timing_test)
    target_include_directories(bael_audio_timing_test PRIVATE native)
    target_link_libraries(bael_audio_timing_test PRIVATE ${_libraries})
    set_target_properties(bael_audio_timing_test PROPERTIES C_STANDARD 99 C_STANDARD_REQUIRED ON)
    bael_audio_disable_msvc_warnings(bael_audio_timing_test)
    bael_audio_stage_test_runtime(bael_audio_timing_test)
    add_test(NAME bael_audio_timing COMMAND bael_audio_timing_test)
    set_tests_properties(bael_audio_timing PROPERTIES LABELS audio TIMEOUT 60)
    add_executable(bael_audio_loader_test tests/module_loader.c
        "${BAEL_SOURCE_DIR}/modules/core/native/module_loader.c")
    target_include_directories(bael_audio_loader_test PRIVATE "${BAEL_SOURCE_DIR}/modules/core/native")
    target_link_libraries(bael_audio_loader_test PRIVATE libminta ${BAEL_SDL3_TARGET})
    bael_enable_c23_nullptr(bael_audio_loader_test)
    set_target_properties(bael_audio_loader_test PROPERTIES C_STANDARD 23 C_STANDARD_REQUIRED ON)
    add_dependencies(bael_audio_loader_test bael_audio)
    bael_audio_stage_test_runtime(bael_audio_loader_test)
    add_test(NAME bael_audio_loader COMMAND bael_audio_loader_test)
    set_tests_properties(bael_audio_loader PROPERTIES LABELS audio TIMEOUT 30
        WORKING_DIRECTORY "$<TARGET_FILE_DIR:bael_audio>")
    if(UNIX)
        set_tests_properties(bael_audio_loader PROPERTIES
            ENVIRONMENT "LD_LIBRARY_PATH=$<TARGET_FILE_DIR:bael_audio>:$ENV{LD_LIBRARY_PATH};DYLD_LIBRARY_PATH=$<TARGET_FILE_DIR:bael_audio>:$ENV{DYLD_LIBRARY_PATH}")
    elseif(WIN32)
        set_tests_properties(bael_audio_loader PROPERTIES
            ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:bael_audio>")
    endif()
    add_executable(bael_audio_hlc_proxy_test tests/hlc_proxy.c)
    target_link_libraries(bael_audio_hlc_proxy_test PRIVATE bael libminta)
    add_dependencies(bael_audio_hlc_proxy_test bael_audio)
    bael_audio_stage_test_runtime(bael_audio_hlc_proxy_test)
    add_test(NAME bael_audio_hlc_proxy COMMAND bael_audio_hlc_proxy_test)
    set_tests_properties(bael_audio_hlc_proxy PROPERTIES LABELS audio TIMEOUT 10
        WORKING_DIRECTORY "$<TARGET_FILE_DIR:bael_audio>")
    if(UNIX)
        set_tests_properties(bael_audio_hlc_proxy PROPERTIES
            ENVIRONMENT "LD_LIBRARY_PATH=$<TARGET_FILE_DIR:bael_audio>:$ENV{LD_LIBRARY_PATH};DYLD_LIBRARY_PATH=$<TARGET_FILE_DIR:bael_audio>:$ENV{DYLD_LIBRARY_PATH}")
    elseif(WIN32)
        set_tests_properties(bael_audio_hlc_proxy PROPERTIES
            ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:bael_audio>")
    endif()
    add_executable(bael_audio_dsp_test tests/dsp.c native/dsp.c)
    bael_use_allocator(bael_audio_dsp_test)
    target_include_directories(bael_audio_dsp_test PRIVATE native)
    if(UNIX)
        target_link_libraries(bael_audio_dsp_test PRIVATE m)
    endif()
    set_target_properties(bael_audio_dsp_test PROPERTIES C_STANDARD 99 C_STANDARD_REQUIRED ON)
    add_test(NAME bael_audio_dsp COMMAND bael_audio_dsp_test)
    set_tests_properties(bael_audio_dsp PROPERTIES LABELS audio TIMEOUT 20)
    add_executable(bael_audio_queue_test tests/queue.c ${_sources})
    bael_use_allocator(bael_audio_queue_test)
    target_include_directories(bael_audio_queue_test PRIVATE native)
    target_link_libraries(bael_audio_queue_test PRIVATE ${_libraries})
    set_target_properties(bael_audio_queue_test PROPERTIES C_STANDARD 99 C_STANDARD_REQUIRED ON)
    bael_audio_disable_msvc_warnings(bael_audio_queue_test)
    bael_audio_stage_test_runtime(bael_audio_queue_test)
    add_test(NAME bael_audio_queue COMMAND bael_audio_queue_test)
    set_tests_properties(bael_audio_queue PROPERTIES LABELS audio TIMEOUT 60)
endif()
