add_executable(bael_vma_memory_test vma_memory.cpp)
get_target_property(_BAEL_VMA_INCLUDES bael_vulkan INCLUDE_DIRECTORIES)
target_include_directories(bael_vma_memory_test PRIVATE ${_BAEL_VMA_INCLUDES})
target_link_libraries(bael_vma_memory_test PRIVATE libminta Vulkan::Headers Vulkan::Vulkan)
add_test(NAME bael_vma_memory COMMAND bael_vma_memory_test)
if(WIN32)
	set_tests_properties(bael_vma_memory PROPERTIES
		SKIP_RETURN_CODE 77
		TIMEOUT 60
		ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:libminta>"
	)
endif()
set_tests_properties(bael_vma_memory PROPERTIES LABELS vulkan)
