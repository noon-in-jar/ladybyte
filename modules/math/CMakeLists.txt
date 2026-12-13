include("${PROJECT_SOURCE_DIR}/cmake/dependencies/Glm.cmake")

# The other modules use the helper's static default. Math honors BUILD_SHARED_LIBS.
set(math_library_type STATIC)
if(BUILD_SHARED_LIBS)
    set(math_library_type SHARED)
endif()
ladybyte_module(math TYPE "${math_library_type}"
    src/vector.cpp src/matrix.cpp src/quaternion.cpp src/transform.cpp src/geometry.cpp)
target_compile_definitions(ladybyte-math INTERFACE LADYBYTE_HAS_MATH
    PRIVATE LADYBYTE_MATH_BUILDING)
if(math_library_type STREQUAL "STATIC")
    target_compile_definitions(ladybyte-math PUBLIC LADYBYTE_MATH_STATIC)
endif()
# Header-only implementation dependency. Keep it out of static link interfaces.
target_include_directories(ladybyte-math SYSTEM PRIVATE
    "$<TARGET_PROPERTY:glm::glm-header-only,INTERFACE_INCLUDE_DIRECTORIES>")
target_link_libraries(ladybyte-math PUBLIC "$<BUILD_INTERFACE:ladybyte-sanitizers>")
set_target_properties(ladybyte-math PROPERTIES EXPORT_NAME math CXX_VISIBILITY_PRESET hidden
    VISIBILITY_INLINES_HIDDEN YES)

if(PROJECT_IS_TOP_LEVEL)
    include(GNUInstallDirs)
    set(package_dir "${CMAKE_INSTALL_LIBDIR}/cmake/ladybyte")
    install(TARGETS ladybyte-math EXPORT LadybyteMath
        INCLUDES DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}")
    install(EXPORT LadybyteMath NAMESPACE ladybyte:: DESTINATION "${package_dir}")
    install(DIRECTORY include/ DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}")
    install(FILES "${PROJECT_SOURCE_DIR}/third_party/glm.txt"
        DESTINATION "${CMAKE_INSTALL_DATADIR}/licenses/ladybyte")
endif()
