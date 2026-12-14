#include <catch2/catch_test_macros.hpp>
#include <ladybyte/graphics/color.h>
// X11 defines both names before clients include the graphics headers.
#define None 0L
#define Success 0
#include <ladybyte/graphics/pixel_buffer.h>
static_assert(None == 0L && Success == 0);
#undef Success
#undef None

#include <array>
#include <limits>

#if defined(LADYBYTE_HAS_MATH)
#include <ladybyte/graphics/math.h>
#endif

using namespace ladybyte::graphics;

TEST_CASE("Shared graphics pixel formats describe component storage", "[graphics]") {
	CHECK(bytes_per_pixel(PixelFormat::BGRA8) == 4);
	CHECK(bytes_per_pixel(PixelFormat::ARGB8) == 4);
	CHECK(bytes_per_channel(PixelFormat::RG16) == 2);
	CHECK(bits_per_pixel(PixelFormat::RGB32F) == 96);
	CHECK(is_floating_point(PixelFormat::RGBA32F));
	CHECK_FALSE(is_valid(static_cast<PixelFormat>(255)));
	CHECK(Color{}.a == 1);
	CHECK(premultiply_argb32(255, 128, 1, 128) == 0x80804001u);
	CHECK(premultiply_argb32(255, 128, 1, 0) == 0);
}

TEST_CASE("Shared pixel buffers validate stride, capacity and alignment", "[graphics]") {
	alignas(4) std::array<std::byte, 17> storage{};
	MutablePixelBuffer pixels{{2, 2, 8, PixelFormat::RG16}, storage};
	REQUIRE(pixels.validate() == PixelBufferError::Valid);
	pixels.layout.width = 1;
	pixels.bytes = std::span(storage).first(12);
	CHECK(pixels.row(1).size() == 4);
	CHECK(pixels.row(1).data() == storage.data() + 8);
	CHECK(pixels.row(2).empty());

	pixels.layout.stride = 7;
	CHECK(pixels.validate() == PixelBufferError::InvalidStride);
	pixels.layout.stride = 8;
	pixels.bytes = std::span(storage).subspan(1, 12);
	CHECK(pixels.validate() == PixelBufferError::Misaligned);
	pixels.bytes = std::span(storage).first(11);
	CHECK(pixels.validate() == PixelBufferError::TooSmall);
	pixels.layout.stride = std::numeric_limits<std::size_t>::max() - 1;
	CHECK(pixels.validate() == PixelBufferError::Overflow);
}

TEST_CASE("Shared pixel origin and alpha describe stored rows", "[graphics]") {
	const std::array<std::byte, 8> storage{
		std::byte{10}, {}, {}, std::byte{255},
		std::byte{20}, {}, {}, std::byte{128}};
	PixelBuffer pixels{{1, 2, 4, PixelFormat::RGBA8, ColorSpace::SRGB,
						AlphaMode::Straight, Origin::BottomLeft}, storage};
	REQUIRE(pixels.validate() == PixelBufferError::Valid);
	CHECK(pixels.row(0)[0] == std::byte{10});
	CHECK(pixels.row(1)[0] == std::byte{20});
	pixels.layout.origin = Origin::TopLeft;
	CHECK(pixels.row(0)[0] == std::byte{10});
	pixels.layout.alpha_mode = static_cast<AlphaMode>(255);
	CHECK(pixels.validate() == PixelBufferError::InvalidLayout);
}

#if defined(LADYBYTE_HAS_MATH)
TEST_CASE("Graphics geometry converts to Math without changing precision or axes", "[graphics]") {
	constexpr Point point{1.25, 2.5};
	CHECK(to_point(to_vector(point)).x == point.x);
	CHECK(to_point(to_vector(point)).y == point.y);
	constexpr auto matrix = to_matrix({2, 3, 4, 5, 6, 7});
	CHECK(matrix(0, 1) == 4);
	CHECK(matrix(1, 0) == 3);
	CHECK(matrix(0, 2) == 6);
	CHECK(matrix(1, 2) == 7);
}
#endif
