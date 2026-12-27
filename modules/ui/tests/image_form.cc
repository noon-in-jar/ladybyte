#include "image_form.h"

#include <catch2/catch_test_macros.hpp>

namespace {
  auto raster(int width, int height) {
    return std::make_shared<const ladybyte::graphics::ImageData>(
      ladybyte::core::Size<int>{width,height}, std::vector<std::uint32_t>(width * height, 0xff224466));
  }
}

TEST_CASE("Shared LBX Image uses resource URIs and preserves decoded source compatibility") {
  using namespace ladybyte::ui;
  Context context;
  auto cover = raster(2, 1), second = raster(1, 2);
  int requests{};
  context.setImageLoader([&](const std::string& uri) -> ladybyte::graphics::ImageResource {
    ++requests;
    if (uri == "app://images/cover.png") return cover;
    if (uri == "builtin://images/second.png") return second;
    return {};
  });
  declarative::ElementRef<Image> ref;
  declarative::setContent(context, Artwork("app://images/cover.png", ImageFit::Contain, "Cover").ref(ref));
  auto* image = ref.get();
  REQUIRE(image);
  CHECK(image->sourceUri() == "app://images/cover.png");
  CHECK(image->intrinsicSize() == Size{2,1});
  CHECK(image->alt() == "Cover");
  CHECK(image->fit() == ImageFit::Contain);
  CHECK(requests == 1);
  declarative::setContent(context,
    Artwork("app://images/cover.png", ImageFit::Cover, "Album", "width:80px;height:48px").ref(ref));
  CHECK(ref.get() == image);
  CHECK(image->alt() == "Album");
  CHECK(image->fit() == ImageFit::Cover);
  CHECK(requests == 1);
  declarative::setContent(context, Artwork("builtin://images/second.png", ImageFit::Cover, "").ref(ref));
  CHECK(ref.get() == image);
  CHECK(image->intrinsicSize() == Size{1,2});
  CHECK(requests == 2);
  // One source property, whether a URI or decoded pixels.
  CHECK_THROWS_AS(declarative::Image().source(cover).source("app://images/cover.png"), std::invalid_argument);
  declarative::setContent(context, declarative::Image().key("art").source(cover).ref(ref));
  CHECK(ref.get() == image);
  CHECK(image->sourceUri().empty());
  CHECK(image->intrinsicSize() == Size{2,1});
  CHECK(requests == 2);
  declarative::setContent(context, Artwork("app://images/cover.png", ImageFit::Contain, "").ref(ref));
  CHECK(ref.get() == image);
  CHECK(image->intrinsicSize() == Size{2,1});
  CHECK(requests == 3);
  declarative::setContent(context, Artwork("", ImageFit::Contain, "").ref(ref));
  CHECK(ref.get() == image);
  CHECK(image->intrinsicSize() == Size{});
  CHECK(requests == 3);
}

TEST_CASE("Imperative image resource resolution is transactional and follows attachment") {
  using namespace ladybyte::ui;
  Context first, second;
  int loads{};
  first.setImageLoader([&](const std::string& uri) -> ladybyte::graphics::ImageResource {
    ++loads;
    return uri == "app://images/cover.png" ? raster(2,1) : nullptr;
  });
  second.setImageLoader([](const std::string&) { return raster(4,4); });
  auto detached = std::make_unique<Image>();
  auto* image = detached.get();
  detached->setSource("app://images/cover.png");
  detached->setAlt("Description");
  detached->setFit(ImageFit::Cover);
  CHECK(detached->intrinsicSize() == Size{});
  auto& root = first.createElement<Panel>();
  root.add(std::move(detached));
  CHECK(image->intrinsicSize() == Size{2,1});
  CHECK(loads == 1);
  for (const auto* invalid : {"https://example.com/image.png", "app://../cover.png", "app://", "app://a//b.png",
                              "app://a%2fb.png", "file:///tmp/cover.png"}) {
    CHECK_THROWS_AS(image->setSource(invalid), std::invalid_argument);
    CHECK(image->sourceUri() == "app://images/cover.png");
  }
  CHECK(loads == 1);
  CHECK_THROWS_AS(image->setSource("app://unknown.png"), std::runtime_error);
  CHECK(image->sourceUri() == "app://images/cover.png");
  CHECK(image->intrinsicSize() == Size{2,1});
  auto removed = root.remove(*image);
  CHECK(image->intrinsicSize() == Size{});
  second.createElement<Panel>().add(std::move(removed));
  CHECK(image->intrinsicSize() == Size{4,4});
  image->setSource(raster(3,3));
  CHECK(image->sourceUri().empty());
  CHECK(image->intrinsicSize() == Size{3,3});
  image->setSource({});
  CHECK(image->intrinsicSize() == Size{});
  image->setSource(nullptr);
  CHECK(image->sourceUri().empty());
}

TEST_CASE("Picture chooses ordered alternatives on resize and density changes without rebuilding the widget") {
  using namespace ladybyte::ui;
  Context context;
  context.setViewportMetrics({{320,700},{},1});
  std::vector<std::string> loads;
  context.setImageLoader([&](const std::string& uri)->ladybyte::graphics::ImageResource {
    loads.push_back(uri);
    if(uri.ends_with("cover.png"))return raster(2,2);
    if(uri.ends_with("wide.png"))return raster(4,2);
    if(uri.ends_with("tall.png"))return raster(2,4);
    if(uri.ends_with("retina.png"))return raster(8,4);
    return {};
  });
  declarative::ElementRef<Picture> ref;
  declarative::setContent(context,ResponsiveArtwork().ref(ref));
  auto* picture=ref.get();
  REQUIRE(picture);
  CHECK(picture->widgetType()==Type::Picture);
  CHECK(picture->intrinsicSize()==Size{2,4});
  CHECK(picture->alt()=="Responsive cover");
  context.setViewportMetrics({{900,500},{},1});
  CHECK(picture->intrinsicSize()==Size{4,2});
  context.setViewportMetrics({{900,500},{},2});
  CHECK(picture->intrinsicSize()==Size{8,4});
  auto count=loads.size();
  context.setViewportMetrics({{920,500},{},2});
  CHECK(picture->intrinsicSize()==Size{8,4});
  CHECK(loads.size()==count);
  CHECK(ref.get()==picture);
  picture->setSources({Source("app://missing.png"),Source("app://images/wide.png")});
  CHECK(picture->intrinsicSize()==Size{4,2});
  picture->setSources({Source("app://missing.png")});
  CHECK(picture->intrinsicSize()==Size{2,2});
  CHECK_THROWS(picture->setSources({Source()}));
  CHECK(picture->intrinsicSize()==Size{2,2});
  REQUIRE_THROWS(Source("https://invalid.example/a.png"));
  REQUIRE_THROWS(Source("app://a.png 1x, app://b.png 100w"));
  REQUIRE_THROWS(Source("app://a.png 1x, app://b.png 1x"));
  REQUIRE_THROWS(Source("app://a.png 0x"));
  REQUIRE_THROWS(Source("app://a.png").media("(min-width: 7em)"));
  REQUIRE_THROWS(Source("app://a.png").media("(min-width: 7px) and "));
  // Removing the fallback in a retained declarative Picture clears it; it
  // must not invoke Image's decoded-resource overload or retain old pixels.
  declarative::setContent(context,declarative::Picture().src("app://images/cover.png").ref(ref));
  REQUIRE(ref.get());
  CHECK(ref.get()->intrinsicSize()==Size{2,2});
  declarative::setContent(context,declarative::Picture().ref(ref));
  CHECK(ref.get()->sourceUri().empty());
  CHECK(ref.get()->intrinsicSize()==Size{});
  CHECK_THROWS(Source("app://a.png 1e-999x"));
  auto widths=Source("app://a.png 100w, app://b.png 200w, app://c.png 400w").sizes("100px");
  CHECK(widths.ordered({{900,500},{},2}).front()=="app://b.png");
  CHECK(widths.ordered({{900,500},{},5}).front()=="app://c.png");
  auto media=Source("app://a.png").media("(min-width: 600px) and (orientation: landscape)");
  CHECK(media.matches({{600,500},{}}));
  CHECK_FALSE(media.matches({{599,500},{}}));
  CHECK_FALSE(media.matches({{600,700},{}}));
  CHECK(Source("app://a.png").media("(min-width: 0px)").matches({{1,1},{}}));
  CHECK(Source("app://a.png").type("image/avif").ordered({{600,500},{}}).empty());
  CHECK(Source("app://a.PNG").type("IMAGE/PNG").ordered({{600,500},{}}).size()==1);
}
