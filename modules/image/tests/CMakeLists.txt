add_executable(ladybyte-image-tests test_image.cpp)
target_link_libraries(ladybyte-image-tests PRIVATE ladybyte::image Catch2::Catch2WithMain)
catch_discover_tests(ladybyte-image-tests)
