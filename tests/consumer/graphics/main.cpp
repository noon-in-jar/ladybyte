#include <ladybyte/graphics.h>

#include <array>
#include <cstddef>

static_assert(LADYBYTE_HAS_GRAPHICS == 1);

int main() {
	using namespace ladybyte::graphics;
	const std::array<std::byte, 12> storage{};
	const PixelBuffer pixels{
	    {1, 2, 8, PixelFormat::RGBA8, ColorSpace::SRGB, AlphaMode::Straight, Origin::TopLeft},
	    storage};
	constexpr Color white{1, 1, 1};
	const Rect bounds{0, 0, 1, 2};
	return pixels.validate() == PixelBufferError::Valid && pixels.row(1).size() == 4 &&
	               to_string(pixels.layout.format) == "RGBA8" && bounds.contains({0, 1}) &&
	               white.a == 1
	           ? 0
			   : 1;
}
