include(FetchContent)

function(bael_resolve_fidelityfx_vulkan sdk)
	if(BAEL_FIDELITYFX_VULKAN_SOURCE_DIR)
		set(_sdk "${BAEL_FIDELITYFX_VULKAN_SOURCE_DIR}")
	else()
		FetchContent_Declare(bael_fidelityfx_vulkan
			URL https://github.com/GPUOpen-LibrariesAndSDKs/FidelityFX-SDK/archive/c6efa6bf7f2027b3ec94f28578bb5965eabb9e55.tar.gz
			URL_HASH SHA256=eff7e8e371b2d461b980f8c75583133f771e940ed7aa00779dbbaf6dd2f88746
			SOURCE_SUBDIR _bael_populate_only
		)
		FetchContent_MakeAvailable(bael_fidelityfx_vulkan)
		set(_sdk "${bael_fidelityfx_vulkan_SOURCE_DIR}")
	endif()
	set(_runtime "${_sdk}/PrebuiltSignedDLL/amd_fidelityfx_vk.dll")
	if(NOT EXISTS "${_sdk}/ffx-api/include/ffx_api/vk/ffx_api_vk.h" OR NOT EXISTS "${_runtime}")
		message(FATAL_ERROR "BAEL_FIDELITYFX_VULKAN_SOURCE_DIR must contain FidelityFX SDK 1.1.4 with its Vulkan runtime.")
	endif()
	set(${sdk} "${_sdk}" PARENT_SCOPE)
endfunction()
