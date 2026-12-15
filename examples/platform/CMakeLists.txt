set(platform_examples event-monitor)
if(TARGET ladybyte-app)
    list(APPEND platform_examples
        hello-application
        multiple-windows
        input-visualizer
        software-rendering
        headless-testing)
endif()
if(LADYBYTE_WINDOWING AND NOT (ANDROID OR EMSCRIPTEN OR CMAKE_SYSTEM_NAME STREQUAL "iOS"))
    list(APPEND platform_examples hello-window)
endif()

foreach(example IN LISTS platform_examples)
    add_executable(ladybyte-platform-${example} "${example}.cpp")
    if(example MATCHES "^(hello-window|event-monitor)$")
        target_link_libraries(ladybyte-platform-${example} PRIVATE ladybyte::platform)
    else()
        target_link_libraries(ladybyte-platform-${example} PRIVATE ladybyte::app)
    endif()
    target_compile_features(ladybyte-platform-${example} PRIVATE cxx_std_23)
endforeach()
