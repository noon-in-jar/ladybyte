find_package(libuv CONFIG QUIET)
if(TARGET uv)
    set(ladybyte_uv uv)
elseif(TARGET uv_a)
    set(ladybyte_uv uv_a)
else()
    find_package(PkgConfig QUIET)
    if(PkgConfig_FOUND AND NOT ANDROID)
        pkg_check_modules(LIBUV QUIET IMPORTED_TARGET libuv)
    endif()
    if(TARGET PkgConfig::LIBUV)
        set(ladybyte_uv PkgConfig::LIBUV)
    else()
        include(FetchContent)
        set(LIBUV_BUILD_TESTS OFF)
        set(LIBUV_BUILD_BENCH OFF)
        FetchContent_Declare(libuv
            GIT_REPOSITORY https://github.com/libuv/libuv.git
            GIT_TAG v1.51.0
            GIT_SHALLOW TRUE
            EXCLUDE_FROM_ALL)
        FetchContent_MakeAvailable(libuv)
        set(ladybyte_uv uv_a)
    endif()
endif()

