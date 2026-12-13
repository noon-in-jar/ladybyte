ladybyte_module(core
    src/version.cpp
    src/concurrency/thread_pool.cpp
    src/diagnostics/assert.cpp
    src/diagnostics/emergency.cpp
    src/diagnostics/profiler.cpp
    src/diagnostics/sanitizer.cpp
    src/io/filesystem/storage.cpp
    src/io/logging/logger.cpp
    src/memory/allocator.cpp
    src/memory/context.cpp
    src/memory/pages.cpp
    src/memory/storage.cpp
    src/system/info.cpp
    src/utility/uuid.cpp)
option(LADYBYTE_ENABLE_PROFILING "Enable diagnostic scope profiling" ON)
target_compile_definitions(ladybyte-core PUBLIC
    LADYBYTE_ENABLE_PROFILING=$<BOOL:${LADYBYTE_ENABLE_PROFILING}>)
target_compile_definitions(ladybyte-core PUBLIC LADYBYTE_CORE_STATIC
    PRIVATE LADYBYTE_CORE_BUILDING)
target_include_directories(ladybyte-core PRIVATE "${PROJECT_BINARY_DIR}/generated")
target_compile_definitions(ladybyte-core PRIVATE
    LADYBYTE_COMPILER="${CMAKE_CXX_COMPILER_ID}"
    LADYBYTE_COMPILER_VERSION="${CMAKE_CXX_COMPILER_VERSION}")
if(NOT EMSCRIPTEN)
    find_package(Threads REQUIRED)
    target_link_libraries(ladybyte-core PUBLIC Threads::Threads)
endif()
if(WIN32)
    target_link_libraries(ladybyte-core PRIVATE advapi32)
endif()
include("${PROJECT_SOURCE_DIR}/cmake/modules/Memory.cmake")

include("${PROJECT_SOURCE_DIR}/cmake/dependencies/Spdlog.cmake")
target_link_libraries(ladybyte-core PRIVATE spdlog::spdlog)
if(ANDROID)
    target_link_libraries(ladybyte-core PRIVATE log)
endif()

if(PROJECT_IS_TOP_LEVEL)
    include(GNUInstallDirs)
    set_target_properties(ladybyte-core PROPERTIES EXPORT_NAME core)
    set(package_dir "${CMAKE_INSTALL_LIBDIR}/cmake/ladybyte")
    install(TARGETS ladybyte-core EXPORT LadybyteCore
        ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}"
        INCLUDES DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}")
    install(DIRECTORY include/ DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}")
    install(EXPORT LadybyteCore NAMESPACE ladybyte:: DESTINATION "${package_dir}")
    install(FILES "${PROJECT_SOURCE_DIR}/cmake/packaging/ladybyteConfig.cmake"
        DESTINATION "${package_dir}")
endif()
