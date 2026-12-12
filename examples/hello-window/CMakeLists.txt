add_executable(ladybyte-window main.cpp)
target_link_libraries(ladybyte-window PRIVATE ladybyte::platform)
set_target_properties(ladybyte-window PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}")
