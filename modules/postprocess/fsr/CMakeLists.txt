set(_sources native/fsr.cpp)
set(_d3d12_source native/d3d12.cpp)
bael_register_module(fsr ${_sources} "${_d3d12_source}")
if(NOT BAEL_BUILD_FSR)
	return()
endif()

bael_add_module(fsr ${_sources})
target_link_libraries(bael_fsr PRIVATE libminta bael bael_postprocess_common)

if(BAEL_BUILD_D3D12)
	include(FidelityFX)
	bael_resolve_fidelityfx()
	target_sources(bael_fsr PRIVATE "${_d3d12_source}")
	target_compile_definitions(bael_fsr PRIVATE BAEL_POSTPROCESS_D3D12)
	target_include_directories(bael_fsr PRIVATE "${BAEL_SOURCE_DIR}/modules/platform/native")
	target_link_libraries(bael_fsr PRIVATE bael_fidelityfx d3d12 dxgi)
endif()

if(BAEL_BUILD_VULKAN)
	include(FidelityFXVulkan)
	bael_resolve_fidelityfx_vulkan(_sdk)

	# isolate the older Vulkan API headers from the current D3D12 SDK
	add_library(bael_fsr_vulkan OBJECT native/vulkan.cpp)
	target_include_directories(bael_fsr_vulkan PRIVATE "${_sdk}/ffx-api/include")
	target_compile_definitions(bael_fsr_vulkan PRIVATE BAEL_POSTPROCESS_VULKAN)
	target_link_libraries(bael_fsr_vulkan PRIVATE libminta Vulkan::Headers bael_postprocess_common)

	target_sources(bael_fsr PRIVATE $<TARGET_OBJECTS:bael_fsr_vulkan>)
	target_compile_definitions(bael_fsr PRIVATE BAEL_POSTPROCESS_VULKAN)
	bael_stage_runtime(bael_fsr "${_sdk}/PrebuiltSignedDLL/amd_fidelityfx_vk.dll")
	install(FILES "${_sdk}/LICENSE.txt" DESTINATION "${BAEL_HDLL_DESTINATION}" RENAME LICENSE_FIDELITYFX_VULKAN)
endif()
