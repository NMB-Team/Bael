target_sources(bael PRIVATE native/graphics_driver.c)

add_library(bael_graphics_common INTERFACE)
target_include_directories(bael_graphics_common INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/native")
