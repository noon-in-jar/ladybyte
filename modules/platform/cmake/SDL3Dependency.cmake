if(NOT TARGET SDL3::SDL3)
    find_package(SDL3 3.2 CONFIG QUIET)
endif()

if(NOT TARGET SDL3::SDL3)
    if(NOT LADYBYTE_PLATFORM_FETCH_DEPENDENCIES)
        message(FATAL_ERROR "SDL3 was not found.")
    endif()

    include(FetchContent)

    set(SDL_SHARED OFF CACHE BOOL "" FORCE)
    set(SDL_STATIC ON CACHE BOOL "" FORCE)
    set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
    set(SDL_TESTS OFF CACHE BOOL "" FORCE)
    set(SDL_EXAMPLES OFF CACHE BOOL "" FORCE)

    FetchContent_Declare(
        SDL3
        GIT_REPOSITORY https://github.com/libsdl-org/SDL.git
        GIT_TAG release-3.2.0
        GIT_SHALLOW TRUE
    )

    FetchContent_MakeAvailable(SDL3)
endif()

if(NOT TARGET SDL3::SDL3)
    message(FATAL_ERROR "Failed to configure SDL3.")
endif()
