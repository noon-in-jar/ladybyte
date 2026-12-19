add_executable(ladybyte-platform-tests context_manager.cc)
target_link_libraries(ladybyte-platform-tests
    PRIVATE
    ladybyte::platform
    Catch2::Catch2WithMain
    SDL3::SDL3
)

catch_discover_tests(ladybyte-platform-tests TEST_PREFIX "platform.")
