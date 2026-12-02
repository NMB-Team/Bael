add_executable(bael_d3d12ma_test
	d3d12ma.cpp
)
target_link_libraries(bael_d3d12ma_test PRIVATE libminta bael_d3d12ma)
add_test(NAME bael_d3d12ma COMMAND bael_d3d12ma_test)
set_tests_properties(bael_d3d12ma PROPERTIES
	LABELS d3d12
	ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:libminta>"
)
