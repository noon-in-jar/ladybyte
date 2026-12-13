ladybyte_module(core src/core.cpp src/system.cpp)
target_include_directories(ladybyte-core PRIVATE "${PROJECT_BINARY_DIR}/generated")
target_compile_definitions(ladybyte-core PRIVATE
    LADYBYTE_COMPILER="${CMAKE_CXX_COMPILER_ID}"
    LADYBYTE_COMPILER_VERSION="${CMAKE_CXX_COMPILER_VERSION}")
if(WIN32)
    target_link_libraries(ladybyte-core PRIVATE advapi32)
endif()
target_sources(ladybyte-core PRIVATE src/memory.cpp src/pages.cpp src/storage.cpp src/context.cpp)
include("${PROJECT_SOURCE_DIR}/cmake/modules/Memory.cmake")

include("${PROJECT_SOURCE_DIR}/cmake/modules/Logging.cmake")
target_sources(ladybyte-core PRIVATE src/logging.cpp)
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
    install(DIRECTORY include/ DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}"
        PATTERN "detail" EXCLUDE)
    install(EXPORT LadybyteCore NAMESPACE ladybyte:: DESTINATION "${package_dir}")
    install(FILES "${PROJECT_SOURCE_DIR}/cmake/packaging/ladybyteConfig.cmake"
        DESTINATION "${package_dir}")
endif()
target_sources(ladybyte-core PRIVATE src/events.cpp)
