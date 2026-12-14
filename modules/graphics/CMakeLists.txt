ladybyte_module(graphics src/pixel_format.cpp)
target_compile_definitions(ladybyte-graphics PUBLIC LADYBYTE_HAS_GRAPHICS=1)
set_target_properties(ladybyte-graphics PROPERTIES EXPORT_NAME graphics)

if(PROJECT_IS_TOP_LEVEL)
    include(GNUInstallDirs)
    set(package_dir "${CMAKE_INSTALL_LIBDIR}/cmake/ladybyte")
    install(TARGETS ladybyte-graphics EXPORT LadybyteGraphics
        INCLUDES DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}")
    install(EXPORT LadybyteGraphics NAMESPACE ladybyte:: DESTINATION "${package_dir}")
    install(DIRECTORY include/ DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}")
endif()
