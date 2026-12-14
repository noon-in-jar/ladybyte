ladybyte_module(text src/text.cpp)
target_compile_definitions(ladybyte-text PUBLIC LADYBYTE_HAS_TEXT=1)
if(CMAKE_SYSTEM_NAME STREQUAL "iOS")
    target_compile_definitions(ladybyte-text PRIVATE LADYBYTE_TEXT_BUNDLED)
endif()

# Cairo is shared privately with the UI painter. Only Text needs Pango.
add_library(ladybyte-text-cairo INTERFACE)
target_include_directories(ladybyte-text-cairo INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_link_libraries(ladybyte-text PUBLIC ladybyte::core ladybyte::graphics ladybyte-sanitizers PRIVATE ladybyte-text-cairo)
include("${PROJECT_SOURCE_DIR}/cmake/modules/Typography.cmake")
