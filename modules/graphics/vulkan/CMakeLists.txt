set(_sources native/surface.c)
if(BAEL_BUILD_VMA)
	list(APPEND _sources native/memory_allocator.cpp)
endif()
list(APPEND _sources
	native/vulkan.c
	native/shaderc.c
	native/spirv.c
)
bael_register_module(vulkan ${_sources})
if(NOT BAEL_BUILD_VULKAN)
	return()
endif()

bael_add_module(vulkan ${_sources})
bael_use_allocator(bael_vulkan)
if(BAEL_BUILD_VMA)
	bael_resolve_vma()
	target_compile_definitions(bael_vulkan PRIVATE BAEL_VMA)
endif()
bael_enable_c23_nullptr(bael_vulkan)
target_include_directories(bael_vulkan PRIVATE "${BAEL_SOURCE_DIR}/modules/platform/native")
target_link_libraries(bael_vulkan PRIVATE
	libminta
	bael
	Vulkan::Headers
	Vulkan::Vulkan
	shaderc
	SPIRV-Tools-static
	bael_spirv_reflect
	bael_postprocess_common
)
if(MINGW)
	target_link_options(bael_vulkan PRIVATE -static-libgcc -static-libstdc++)
endif()
target_compile_definitions(bael_vulkan PRIVATE HL_VULKAN_HAS_SHADERC HL_VULKAN_HAS_SPIRV_REFLECT HL_VULKAN_HAS_SPIRV_TOOLS)
