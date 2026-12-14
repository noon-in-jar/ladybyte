ladybyte_module(ui src/ui.cpp src/widgets.cpp)
target_compile_definitions(ladybyte-ui PUBLIC LADYBYTE_HAS_UI=1)
target_link_libraries(ladybyte-ui PUBLIC ladybyte::image ladybyte::graphics ladybyte::platform ladybyte::text PRIVATE ladybyte-text-cairo)

option(LADYBYTE_UI_EXAMPLE "Build hello-ui" OFF)
if(LADYBYTE_UI_EXAMPLE)
    add_subdirectory("${PROJECT_SOURCE_DIR}/examples/hello-ui" hello-ui)
endif()
