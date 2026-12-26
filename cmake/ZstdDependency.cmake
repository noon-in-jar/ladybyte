find_package(zstd CONFIG QUIET)
if(TARGET zstd::libzstd_static)
    set(ladybyte_zstd zstd::libzstd_static)
elseif(TARGET zstd::libzstd_shared)
    set(ladybyte_zstd zstd::libzstd_shared)
elseif(TARGET zstd::libzstd)
    set(ladybyte_zstd zstd::libzstd)
else()
    set(ZSTD_BUILD_PROGRAMS OFF)
    set(ZSTD_BUILD_TESTS OFF)
    set(ZSTD_BUILD_SHARED OFF)
    set(ZSTD_BUILD_STATIC ON)
    FetchContent_Declare(zstd
        GIT_REPOSITORY https://github.com/facebook/zstd.git
        GIT_TAG v1.5.7
        GIT_SHALLOW TRUE
        SOURCE_SUBDIR build/cmake
        EXCLUDE_FROM_ALL)
    FetchContent_MakeAvailable(zstd)
    set(ladybyte_zstd libzstd_static)
endif()
