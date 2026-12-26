file(MAKE_DIRECTORY "${CACHE_DIR}")
file(LOCK "${CACHE_DIR}/build.lock" GUARD PROCESS TIMEOUT 3600)
set(_options)
if(VAAPI)
	list(APPEND _options --vaapi)
endif()
execute_process(
	COMMAND "${PYTHON}" "${BUILDER}" --cache "${CACHE_DIR}" --cc "${CC}"
		--compiler-id "${COMPILER_ID}" --system "${SYSTEM}" --arch "${ARCH}" --cmake "${CMAKE_COMMAND}"
		--codecs "${CODECS}"
		"--deployment-target=${DEPLOYMENT_TARGET}" "--sysroot=${SYSROOT}" ${_options}
	COMMAND_ERROR_IS_FATAL ANY
)
