include(FetchContent)

function(bael_resolve_d3d12ma)
	FetchContent_Declare(d3d12ma
		URL https://github.com/GPUOpen-LibrariesAndSDKs/D3D12MemoryAllocator/archive/refs/tags/v3.2.1.tar.gz
		URL_HASH SHA256=2f259ebef317ca3c9ec9cce4c0c9e138dd2ca287087332259c79ddec0fdd1483
		SOURCE_SUBDIR bael-unused
	)
	FetchContent_MakeAvailable(d3d12ma)
	add_library(bael_d3d12ma STATIC "${d3d12ma_SOURCE_DIR}/src/D3D12MemAlloc.cpp")
	target_include_directories(bael_d3d12ma PUBLIC "${d3d12ma_SOURCE_DIR}/include")
	target_link_libraries(bael_d3d12ma PUBLIC d3d12 dxgi)
	install(FILES "${d3d12ma_SOURCE_DIR}/LICENSE.txt"
		DESTINATION "${BAEL_HDLL_DESTINATION}" RENAME LICENSE_D3D12MA.txt)
endfunction()
