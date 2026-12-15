add_executable(hello-ui main.cpp)
target_link_libraries(hello-ui PRIVATE ladybyte::ui)
target_compile_definitions(hello-ui PRIVATE
    LB_FONT="${PROJECT_SOURCE_DIR}/tests/fonts/Lato-Regular.ttf"
    LB_ARABIC_FONT="${PROJECT_SOURCE_DIR}/tests/fonts/arabic/NotoNaskhArabic.ttf")
target_compile_options(hello-ui PRIVATE "$<$<CXX_COMPILER_ID:MSVC>:/utf-8>")
