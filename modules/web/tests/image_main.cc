#include "image_form.h"
#include <ladybyte/ui/image.h>
#include <ladybyte/ui/context.h>
#include <emscripten.h>

namespace {
  using namespace ladybyte::ui;
  ImageForm form;
  Context imperative;
  Image* picture{};
}

extern "C" {
  EMSCRIPTEN_KEEPALIVE void image_restart() {
    imperative.setRoot({});
    picture = nullptr;
    form = ImageForm{};
    declarative::setContent(declarative::Component<ImageForm>(form));
  }
  EMSCRIPTEN_KEEPALIVE void image_style() {
    form.cover.set(true);
    form.wide.set(true);
    form.alt.set("Album");
    declarative::update();
  }
  EMSCRIPTEN_KEEPALIVE void image_uri(int mode) {
    form.uri.set(mode == 0 ? "" : mode == 1 ? "app://images/cover.png"
      : mode == 2 ? "builtin://images/second.png" : "app://missing.png");
    declarative::update();
  }
  EMSCRIPTEN_KEEPALIVE void image_imperative() {
    declarative::unmount();
    auto& root = imperative.createElement<Panel>();
    auto detached = std::make_unique<Image>();
    detached->setId("imperative_image");
    detached->setSource("app://images/cover.png");
    detached->setAlt("Imperative");
    detached->setFit(ImageFit::Stretch);
    detached->setCss("width:64px;height:48px");
    picture = detached.get();
    root.add(std::move(detached));
  }
  EMSCRIPTEN_KEEPALIVE int image_invalid() {
    int rejected = 0;
    for (const auto* uri : {"https://example.com/image.png", "app://../cover.png", "app://missing.png"}) {
      try { picture->setSource(uri); }
      catch (const std::exception&) { ++rejected; }
    }
    return picture->sourceUri() == "app://images/cover.png" ? rejected : 0;
  }
  EMSCRIPTEN_KEEPALIVE void image_picture() {
    imperative.setRoot({});
    picture=nullptr;
    auto builder=ResponsiveArtwork().key("responsive");
    declarative::setContent(std::move(builder).css("width:120px;height:80px"));
  }
  EMSCRIPTEN_KEEPALIVE void image_picture_imperative() {
    declarative::unmount();
    auto& p=imperative.createElement<Picture>();
    p.setId("imperative_picture");
    p.setSources({Source("app://missing.png"),Source("app://images/wide.png")});
    p.setSource("app://images/cover.png");
    p.setCss("width:120px;height:80px");
  }
  EMSCRIPTEN_KEEPALIVE void image_imperative_clear() { picture->setSource(""); }
  EMSCRIPTEN_KEEPALIVE void image_imperative_restore() {
    picture->setSource("builtin://images/second.png");
    picture->setFit(ImageFit::Natural);
    picture->setCss("width:40px;height:40px");
  }
}
int main() { image_restart(); }
