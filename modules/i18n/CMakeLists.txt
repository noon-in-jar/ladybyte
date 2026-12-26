include(GenerateExportHeader)
add_library(ladybyte-i18n src/i18n.cc)
add_library(ladybyte::i18n ALIAS ladybyte-i18n)
set_target_properties(ladybyte-i18n PROPERTIES OUTPUT_NAME lb_i18n POSITION_INDEPENDENT_CODE ON)
generate_export_header(ladybyte-i18n EXPORT_MACRO_NAME LB_I18N_API
    EXPORT_FILE_NAME "${CMAKE_CURRENT_BINARY_DIR}/include/ladybyte/i18n/export.h")
target_include_directories(ladybyte-i18n PUBLIC
    "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>"
    "$<BUILD_INTERFACE:${CMAKE_CURRENT_BINARY_DIR}/include>")
target_compile_features(ladybyte-i18n PUBLIC cxx_std_23)
if(BUILD_TESTING AND NOT CMAKE_CROSSCOMPILING)
    add_executable(ladybyte-i18n-tests tests/i18n.cc)
    target_link_libraries(ladybyte-i18n-tests PRIVATE ladybyte::i18n Catch2::Catch2WithMain)
    catch_discover_tests(ladybyte-i18n-tests)
endif()
target_link_libraries(ladybyte-i18n PRIVATE ICU::uc ICU::i18n ICU::data)
if(ladybyte_icu_SOURCE_DIR)
    set_property(TARGET ladybyte-i18n PROPERTY LADYBYTE_RUNTIME_DIR "${ladybyte_icu_SOURCE_DIR}/bin64")
endif()
