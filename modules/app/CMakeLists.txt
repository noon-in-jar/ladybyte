ladybyte_module(app src/application.cpp src/input.cpp)
target_link_libraries(ladybyte-app PUBLIC ladybyte::platform)
target_compile_definitions(ladybyte-app PUBLIC LADYBYTE_HAS_APP=1)
