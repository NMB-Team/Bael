set(_sources
	native/bael_video.c
	native/media_decoder.c
	native/frame_buffer_pool.c
	native/frame_queue.c
	native/audio_queue.c
)
bael_register_module(video ${_sources})
if(NOT BAEL_BUILD_VIDEO)
	return()
endif()

# normalize the selection before deriving the SDK cache key
string(TOLOWER "${BAEL_VIDEO_CODECS}" _codecs)
string(REPLACE "," ";" _codecs "${_codecs}")
list(TRANSFORM _codecs STRIP)
list(REMOVE_DUPLICATES _codecs)
list(SORT _codecs)
set(_video_codecs h264 vp8 vp9 av1)
set(_allowed_codecs ${_video_codecs} aac opus vorbis)
set(_has_video OFF)
foreach(_codec IN LISTS _codecs)
	if(NOT _codec IN_LIST _allowed_codecs)
		message(FATAL_ERROR "Unsupported BAEL_VIDEO_CODECS entry: '${_codec}'. Choose from ${_allowed_codecs}.")
	endif()
	if(_codec IN_LIST _video_codecs)
		set(_has_video ON)
	endif()
endforeach()
if(NOT _has_video)
	message(FATAL_ERROR "BAEL_VIDEO_CODECS requires at least one video codec.")
endif()
string(JOIN "," _codec_selection ${_codecs})

find_package(Python3 REQUIRED COMPONENTS Interpreter)
set(_builder "${CMAKE_CURRENT_SOURCE_DIR}/build_ffmpeg.py")
set(_driver "${CMAKE_CURRENT_SOURCE_DIR}/BuildFFmpeg.cmake")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${_builder}" "${_driver}")
file(SHA256 "${_builder}" _profile)
string(TOLOWER "${CMAKE_SYSTEM_PROCESSOR}" _arch)
if(CMAKE_GENERATOR_PLATFORM)
	string(TOLOWER "${CMAKE_GENERATOR_PLATFORM}" _arch)
elseif(CMAKE_OSX_ARCHITECTURES)
	set(_arch "${CMAKE_OSX_ARCHITECTURES}")
endif()
if(_arch MATCHES "^(amd64|x64|x86_64)$")
	set(_arch x86_64)
elseif(_arch MATCHES "^(arm64|aarch64)$")
	set(_arch aarch64)
else()
	message(FATAL_ERROR "Unsupported video SDK architecture: ${_arch}")
endif()

string(TOLOWER "${CMAKE_HOST_SYSTEM_PROCESSOR}" _host_arch)
if(_host_arch MATCHES "^(amd64|x64|x86_64)$")
	set(_host_arch x86_64)
elseif(_host_arch MATCHES "^(arm64|aarch64)$")
	set(_host_arch aarch64)
endif()
if(CMAKE_CROSSCOMPILING OR NOT _arch STREQUAL _host_arch)
	message(FATAL_ERROR "Build the video SDK using a native toolchain for the target architecture.")
endif()
if(WIN32 AND (NOT MSVC OR NOT _arch STREQUAL "x86_64"))
	message(FATAL_ERROR "The static Windows video SDK requires MSVC x64.")
endif()
set(_vaapi OFF)
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
	find_package(PkgConfig QUIET)
	if(PkgConfig_FOUND)
		pkg_check_modules(BAEL_VIDEO_VAAPI QUIET IMPORTED_TARGET libva libva-drm)
		if(BAEL_VIDEO_VAAPI_FOUND)
			set(_vaapi ON)
		endif()
	endif()
endif()
string(SHA256 _key "${_profile}|${_codec_selection}|${CMAKE_SYSTEM_NAME}|${_arch}|${CMAKE_C_COMPILER_ID}|${CMAKE_C_COMPILER_VERSION}|${CMAKE_C_COMPILER}|${CMAKE_C_COMPILER_TARGET}|${CMAKE_VS_WINDOWS_TARGET_PLATFORM_VERSION}|${CMAKE_OSX_SYSROOT}|${CMAKE_OSX_DEPLOYMENT_TARGET}|${_vaapi}|${BAEL_VIDEO_VAAPI_libva_VERSION}|${BAEL_VIDEO_VAAPI_libva-drm_VERSION}")
set(_cache "${BAEL_FFMPEG_CACHE_DIR}/${_key}")
# only build-local copies are generator outputs; cleaning Bael cannot erase the shared SDK
set(_sdk "${CMAKE_CURRENT_BINARY_DIR}/sdk/${_key}")
set(_stamp "${_sdk}/build-info/complete.json")
set(_components avformat avcodec swresample swscale avutil)
if("av1" IN_LIST _codecs)
	list(APPEND _components dav1d)
endif()
set(_archives)
foreach(_component IN LISTS _components)
	if(MSVC)
		list(APPEND _archives "${_sdk}/lib/${_component}.lib")
	else()
		list(APPEND _archives "${_sdk}/lib/lib${_component}.a")
	endif()
endforeach()

# independent build profiles share the installed SDK, not a generator-specific build tree
add_custom_command(
	OUTPUT "${_stamp}" ${_archives} "${_sdk}/include/libavcodec/avcodec.h"
	COMMAND "${CMAKE_COMMAND}"
		"-DCACHE_DIR=${_cache}" "-DPYTHON=${Python3_EXECUTABLE}"
		"-DBUILDER=${_builder}" "-DCC=${CMAKE_C_COMPILER}"
		"-DCOMPILER_ID=${CMAKE_C_COMPILER_ID}" "-DSYSTEM=${CMAKE_SYSTEM_NAME}"
		"-DARCH=${_arch}" "-DVAAPI=${_vaapi}" "-DCODECS=${_codec_selection}"
		"-DDEPLOYMENT_TARGET=${CMAKE_OSX_DEPLOYMENT_TARGET}" "-DSYSROOT=${CMAKE_OSX_SYSROOT}" -P "${_driver}"
	COMMAND "${CMAKE_COMMAND}" -E copy_directory "${_cache}/sdk" "${_sdk}"
	# update the stamp after copying, even when the shared SDK was restored with old timestamps
	COMMAND "${CMAKE_COMMAND}" -E touch "${_stamp}" ${_archives} "${_sdk}/include/libavcodec/avcodec.h"
	DEPENDS "${_builder}" "${_driver}"
	COMMENT "Preparing cached video SDK (${_arch})"
	VERBATIM
)
add_custom_target(bael_ffmpeg DEPENDS "${_stamp}" ${_archives})
message(STATUS "Video codecs: ${_codec_selection}")
message(STATUS "Video SDK cache: ${_cache}")

bael_add_module(video ${_sources})
add_dependencies(bael_video bael_ffmpeg)
target_include_directories(bael_video PRIVATE native "${_sdk}/include")
target_link_libraries(bael_video PRIVATE libminta ${_archives} Threads::Threads)
target_compile_definitions(bael_video PRIVATE BAEL_VIDEO_DISTRIBUTION="STATIC" BAEL_VIDEO_FFMPEG_STATIC=1)
set_target_properties(bael_video PROPERTIES C_STANDARD 99 C_STANDARD_REQUIRED ON)
if(MSVC)
	# share the release CRT with the static SDK in debug builds as well
	set_property(TARGET bael_video PROPERTY MSVC_RUNTIME_LIBRARY MultiThreadedDLL)
	target_compile_options(bael_video PRIVATE /wd4244 /wd4267 /wd4996)
	target_link_libraries(bael_video PRIVATE bcrypt ole32 oleaut32 uuid user32
		dxgi dxguid d3d11 d3d12 dxva2 strmiids mfplat mfuuid shlwapi psapi advapi32 ws2_32)
elseif(APPLE)
	target_link_libraries(bael_video PRIVATE
		"-framework VideoToolbox" "-framework CoreMedia" "-framework CoreVideo"
		"-framework CoreFoundation" "-framework CoreServices" "-framework Foundation")
	target_link_options(bael_video PRIVATE $<$<CONFIG:Release>:-Wl,-x>)
else()
	target_link_libraries(bael_video PRIVATE m atomic ${CMAKE_DL_LIBS})
	if(_vaapi)
		target_link_libraries(bael_video PRIVATE PkgConfig::BAEL_VIDEO_VAAPI)
	endif()
	target_link_options(bael_video PRIVATE -Wl,--exclude-libs,ALL -Wl,--gc-sections
		$<$<CONFIG:Release>:-Wl,--strip-all>)
endif()

set(_license_dir "${BAEL_HDLL_DESTINATION}/licenses/video")
install(FILES LICENSE_HLMEDIA LICENSE_FFMPEG FFMPEG.md DESTINATION "${_license_dir}")
install(FILES "${_stamp}" "${_sdk}/build-info/LICENSE_FFMPEG_COMPONENTS.md" DESTINATION "${_license_dir}")
if("av1" IN_LIST _codecs)
	install(FILES "${_sdk}/build-info/LICENSE_DAV1D" DESTINATION "${_license_dir}")
endif()
# keep corresponding sources available separately from the deployed game
install(DIRECTORY "${_cache}/sources/" DESTINATION video-sources
	COMPONENT video_sources EXCLUDE_FROM_ALL FILES_MATCHING PATTERN "*.tar.gz")
install(DIRECTORY "${_sdk}/build-info/" DESTINATION video-sources/build-info
	COMPONENT video_sources EXCLUDE_FROM_ALL)
install(FILES build_ffmpeg.py BuildFFmpeg.cmake CMakeLists.txt FFMPEG.md LICENSE_HLMEDIA LICENSE_FFMPEG
	DESTINATION video-sources/bael-video COMPONENT video_sources EXCLUDE_FROM_ALL)
install(DIRECTORY native/ DESTINATION video-sources/bael-video/native COMPONENT video_sources EXCLUDE_FROM_ALL)
