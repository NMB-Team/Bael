bael_register_module(metal native/metal_exports.m)
if(NOT BAEL_BUILD_METAL)
	return()
endif()

enable_language(OBJC)
bael_add_module(metal native/metal.m)
target_compile_options(bael_metal PRIVATE -fobjc-arc)
target_include_directories(bael_metal PRIVATE "${BAEL_SOURCE_DIR}/modules/platform/native")
target_link_libraries(bael_metal PRIVATE libminta bael
	"-framework Foundation" "-framework Metal" "-framework QuartzCore")
