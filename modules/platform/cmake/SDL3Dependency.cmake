if(NOT TARGET SDL3::SDL3)
    find_package(SDL3 3.2 CONFIG QUIET GLOBAL)
endif()

if(NOT TARGET SDL3::SDL3)
    if(NOT LADYBYTE_PLATFORM_FETCH_DEPENDENCIES)
        message(FATAL_ERROR "SDL3 was not found.")
    endif()

    include(FetchContent)

    # Platform and graphics must share SDL's window registry across library boundaries.
    if(ANDROID OR BUILD_SHARED_LIBS OR LADYBYTE_PLATFORM_BUILD_SHARED)
        set(SDL_SHARED ON CACHE BOOL "" FORCE)
        set(SDL_STATIC OFF CACHE BOOL "" FORCE)
    else()
        set(SDL_SHARED OFF CACHE BOOL "" FORCE)
        set(SDL_STATIC ON CACHE BOOL "" FORCE)
    endif()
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
