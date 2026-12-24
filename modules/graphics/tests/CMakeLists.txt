add_executable(ladybyte-graphics-tests surface.cc)
target_link_libraries(ladybyte-graphics-tests PRIVATE
    ladybyte::ui ladybyte::graphics Catch2::Catch2WithMain SDL3::SDL3
)

catch_discover_tests(ladybyte-graphics-tests TEST_PREFIX "graphics.")
