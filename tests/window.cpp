#include <ladybyte/platform/window.h>

#include <array>
#include <bit>
#include <thread>
#include <type_traits>

#include <catch2/catch_test_macros.hpp>

using namespace ladybyte::platform;

TEST_CASE("A closed window owns no backend") {
	STATIC_REQUIRE_FALSE(std::is_copy_constructible_v<Window>);
	Context platform;
	Window window{platform};
	window.close();
	window.close();
	REQUIRE_FALSE(window.poll());
	REQUIRE(window.backend() == WindowBackend::Automatic);
}

TEST_CASE("Invalid window settings fail before accessing a display") {
	Context platform;
	Window window{platform};
	REQUIRE_FALSE(window.open({.width = 0}));
	REQUIRE_FALSE(window.open({.height = -1}));
	REQUIRE_FALSE(window.open({.width = 32768}));
	REQUIRE_FALSE(window.open({.width = 30000, .height = 30000}));
	REQUIRE_FALSE(window.open({.title = std::string("a\0b", 3)}));
	REQUIRE_FALSE(window.open({.backend = WindowBackend::Android}));
	REQUIRE_FALSE(window.open({.backend = WindowBackend::UIKit}));
	REQUIRE_FALSE(window.poll());
}

TEST_CASE("Window frame adapters borrow padded straight RGBA rows", "[window]") {
	using namespace ladybyte::graphics;
	std::array<std::byte, 16> storage{};
	ladybyte::platform::PixelBuffer frame{1, 2, 8, storage, ladybyte::platform::PixelFormat::rgba8};
	REQUIRE(frame.valid());

	const auto pixels = frame.pixel_buffer();
	REQUIRE(pixels.validate() == PixelBufferError::Valid);
	CHECK(pixels.layout.width == 1);
	CHECK(pixels.layout.height == 2);
	CHECK(pixels.layout.stride == 8);
	CHECK(pixels.layout.format == ladybyte::graphics::PixelFormat::RGBA8);
	CHECK(pixels.layout.color_space == ColorSpace::Unknown);
	CHECK(pixels.layout.alpha_mode == AlphaMode::Straight);
	CHECK(pixels.layout.origin == Origin::TopLeft);
	CHECK(pixels.bytes.data() == storage.data());
	CHECK(pixels.bytes.size() == storage.size());
	CHECK(pixels.row(1).size() == 4);
	storage[8] = std::byte{0x80};
	CHECK(pixels.row(1).front() == std::byte{0x80});

	// Graphics accepts a final active row without trailing padding.
	auto trimmed = pixels;
	trimmed.bytes = trimmed.bytes.first(12);
	CHECK(trimmed.validate() == PixelBufferError::Valid);
	frame.bytes = trimmed.bytes;
	CHECK_FALSE(frame.valid());
	frame.bytes = storage;
	frame.stride = 3;
	CHECK_FALSE(frame.valid());
}

TEST_CASE("Window frame adapters describe native premultiplied ARGB bytes", "[window]") {
	using namespace ladybyte::graphics;
	constexpr std::uint32_t argb = 0x80402010;
	const std::array words{argb};
	const auto bytes = std::as_bytes(std::span(words));
	const ladybyte::platform::PixelBuffer frame{
	    1, 1, 4, bytes, ladybyte::platform::PixelFormat::argb32Premultiplied};
	REQUIRE(frame.valid());
	const auto pixels = frame.pixel_buffer();
	REQUIRE(pixels.validate() == PixelBufferError::Valid);
	CHECK(pixels.layout.alpha_mode == AlphaMode::Premultiplied);
	CHECK(pixels.layout.origin == Origin::TopLeft);
	REQUIRE(pixels.row(0).size() == 4);

	if constexpr (std::endian::native == std::endian::little) {
		CHECK(pixels.layout.format == ladybyte::graphics::PixelFormat::BGRA8);
		CHECK(pixels.row(0)[0] == std::byte{0x10});
		CHECK(pixels.row(0)[3] == std::byte{0x80});
	} else if constexpr (std::endian::native == std::endian::big) {
		CHECK(pixels.layout.format == ladybyte::graphics::PixelFormat::ARGB8);
		CHECK(pixels.row(0)[0] == std::byte{0x80});
		CHECK(pixels.row(0)[3] == std::byte{0x10});
	}
}

TEST_CASE("Platform context reserves the process until destruction", "[platform]") {
	STATIC_REQUIRE_FALSE(std::is_copy_constructible_v<Context>);
	STATIC_REQUIRE_FALSE(std::is_copy_assignable_v<Context>);
	STATIC_REQUIRE_FALSE(std::is_move_constructible_v<Context>);
	STATIC_REQUIRE_FALSE(std::is_move_assignable_v<Context>);

	{
		Context platform;
		REQUIRE(platform.is_initialized());
		CHECK(platform.is_main_thread());
		{
			Context duplicate;
			CHECK_FALSE(duplicate.is_initialized());
			Window window{duplicate};
			CHECK_FALSE(window.open({.backend = WindowBackend::Headless}));
		}

		bool workerIsMain = true;
		bool workerInitialized = true;
		bool workerOpened = true;
		Window window{platform};
		std::thread worker([&] {
			workerIsMain = platform.is_main_thread();
			Context duplicate;
			workerInitialized = duplicate.is_initialized();
			workerOpened = window.open({.backend = WindowBackend::Headless});
		});
		worker.join();
		CHECK_FALSE(workerIsMain);
		CHECK_FALSE(workerInitialized);
		CHECK_FALSE(workerOpened);
		CHECK(window.open({.backend = WindowBackend::Headless}));
	}

	Context next;
	CHECK(next.is_initialized());
}

#if defined(__APPLE__)
TEST_CASE("Apple platform startup requires the process main thread", "[platform]") {
	bool initialized = true;
	std::thread worker([&] {
		Context platform;
		initialized = platform.is_initialized();
	});
	worker.join();
	CHECK_FALSE(initialized);
	Context platform;
	CHECK(platform.is_initialized());
}
#endif
