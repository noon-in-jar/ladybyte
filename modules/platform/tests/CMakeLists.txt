add_executable(ladybyte-platform-tests clipboard.cc context_manager.cc file_locations.cc window.cc)
target_link_libraries(ladybyte-platform-tests
    PRIVATE
    ladybyte::platform
    Catch2::Catch2WithMain
    SDL3::SDL3
)

catch_discover_tests(ladybyte-platform-tests TEST_PREFIX "platform.")

# Keep desktop checks out of unattended CTest runs.
add_executable(ladybyte-window-visual EXCLUDE_FROM_ALL window_visual.cc)
target_link_libraries(ladybyte-window-visual PRIVATE
    ladybyte::platform Catch2::Catch2WithMain SDL3::SDL3
)
add_custom_target(check-window-visual
    COMMAND ladybyte-window-visual
    USES_TERMINAL
)
