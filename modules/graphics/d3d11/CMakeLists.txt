set(_sources native/driver.cpp)
bael_register_module(d3d11 ${_sources})
if(NOT (WIN32 AND BAEL_BUILD_D3D11))
	return()
endif()

bael_add_module(d3d11 ${_sources})
target_include_directories(bael_d3d11 PRIVATE "${BAEL_SOURCE_DIR}/modules/platform/native")
target_link_libraries(bael_d3d11 PRIVATE libminta bael d3d11 dxgi d3dcompiler bael_postprocess_common)
