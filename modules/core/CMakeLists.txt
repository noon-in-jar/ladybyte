ladybyte_module(core src/core.cpp src/system.cpp)
target_include_directories(ladybyte-core PRIVATE "${PROJECT_BINARY_DIR}/generated")
target_compile_definitions(ladybyte-core PRIVATE
    LADYBYTE_COMPILER="${CMAKE_CXX_COMPILER_ID}"
    LADYBYTE_COMPILER_VERSION="${CMAKE_CXX_COMPILER_VERSION}")
if(WIN32)
    target_link_libraries(ladybyte-core PRIVATE advapi32)
endif()
