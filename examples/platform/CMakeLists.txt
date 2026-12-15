set(platform_examples
    hello-application
    multiple-windows
    input-visualizer
    software-rendering
    headless-testing)
if(NOT (ANDROID OR EMSCRIPTEN OR CMAKE_SYSTEM_NAME STREQUAL "iOS"))
    list(APPEND platform_examples event-monitor)
    if(LADYBYTE_WINDOWING)
        list(APPEND platform_examples hello-window)
    endif()
endif()

foreach(example IN LISTS platform_examples)
    add_executable(ladybyte-platform-${example} "${example}.cpp")
    target_link_libraries(ladybyte-platform-${example} PRIVATE ladybyte::platform)
    target_compile_features(ladybyte-platform-${example} PRIVATE cxx_std_23)
endforeach()
