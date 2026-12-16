#include <ladybyte/canvas.h>

#include <cstring>

#include <catch2/catch_test_macros.hpp>

using namespace ladybyte;
using namespace ladybyte::canvas;

namespace {
	std::uint32_t pixel(const Surface& surface, std::uint32_t x, std::uint32_t y) {
		const auto view = surface.imageView();
		std::uint32_t value{};
		std::memcpy(&value, view.pixel(x, y).data(), sizeof(value));
		return value;
	}
}  // namespace

TEST_CASE("Canvas rasterizes paths with transforms and clipping", "[canvas]") {
	Surface target(6, 4);
	Painter painter(target);
	REQUIRE(painter.valid());
	painter.clear({0, 0, 1});
	painter.save();
	painter.clip({0, 0, 3, 4});
	painter.translate(1, 1);
	painter.fill(Path{}.rectangle({0, 0, 4, 2}), Color{1, 0, 0, .5});
	painter.restore();

	CHECK(pixel(target, 0, 1) == 0xff0000ff);
	CHECK(pixel(target, 1, 1) == 0xff80007f);
	CHECK(pixel(target, 2, 2) == 0xff80007f);
	CHECK(pixel(target, 3, 2) == 0xff0000ff);
	CHECK(pixel(target, 2, 3) == 0xff0000ff);
	painter.fill(Path{}.rectangle({4, 0, 1, 1}), Color{0, 1, 0});
	CHECK(pixel(target, 4, 0) == 0xff00ff00);
}

TEST_CASE("Canvas imports Image views and composites a shared surface", "[canvas]") {
	const std::uint8_t rows[] = {0, 0, 255, 255, 99, 99, 99, 99, 255, 0, 0, 128};
	auto view = image::ImageView::create(std::as_bytes(std::span(rows)),
	                                     {1,
	                                      2,
	                                      graphics::PixelFormat::RGBA8,
	                                      image::ChannelModel::RGBA,
	                                      graphics::ColorSpace::SRGB,
	                                      graphics::AlphaMode::Straight,
	                                      graphics::Origin::BottomLeft},
	                                     8);
	REQUIRE(view);
	auto source = Surface::fromImage(*view);
	REQUIRE(source);
	CHECK(pixel(*source, 0, 0) == 0x80800000);
	CHECK(pixel(*source, 0, 1) == 0xff0000ff);
	CHECK(source->pixels().layout.alpha_mode == graphics::AlphaMode::Premultiplied);
	CHECK(source->pixels().layout.origin == graphics::Origin::TopLeft);

	Surface target(2, 2);
	auto alias = target;
	Painter painter(target);
	painter.clear({0, 1, 0});
	painter.image(*source, {0, 0, 2, 2}, 1, Filter::nearest);
	CHECK(pixel(alias, 1, 0) == 0xff807f00);
	CHECK(pixel(alias, 1, 1) == 0xff0000ff);
	CHECK_FALSE(Surface::fromImage({}));
}
