add_executable(hello-ui main.cpp)
target_link_libraries(hello-ui PRIVATE ladybyte::ui)
target_compile_definitions(hello-ui PRIVATE LB_FONT="${PROJECT_SOURCE_DIR}/tests/fonts/Lato-Regular.ttf")
