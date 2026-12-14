ladybyte_module(image
    src/image.cpp
    src/image_view.cpp
    src/image_error.cpp
    src/image_format.cpp
    src/pixel_format.cpp
    src/formats.cpp
    src/image_decoder.cpp
    src/image_encoder.cpp
    src/codecs/codec_registry.cpp
    src/codecs/format_detection.cpp
    src/operations/alpha.cpp
    src/operations/convert.cpp
    src/operations/copy.cpp
    src/operations/crop.cpp
    src/operations/fill.cpp
    src/operations/flip.cpp
    stb/stb_codec.cpp)
target_link_libraries(ladybyte-image PUBLIC ladybyte::core ladybyte::graphics)
target_compile_definitions(ladybyte-image PUBLIC LADYBYTE_IMAGE_STATIC LADYBYTE_HAS_IMAGE PRIVATE LADYBYTE_IMAGE_BUILDING)

option(LADYBYTE_IMAGE_FUZZ "Build the image decoder libFuzzer harness" OFF)
if(LADYBYTE_IMAGE_FUZZ)
    include(CheckCXXSourceCompiles)
    set(CMAKE_REQUIRED_FLAGS "-fsanitize=fuzzer")
    check_cxx_source_compiles(
        "extern \"C\" int LLVMFuzzerTestOneInput(const unsigned char*, __SIZE_TYPE__){return 0;}"
        LADYBYTE_IMAGE_HAS_FUZZER)
    unset(CMAKE_REQUIRED_FLAGS)
    if(NOT LADYBYTE_IMAGE_HAS_FUZZER)
        message(FATAL_ERROR "LADYBYTE_IMAGE_FUZZ requires a compiler with libFuzzer")
    endif()
    target_compile_options(ladybyte-image PRIVATE -fsanitize=fuzzer-no-link)
    target_link_options(ladybyte-image INTERFACE -fsanitize=fuzzer-no-link)
    add_executable(ladybyte-image-fuzz tests/fuzz_decoder.cpp)
    target_link_libraries(ladybyte-image-fuzz PRIVATE ladybyte::image)
    target_compile_options(ladybyte-image-fuzz PRIVATE -fsanitize=fuzzer-no-link)
    target_link_options(ladybyte-image-fuzz PRIVATE -fsanitize=fuzzer)
endif()
