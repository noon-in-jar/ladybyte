add_executable(ladybyte-core-tests events.cc geometry.cc)
target_link_libraries(ladybyte-core-tests PRIVATE ladybyte::core Catch2::Catch2WithMain)

catch_discover_tests(ladybyte-core-tests TEST_PREFIX "core.")
