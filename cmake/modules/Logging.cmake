if(NOT TARGET spdlog::spdlog)
    find_package(spdlog 1.12 CONFIG QUIET)
endif()
if(NOT TARGET spdlog::spdlog)
    include(FetchContent)
    FetchContent_Declare(spdlog
        GIT_REPOSITORY https://github.com/gabime/spdlog.git
        GIT_TAG v1.17.0
        GIT_SHALLOW TRUE
        UPDATE_DISCONNECTED TRUE)
    set(SPDLOG_BUILD_TESTS OFF)
    set(SPDLOG_BUILD_EXAMPLE OFF)
    set(SPDLOG_BUILD_BENCH OFF)
    # The installed static Core archive needs the compiled dependency.
    set(SPDLOG_INSTALL ${PROJECT_IS_TOP_LEVEL})
    FetchContent_MakeAvailable(spdlog)
    if(PROJECT_IS_TOP_LEVEL)
        install(FILES "${spdlog_SOURCE_DIR}/LICENSE"
            DESTINATION share/licenses/ladybyte RENAME spdlog.txt)
        install(FILES "${spdlog_SOURCE_DIR}/include/spdlog/fmt/bundled/fmt.license.rst"
            DESTINATION share/licenses/ladybyte)
    endif()
endif()
