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
