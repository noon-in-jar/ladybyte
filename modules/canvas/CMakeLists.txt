ladybyte_module(canvas src/canvas.cpp)
target_compile_definitions(ladybyte-canvas PUBLIC LADYBYTE_HAS_CANVAS=1)
target_link_libraries(ladybyte-canvas
    PUBLIC ladybyte::graphics ladybyte::image ladybyte::text
    PRIVATE ladybyte-text-cairo)

option(LADYBYTE_CANVAS_EXAMPLE "Build the offscreen Canvas example" OFF)
if(LADYBYTE_CANVAS_EXAMPLE)
    add_subdirectory("${PROJECT_SOURCE_DIR}/examples/canvas/offscreen" offscreen)
endif()
