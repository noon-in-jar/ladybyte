#include <ladybyte/image.h>

extern "C" int LLVMFuzzerTestOneInput(const unsigned char *data,
									  std::size_t		   size) {
	ladybyte::image::DecodeOptions options;
	options.limits	 = {256, 256, 1024 * 1024, 1024 * 1024};
	const auto bytes = std::as_bytes(std::span{data, size});
	(void) ladybyte::image::ImageDecoder::probe(bytes, options.limits);
	(void) ladybyte::image::ImageDecoder::decode(bytes, options);
	return 0;
}
