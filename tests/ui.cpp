#include <ladybyte/ui.h>

#include <cstring>
#include <fstream>

#include <catch2/catch_test_macros.hpp>
using namespace ladybyte;
using namespace ladybyte::ui;

namespace {
	uint32_t pixel(ImageData p, int x = 0, int y = 0) {
		uint32_t v;
		std::memcpy(&v, p.bytes.data() + p.stride * y + 4 * x, 4);
		return v;
	}

	struct Session {
		ladybyte::platform::Context platform;
		app::Application a{platform};
		app::WindowId id;

		Session() {
			REQUIRE(a.start());
			id = open();
		}

		app::WindowId open() {
			return a.open({.width = 120, .height = 80, .backend = app::WindowBackend::Headless});
		}

		void send(app::Payload p, bool synthetic = false) {
			REQUIRE(a.publisher()->publish(
			            {std::move(p), {id, ladybyte::platform::DeviceId{1}, synthetic}}) ==
			        core::events::Publication::Published);
		}

		void frame() {
			REQUIRE(a.frame());
		}
	};
}  // namespace

TEST_CASE("Pixel views reject impossible storage and convert padded RGBA", "[ui]") {
	unsigned char b[] = {255, 0, 0, 128, 0, 0, 0, 0, 0, 255, 0, 255, 0, 0, 0, 0};
	ImageData p{1, 2, 8, std::as_bytes(std::span(b)), ImageFormat::rgba8};
	const auto shared = p.pixel_buffer();
	CHECK(shared.layout.format == graphics::PixelFormat::RGBA8);
	CHECK(shared.layout.alpha_mode == graphics::AlphaMode::Straight);
	CHECK(shared.row(1).size() == 4);
	platform::Context platform;
	app::Window w{platform};
	REQUIRE(w.open({.backend = app::WindowBackend::Headless}));
	REQUIRE(w.present(p) == app::Presentation::presented);
	REQUIRE(pixel(w.framebuffer()) == 0x80800000);
	REQUIRE(pixel(w.framebuffer(), 0, 1) == 0xff00ff00);
	REQUIRE(pixel(ImageLoader::raw(p).pixels()) == 0x80800000);
	p.stride = 3;
	REQUIRE_FALSE(p.valid());
	p.stride = 9;
	REQUIRE_FALSE(p.valid());
	p.width = INT_MAX;
	p.stride = INT_MAX;
	REQUIRE(w.present(p) == app::Presentation::invalid);
	REQUIRE_FALSE(Image(INT_MAX, 2));
}

TEST_CASE("CPU compositing clipping paths and PNG round trip", "[ui]") {
	Image i(8, 8);
	Painter p(i);
	p.clear({0, 0, 1});
	p.save();
	p.clip({0, 0, 4, 8});
	p.fill(Path{}.rectangle({0, 0, 8, 8}), Color{1, 0, 0, .5});
	p.restore();
	REQUIRE(pixel(i.pixels()) == 0xff80007f);
	REQUIRE(pixel(i.pixels(), 6) == 0xff0000ff);
	p.fill(Path{}.ellipse({4, 4, 4, 4}), Brush({1, 1, 1}, {{4, 4}, {8, 8}, {0, 1, 0}}));
	REQUIRE(pixel(i.pixels(), 6, 6) != 0xff0000ff);
	auto small = i.cropped(4, 0, 2, 2).scaled(4, 4);
	REQUIRE(pixel(small.pixels()) == 0xff0000ff);
	REQUIRE_FALSE(i.cropped(-1, 0, 1, 1));
	auto file = std::filesystem::temp_directory_path() /
	            ("ladybyte-" + std::to_string(app::eventTime().count()) + ".png");
	REQUIRE(small.savePng(file));
	ImageCache cache;
	auto copy = cache.load(file);
	REQUIRE(copy);
	REQUIRE(pixel(copy.pixels()) == 0xff0000ff);
	std::ifstream in(file, std::ios::binary);
	std::vector<char> bytes((std::istreambuf_iterator<char>(in)), {});
	in.close();
	std::filesystem::remove(file);
	auto data = std::as_bytes(std::span(bytes));
	REQUIRE(ImageLoader::png(data));
	REQUIRE_FALSE(ImageLoader::png(data.first(35)));
	bytes[16] = 127;
	REQUIRE_FALSE(ImageLoader::png(data));
	REQUIRE_FALSE(ImageLoader::png({}));
}

TEST_CASE("UI copies shared image rows with their origin and alpha", "[ui]") {
	using namespace ladybyte::image;
	ui::ImageView widget;
	{
		const std::uint8_t rows[] = {0, 0, 255, 255, 99, 99, 99, 99, 255, 0, 0, 128};
		auto source = image::ImageView::create(std::as_bytes(std::span(rows)),
		                                       {1,
		                                        2,
		                                        image::PixelFormat::RGBA8,
		                                        ChannelModel::RGBA,
		                                        ColorSpace::SRGB,
		                                        AlphaMode::Straight,
		                                        ImageOrigin::BottomLeft},
		                                       8);
		REQUIRE(source);
		REQUIRE(widget.setImage(*source));
	}
	auto invalid = widget.setImage({});
	REQUIRE_FALSE(invalid);
	REQUIRE(invalid.error() == ImageError::InvalidImage);
	widget.arrange({0, 0, 1, 2});
	ui::Image target(1, 2);
	Painter painter(target);
	widget.paint(painter, Theme{});
	REQUIRE(pixel(target.pixels(), 0, 0) == 0x80800000);
	REQUIRE(pixel(target.pixels(), 0, 1) == 0xff0000ff);
	auto borrowed = target.imageView();
	REQUIRE(borrowed.data() == target.pixels().bytes.data());
	REQUIRE(borrowed.origin() == ImageOrigin::TopLeft);
	REQUIRE(borrowed.alpha_mode() == AlphaMode::Premultiplied);
}

TEST_CASE("UI loads JPEG through the Image codecs and preserves errors", "[ui]") {
	ui::Image surface(8, 8);
	Painter(surface).clear({1, 0, 0});
	const auto path = std::filesystem::temp_directory_path() /
	                  ("ladybyte-ui-" + std::to_string(app::eventTime().count()) + ".jpg");
	image::EncodeOptions options;
	options.format = image::ImageFormat::Jpeg;
	options.alpha_policy = image::EncodeAlphaPolicy::Discard;
	REQUIRE(surface.save(path, options));
	auto loaded = ImageLoader::loadImage(path);
	auto defaultLoaded = ImageLoader{}.file(path);
	auto cached = ImageCache{}.load(path);
	bool customCalled = false;
	ImageLoader loader([&](core::ByteView bytes) {
		customCalled = true;
		REQUIRE_FALSE(bytes.empty());
		REQUIRE_FALSE(ImageLoader::png(bytes));
		return surface;
	});
	auto custom = loader.file(path);
	std::filesystem::remove(path);

	REQUIRE(loaded);
	REQUIRE(defaultLoaded);
	REQUIRE(cached);
	REQUIRE(loaded->pixels().width == 8);
	const auto red = pixel(loaded->pixels());
	REQUIRE((red & 0xffff0000) >= 0xfff00000);
	REQUIRE(((red >> 8) & 0xff) < 8);
	REQUIRE((red & 0xff) < 8);
	REQUIRE(pixel(defaultLoaded.pixels()) == red);
	REQUIRE(pixel(cached.pixels()) == red);
	REQUIRE(customCalled);
	REQUIRE(custom.pixels().bytes.data() == surface.pixels().bytes.data());

	auto missing = ImageLoader::loadImage(path);
	REQUIRE_FALSE(missing);
	REQUIRE(missing.error() == image::ImageError::FileReadFailed);
	auto empty = ImageLoader::decodeImage({});
	REQUIRE_FALSE(empty);
	REQUIRE(empty.error() == image::ImageError::EmptyInput);
}

TEST_CASE("Painter accepts standalone text layouts", "[ui]") {
	REQUIRE(text::FontManager::add(LB_FONTS "Lato-Regular.ttf"));
	REQUIRE(text::FontManager::add(LB_FONTS "arabic/NotoNaskhArabic.ttf"));
	text::TextStyle style{{"Lato, Noto Naskh Arabic", 20}};
	text::TextLayout mixed("hello سلام", style, 120);
	Image i(120, 120);
	Painter p(i);
	p.text(mixed, {});
	bool ink = false;
	for (auto b : i.pixels().bytes) {
		ink |= b != std::byte{};
	}
	REQUIRE(ink);
}

TEST_CASE("Retained layout respects constraints and rejects cycles", "[ui]") {
	auto root = std::make_shared<Stack>();
	root->spacing = 5;
	root->setBox({.padding = {5, 5, 5, 5}});
	auto first = std::make_shared<Panel>();
	auto second = std::make_shared<Panel>();
	first->setBox({.minimum = {10, 20}, .maximum = {30, 25}, .horizontal = Alignment::center});
	second->setBox({.minimum = {20, 10}});
	REQUIRE(root->add(first));
	REQUIRE_FALSE(first->add(root));
	REQUIRE_FALSE(root->add(first));
	REQUIRE(root->add(second));
	REQUIRE(root->measure({100, 100}).height == 45);
	root->arrange({0, 0, 100, 100});
	REQUIRE(first->geometry().x == 45);
	REQUIRE(second->geometry().y == 30);
	REQUIRE(root->hitTest({45, 10}) == first);
	first->setVisible(false);
	REQUIRE(root->hitTest({45, 10}) == root);
	std::weak_ptr<Widget> ref = first;
	first.reset();
	root.reset();
	REQUIRE(ref.expired());
	REQUIRE_FALSE(second->parent());
}

TEST_CASE_METHOD(Session, "Pointer activation survives removal and is isolated by window", "[ui]") {
	auto root = std::make_shared<Panel>();
	auto b = std::make_shared<Button>("go");
	root->add(b);
	auto v = View::attach(a, id, root);
	auto other = std::make_shared<Button>("other");
	auto v2 = View::attach(a, open(), other);
	int clicks = 0, handled = 0;
	auto listener = a.events().subscribe<app::MouseButtonReleased>(
	    [&](auto&, core::events::DispatchContext& c) {
		    handled += c.handled();
	    });
	std::weak_ptr<Button> weak = b;
	b->clicked = [&] {
		clicks++;
		root->remove(weak.lock());
	};
	b.reset();
	frame();
	REQUIRE(v->result() == app::Presentation::presented);
	REQUIRE(a.framebuffer(id).valid());
	send(app::MouseButtonPressed{});
	send(app::MouseButtonReleased{});
	send(app::MouseButtonReleased{});
	frame();
	REQUIRE(clicks == 1);
	REQUIRE(handled == 1);
	REQUIRE(weak.expired());
	REQUIRE_FALSE(other->focused());
	REQUIRE(v2->frames() == 1);
}

TEST_CASE_METHOD(Session, "Keyboard traversal activation and cancellation", "[ui]") {
	auto root = std::make_shared<Stack>();
	auto b = std::make_shared<Button>("A"), c = std::make_shared<Button>("B");
	root->add(b);
	root->add(c);
	auto v = View::attach(a, id, root);
	int clicks = 0;
	c->clicked = [&] {
		++clicks;
	};
	frame();
	send(app::KeyPressed{43});
	send(app::KeyPressed{43});
	send(app::KeyPressed{44});
	send(app::KeyRepeated{44});
	send(app::KeyReleased{44});
	frame();
	REQUIRE(c->focused());
	REQUIRE(clicks == 1);
	send(app::KeyPressed{40});
	send(app::WindowUnfocused{});
	send(app::KeyReleased{40});
	frame();
	REQUIRE_FALSE(c->pressed());
	REQUIRE(clicks == 1);
	send(app::TouchStarted{ladybyte::platform::TouchId{1}, {5, 50}});
	send(app::TouchCancelled{ladybyte::platform::TouchId{1}});
	send(app::TouchEnded{ladybyte::platform::TouchId{1}, {5, 50}});
	frame();
	REQUIRE(clicks == 1);
	send(app::TouchStarted{ladybyte::platform::TouchId{2}, {5, 50}});
	send(app::TouchEnded{ladybyte::platform::TouchId{2}, {5, 50}});
	frame();
	REQUIRE(clicks == 2);
}

TEST_CASE_METHOD(Session,
                 "Synthetic releases capture loss and disabled controls cannot click",
                 "[ui]") {
	auto b = std::make_shared<Button>("go");
	auto v = View::attach(a, id, b);
	int clicks = 0;
	b->clicked = [&] {
		clicks++;
	};
	frame();
	send(app::MouseButtonPressed{});
	send(app::MouseButtonReleased{}, true);
	send(app::MouseButtonPressed{});
	send(app::MouseCaptureLost{});
	send(app::MouseButtonReleased{});
	send(app::MouseButtonPressed{});
	frame();
	REQUIRE(b->pressed());
	b->setEnabled(false);
	b->setEnabled(true);
	send(app::MouseButtonReleased{});
	frame();
	REQUIRE(clicks == 0);
	REQUIRE_FALSE(b->pressed());
}

TEST_CASE_METHOD(Session, "Idle UI skips rasterization and survives surface transitions", "[ui]") {
	struct Counter : Panel {
		int measures{};

		Size measureContent(Size s) override {
			++measures;
			return s;
		}
	};

	auto root = std::make_shared<Counter>();
	auto v = View::attach(a, id, root);
	frame();
	frame();
	REQUIRE(v->frames() == 1);
	root->invalidate();
	root->invalidate();
	frame();
	REQUIRE(v->frames() == 2);
	REQUIRE(root->measures == 1);
	send(app::WindowScaleChanged{2});
	send(app::FramebufferResized{240, 160});
	frame();
	REQUIRE(root->geometry().width == 120);
	REQUIRE(a.framebuffer(id).width == 240);
	REQUIRE(root->measures == 2);
	const auto retired = a.window(id)->surfaceIdentity;
	send(app::SurfaceDestroyed{retired});
	root->invalidate();
	frame();
	REQUIRE(v->frames() == 3);
	send(app::SurfaceCreated{ladybyte::platform::SurfaceId{retired.value + 1}});
	frame();
	REQUIRE(v->frames() == 4);
	send(app::SurfaceDestroyed{retired});
	send(app::SurfaceResized{640, 480, retired});
	frame();
	CHECK(v->frames() == 4);
	CHECK(v->result() == app::Presentation::presented);
	send(app::ApplicationSuspended{});
	root->invalidate();
	frame();
	REQUIRE(v->frames() == 4);
	send(app::ApplicationResumed{});
	frame();
	REQUIRE(v->frames() == 5);
	v.reset();
	root->invalidate();
	frame();
}
