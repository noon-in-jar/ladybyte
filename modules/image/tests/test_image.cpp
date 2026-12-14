#include <ladybyte/image.h>

#include "fixtures.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cstring>
#include <future>
#include <limits>
#include <sstream>
#include <type_traits>

using namespace ladybyte::image;
using std::byte;

namespace {
	template<class T, std::size_t N>
	auto bytes(const T (&data)[N]) {
		return std::as_bytes(std::span{data});
	}

	template<typename T>
	T component(std::span<const byte> pixel, unsigned index = 0) {
		T value;
		std::memcpy(&value, pixel.data() + index * sizeof(T), sizeof(T));
		return value;
	}

	struct DefaultResource {
		std::pmr::memory_resource *previous;
		explicit DefaultResource(std::pmr::memory_resource *resource) :
			previous(std::pmr::set_default_resource(resource)) {
		}
		~DefaultResource() {
			std::pmr::set_default_resource(previous);
		}
	};

	class LimitedResource : public std::pmr::memory_resource {
	  public:
		explicit LimitedResource(unsigned allocations) :
			remaining_(allocations) {
		}
		unsigned active{};

	  private:
		void *do_allocate(std::size_t size, std::size_t alignment) override {
			if (!remaining_)
				throw std::bad_alloc{};
			--remaining_;
			auto *pointer =
				std::pmr::new_delete_resource()->allocate(size, alignment);
			++active;
			return pointer;
		}
		void do_deallocate(void *pointer, std::size_t size,
						   std::size_t alignment) override {
			--active;
			std::pmr::new_delete_resource()->deallocate(pointer, size,
														alignment);
		}
		bool do_is_equal(
			const std::pmr::memory_resource &other) const noexcept override {
			return this == &other;
		}
		unsigned remaining_;
	};

	class BrokenOutput : public std::streambuf {
		std::streamsize xsputn(const char *, std::streamsize) override {
			return 0;
		}
	};
} // namespace

TEST_CASE("Image ownership moves and clones independently", "[image]") {
	static_assert(!std::is_copy_constructible_v<Image>);
	Image empty;
	CHECK(empty.empty());
	CHECK_FALSE(empty.view());
	CHECK(empty.row(0).empty());

	auto image = Image::create(3, 2, PixelFormat::RGBA8, {.row_alignment = 16});
	REQUIRE(image);
	CHECK(image->stride() == 16);
	CHECK(image->size_bytes() == 32);
	CHECK(image->row(0).size() == 12);
	CHECK(std::ranges::all_of(image->pixels(),
							  [](byte b) { return b == byte{}; }));
	image->pixel(2, 1)[0] = byte{42};

	auto clone = image->clone();
	REQUIRE(clone);
	CHECK(equal_pixels(image->view(), clone->view()));
	clone->pixel(2, 1)[0] = byte{0};
	CHECK(image->pixel(2, 1)[0] == byte{42});

	auto *storage = image->data();
	Image moved(std::move(*image));
	CHECK(image->empty());
	Image assigned;
	assigned = std::move(moved);
	CHECK(moved.empty());
	CHECK(assigned.data() == storage);
	assigned.reset();
	CHECK(assigned.empty());
}

TEST_CASE("Image validates dimensions, layout and arithmetic", "[image]") {
	const auto maximum = std::numeric_limits<std::uint32_t>::max();
	CHECK(Image::create(0, 1, PixelFormat::R8).error() ==
		  ImageError::InvalidDimensions);
	CHECK(Image::create(1, 1, PixelFormat::Unknown).error() ==
		  ImageError::InvalidPixelFormat);
	CHECK(Image::create(1, 1, PixelFormat::R8, {.row_alignment = 3}).error() ==
		  ImageError::InvalidStride);
	CHECK(Image::create(maximum, maximum, PixelFormat::RGBA32F).error() ==
		  ImageError::IntegerOverflow);
	const ImageInfo bad_alpha{1, 1, PixelFormat::RGBA8, ChannelModel::RGBA};
	CHECK(Image::create(bad_alpha).error() == ImageError::InvalidAlphaMode);

	auto image = Image::create(1, 1, PixelFormat::R16);
	REQUIRE(image);
	const std::array<byte, 1> short_data{};
	CHECK(ImageView::create(short_data, image->info(), 2).error() ==
		  ImageError::InvalidBufferSize);
	alignas(std::uint16_t) std::array<byte, 5> unaligned{};
	CHECK(MutableImageView::create(std::span{unaligned}.subspan(1),
								   image->info(), 2)
			  .error() == ImageError::InvalidArgument);
	auto info	= image->info();
	info.height = 3;
	CHECK(ImageView::create({}, info, SIZE_MAX - 1).error() ==
		  ImageError::IntegerOverflow);
}

TEST_CASE("Padded image views borrow pixels and bound each region", "[image]") {
	std::array<byte, 11> storage{};
	storage[3] = byte{127};
	const ImageInfo info{3, 3, PixelFormat::R8, ChannelModel::Red};
	REQUIRE_FALSE(ImageView::create(storage, info, 2));
	REQUIRE_FALSE(ImageView::create(std::span{storage}.first(10), info, 4));
	auto view = MutableImageView::create(storage, info, 4);
	REQUIRE(view);
	CHECK(view->size_bytes() == 11);
	CHECK_FALSE(view->is_contiguous());
	CHECK(view->pixel(0, 3).empty());
	CHECK(view->pixel(3, 0).empty());
	auto region = view->subview(1, 1, 2, 2);
	REQUIRE(region);
	CHECK(region->stride() == 4);
	CHECK(region->size_bytes() == 6);
	const auto shared = region->pixel_buffer();
	CHECK(shared.layout.stride == 4);
	CHECK(shared.row(1).data() == region->row(1).data());
	const std::array color{byte{22}};
	REQUIRE(fill(*region, color));
	CHECK(view->as_const().pixel(1, 2)[0] == byte{22});
	CHECK(storage[3] == byte{127});
	REQUIRE(clear(*view));
	CHECK(storage[3] == byte{127});
	CHECK(storage[9] == byte{0});
	CHECK(view->subview(0, 0, 4, 1).error() == ImageError::InvalidRegion);
	CHECK(copy_region(view->as_const(), {0, 0, 2, 2}, *view, 1, 1).error() ==
		  ImageError::InvalidRegion);

	auto output = Image::create(2, 2, PixelFormat::R8);
	REQUIRE(output);
	REQUIRE(fill_region(*view, {1, 1, 2, 2}, color));
	REQUIRE(copy_region(view->as_const(), {1, 1, 2, 2}, output->view(), 0, 0));
	CHECK(output->pixel(1, 1)[0] == byte{22});
}

TEST_CASE("Image transforms preserve the distinction between rows and origin",
		  "[image]") {
	const byte		data[]{byte{1}, byte{2}, byte{3}, byte{4}};
	const ImageInfo info{2, 2, PixelFormat::R8, ChannelModel::Red};
	const auto		source = ImageView::create(data, info, 2);
	REQUIRE(source);
	auto crop_image = crop(*source, {1, 0, 1, 2});
	REQUIRE(crop_image);
	CHECK(crop_image->pixel(0, 1)[0] == byte{4});
	auto horizontal = flipped_horizontal(*source);
	auto vertical	= flipped_vertical(*source);
	REQUIRE(horizontal);
	REQUIRE(vertical);
	CHECK(horizontal->pixel(0, 0)[0] == byte{2});
	CHECK(vertical->pixel(0, 0)[0] == byte{3});
	CHECK(vertical->origin() == ImageOrigin::TopLeft);
	REQUIRE(convert_origin(*vertical, ImageOrigin::BottomLeft));
	CHECK(vertical->pixel(0, 0)[0] == byte{1});
	CHECK(vertical->origin() == ImageOrigin::BottomLeft);
}

TEST_CASE("Image conversions handle channel ordering, alpha and color transfer",
		  "[image]") {
	const byte		data[]{byte{128}, byte{64}, byte{32}, byte{128},
						   byte{1},	  byte{2},	byte{3},  byte{0}};
	const ImageInfo info{2,
						 1,
						 PixelFormat::RGBA8,
						 ChannelModel::RGBA,
						 ColorSpace::SRGB,
						 AlphaMode::Straight};
	const auto		view = ImageView::create(data, info, 8);
	REQUIRE(view);
	auto bgra = convert(*view, PixelFormat::BGRA8);
	REQUIRE(bgra);
	CHECK(bgra->pixel(0, 0)[0] == byte{32});
	CHECK(bgra->pixel(0, 0)[2] == byte{128});
	auto linear = convert(*view, {.pixel_format = PixelFormat::RGBA32F,
								  .color_space	= ColorSpace::LinearSRGB});
	REQUIRE(linear);
	CHECK(component<float>(linear->pixel(0, 0)) ==
		  Catch::Approx(0.21586f).margin(0.0001f));
	CHECK(component<float>(linear->pixel(0, 0), 3) ==
		  Catch::Approx(128.f / 255.f));
	auto srgb =
		convert(linear->const_view(), {.pixel_format = PixelFormat::RGBA8,
									   .color_space	 = ColorSpace::SRGB});
	REQUIRE(srgb);
	CHECK(equal_pixels(*view, srgb->view()));
	REQUIRE(premultiply_alpha(*bgra));
	CHECK(bgra->alpha_mode() == AlphaMode::Premultiplied);
	CHECK(bgra->pixel(0, 0)[2] == byte{64});
	REQUIRE(unpremultiply_alpha(*bgra));
	CHECK(bgra->pixel(0, 0)[2] == byte{128});
	CHECK(bgra->pixel(1, 0)[2] == byte{0});
	CHECK(bgra->alpha_mode() == AlphaMode::Straight);
}

TEST_CASE("Image decoder reads independent PNG16, GIF, PSD and binary PNM data",
		  "[image]") {
	const auto info = ImageDecoder::probe(bytes(png16));
	REQUIRE(info);
	CHECK(info->source_bit_depth == 16);
	CHECK(info->native_pixel_format == PixelFormat::R16);
	const auto png = ImageDecoder::decode(bytes(png16));
	REQUIRE(png);
	CHECK(component<std::uint16_t>(png->pixel(0, 0)) == 0x1234);
	CHECK(component<std::uint16_t>(png->pixel(1, 0)) == 0xabcd);
	const auto gif_image = ImageDecoder::decode(bytes(gif));
	REQUIRE(gif_image);
	CHECK(gif_image->width() == 1);
	CHECK(detect_format(bytes(gif)) == ImageFormat::Gif);
	const auto psd_image = ImageDecoder::decode(bytes(psd));
	REQUIRE(psd_image);
	CHECK(psd_image->pixel(0, 0)[1] == byte{71});

	const char ppm[] = "P6\n1 1\n255\n\x20\x40\x80";
	const auto pnm_image =
		ImageDecoder::decode(bytes(ppm).first(sizeof(ppm) - 1));
	REQUIRE(pnm_image);
	CHECK(pnm_image->pixel(0, 0)[2] == byte{128});
	CHECK(format_from_extension(".PPM") == ImageFormat::Pnm);
	const unsigned char pic[]{0x53, 0x80, 0xf6, 0x34};
	CHECK(detect_format(bytes(pic)) == ImageFormat::Pic);
	CHECK_FALSE(ImageDecoder::supports(ImageFormat::Pic));
	CHECK(ImageDecoder::decode(bytes(pic)).error() ==
		  ImageError::UnsupportedFormat);
}

TEST_CASE("Image codecs round-trip every advertised encoder", "[image]") {
	for (const auto &caps: supported_formats()) {
		if (!caps.encoding.supported)
			continue;
		CAPTURE(to_string(caps.format));
		const auto format = caps.encoding.supports_hdr ? PixelFormat::RGB32F
													   : PixelFormat::RGB8;
		auto	   image  = Image::create(10, 4, format, {.row_alignment = 16});
		REQUIRE(image);
		const byte	rgb[]{byte{32}, byte{64}, byte{128}};
		const float linear[]{0.5f, 1.0f, 2.0f};
		if (caps.encoding.supports_hdr)
			REQUIRE(fill(image->view(), bytes(linear)));
		else
			REQUIRE(fill(image->view(), rgb));
		const auto encoded =
			ImageEncoder::encode(image->view(), {.format = caps.format});
		REQUIRE(encoded);
		CHECK(detect_format(*encoded) == caps.format);
		const auto decoded = ImageDecoder::decode(*encoded);
		REQUIRE(decoded);
		CHECK(decoded->width() == image->width());
		CHECK(decoded->height() == image->height());
		if (caps.encoding.supports_hdr) {
			CHECK(decoded->pixel_format() == PixelFormat::RGB32F);
			CHECK(component<float>(decoded->pixel(0, 0), 2) ==
				  Catch::Approx(2.0f).margin(0.01f));
		} else if (caps.format == ImageFormat::Jpeg) {
			CHECK(std::to_integer<int>(decoded->pixel(0, 0)[2]) ==
				  Catch::Approx(128).margin(3));
		} else {
			CHECK(equal_pixels(image->view(), decoded->view()));
		}
	}
}

TEST_CASE("Image file and stream entry points use encoded signatures",
		  "[image]") {
	auto image = Image::create(3, 2, PixelFormat::RGB8);
	REQUIRE(image);
	std::stringstream stream;
	REQUIRE(ImageEncoder::encode(stream, image->view()));
	stream.exceptions(std::ios::failbit | std::ios::badbit);
	const auto decoded = ImageDecoder::decode(stream);
	REQUIRE(decoded);
	CHECK(equal_pixels(image->view(), decoded->view()));

	const auto path =
		std::filesystem::current_path() / "ladybyte-image-test-signature.jpg";
	struct Cleanup {
		std::filesystem::path path;
		~Cleanup() {
			std::error_code error;
			std::filesystem::remove(path, error);
		}
	} cleanup{path};
	REQUIRE(
		ImageEncoder::save(path, image->view(), {.format = ImageFormat::Png}));
	const auto probe = ImageDecoder::probe(path);
	REQUIRE(probe);
	CHECK(probe->format == ImageFormat::Png);
	REQUIRE(ImageDecoder::load(path));
	REQUIRE(ImageEncoder::save(path, image->view()));
	CHECK(ImageDecoder::probe(path)->format == ImageFormat::Jpeg);

	BrokenOutput broken;
	std::ostream output(&broken);
	CHECK(ImageEncoder::encode(output, image->view()).error() ==
		  ImageError::StreamError);
	CHECK(ImageEncoder::save(path / "nonexistent.png", image->view()).error() ==
		  ImageError::FileWriteFailed);
	CHECK(ImageDecoder::load(path / "nonexistent.png").error() ==
		  ImageError::FileReadFailed);
}

TEST_CASE("Image codecs validate input, limits and output options", "[image]") {
	CHECK(ImageDecoder::decode(std::span<const byte>{}).error() ==
		  ImageError::EmptyInput);
	const byte invalid[]{byte{0}, byte{1}, byte{2}};
	CHECK(ImageDecoder::decode(invalid).error() == ImageError::UnknownFormat);
	CHECK_FALSE(ImageDecoder::decode(bytes(png16).first(30)));
	CHECK_FALSE(ImageDecoder::decode(bytes(psd).first(sizeof(psd) - 2)));
	DecodeOptions decode;
	decode.limits.max_input_bytes = 8;
	CHECK(ImageDecoder::decode(bytes(png16), decode).error() ==
		  ImageError::InputTooLarge);
	std::istringstream input(
		std::string(reinterpret_cast<const char *>(png16), sizeof(png16)));
	CHECK(ImageDecoder::decode(input, decode).error() ==
		  ImageError::InputTooLarge);
	decode					= {};
	decode.limits.max_width = 1;
	CHECK(ImageDecoder::decode(bytes(png16), decode).error() ==
		  ImageError::DimensionLimitExceeded);
	decode							= {};
	decode.limits.max_decoded_bytes = 2;
	CHECK(ImageDecoder::decode(bytes(png16), decode).error() ==
		  ImageError::MemoryLimitExceeded);
	decode.pixel_format = PixelFormat::R8;
	REQUIRE(ImageDecoder::decode(bytes(png16), decode));
	decode			   = {};
	decode.format_hint = ImageFormat::Bmp;
	CHECK(ImageDecoder::decode(bytes(png16), decode).error() ==
		  ImageError::InvalidArgument);

	auto rgba = Image::create(1, 1, PixelFormat::RGBA8);
	REQUIRE(rgba);
	CHECK(ImageEncoder::encode(rgba->view(), {.format = ImageFormat::Jpeg})
			  .error() == ImageError::InvalidAlphaMode);
	REQUIRE(ImageEncoder::encode(rgba->view(),
								 {.format		= ImageFormat::Jpeg,
								  .alpha_policy = EncodeAlphaPolicy::Discard}));
	CHECK(ImageEncoder::encode(rgba->view(), {.png = {.compression_level = 10}})
			  .error() == ImageError::UnsupportedOption);
	auto rgba16 = Image::create(1, 1, PixelFormat::RGBA16);
	REQUIRE(rgba16);
	CHECK(ImageEncoder::encode(rgba16->view()).error() ==
		  ImageError::UnsupportedPixelFormat);
}

TEST_CASE("Image allocation failures release pixels and codec scratch buffers",
		  "[image]") {
	const auto original = Image::create(2, 2, PixelFormat::RGB8);
	REQUIRE(original);
	{
		LimitedResource		  allocator(0);
		const DefaultResource resource(&allocator);
		CHECK(Image::create(1, 1, PixelFormat::R8).error() ==
			  ImageError::OutOfMemory);
		CHECK(ImageDecoder::decode(bytes(png16)).error() ==
			  ImageError::OutOfMemory);
		// TGA can borrow this RGB view and its first write needs the output
		// buffer.
		CHECK(
			ImageEncoder::encode(original->view(), {.format = ImageFormat::Tga})
				.error() == ImageError::OutOfMemory);
		CHECK(allocator.active == 0);
	}
	for (unsigned budget = 1; budget < 7; ++budget) {
		LimitedResource		  allocator(budget);
		const DefaultResource resource(&allocator);
		const auto			  encoded = ImageEncoder::encode(original->view());
		REQUIRE_FALSE(encoded);
		CHECK(encoded.error() == ImageError::OutOfMemory);
		CHECK(allocator.active == 0);
	}
}

#if !defined(__EMSCRIPTEN__) || defined(__EMSCRIPTEN_PTHREADS__)
TEST_CASE("Independent image encoders and decoders run concurrently",
		  "[image]") {
	auto roundtrip = [](std::uint8_t compression) {
		auto image = Image::create(8, 8, PixelFormat::RGB8);
		if (!image)
			return false;
		for (int repeat = 0; repeat < 8; ++repeat) {
			const auto buffer = ImageEncoder::encode(
				image->view(), {.png = {.compression_level = compression}});
			if (!buffer)
				return false;
			const auto decoded = ImageDecoder::decode(*buffer);
			if (!decoded || !equal_pixels(image->view(), decoded->view()))
				return false;
		}
		return true;
	};
	auto first	= std::async(std::launch::async, roundtrip, 0);
	auto second = std::async(std::launch::async, roundtrip, 9);
	CHECK(first.get());
	CHECK(second.get());
}
#endif
