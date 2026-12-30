include(FetchContent)

function(bael_resolve_d3d12ma)
	FetchContent_Declare(d3d12ma
		URL https://github.com/GPUOpen-LibrariesAndSDKs/D3D12MemoryAllocator/archive/refs/tags/v3.3.1.tar.gz
		URL_HASH SHA256=64cdadb72f45b2ab61423d86d1617beb9285f9225e907bed8e4dca460d751a6c
		SOURCE_SUBDIR bael-unused
	)
	FetchContent_MakeAvailable(d3d12ma)
	add_library(bael_d3d12ma STATIC "${d3d12ma_SOURCE_DIR}/src/D3D12MemAlloc.cpp")
	target_include_directories(bael_d3d12ma PUBLIC "${d3d12ma_SOURCE_DIR}/include")
	target_link_libraries(bael_d3d12ma PUBLIC d3d12 dxgi)
	install(FILES "${d3d12ma_SOURCE_DIR}/LICENSE.txt"
		DESTINATION "${BAEL_HDLL_DESTINATION}" RENAME LICENSE_D3D12MA.txt)
endfunction()
