#include "basic_form.h"
#include <ladybyte/ui.h>
#include <emscripten.h>

namespace {
  using namespace ladybyte::ui;
  BasicForm form;
  Context imperative;
  std::unique_ptr<Context> bound;
  struct ViewportProbe {
      Context* context;
      auto render() {
        auto metrics = context->viewportMetrics();
        return declarative::Panel(
          declarative::Label(std::to_string(int(metrics.size.width))).id("viewport_width"),
          declarative::Label(metrics.orientation() == ViewportOrientation::Landscape
            ? "Landscape" : "Portrait").id("viewport_orientation"),
          declarative::Label(std::to_string(int(metrics.contentSize().height))).id("viewport_content"),
          declarative::Button("Persistent").id("viewport_button"))
          .orientation(metrics.orientation() == ViewportOrientation::Landscape
            ? Orientation::Horizontal : Orientation::Vertical).id("viewport_panel");
      }
  };
}

extern "C" {
  EMSCRIPTEN_KEEPALIVE void basic_restart() {
    imperative.setRoot({});
    form = BasicForm{};
    declarative::setContent(declarative::Component<BasicForm>(form));
  }
  EMSCRIPTEN_KEEPALIVE void basic_mode(int mode) { form.mode.set(mode); declarative::update(); }
  EMSCRIPTEN_KEEPALIVE void basic_reverse(int value) { form.reverse.set(value); declarative::update(); }
  EMSCRIPTEN_KEEPALIVE void basic_include(int value) { form.includeFirst.set(value); declarative::update(); }
  EMSCRIPTEN_KEEPALIVE void basic_enabled(int value) { form.enabled.set(value); declarative::update(); }
  EMSCRIPTEN_KEEPALIVE void basic_visible(int value) { form.visible.set(value); declarative::update(); }
  EMSCRIPTEN_KEEPALIVE int basic_imperative_rejected() {
    try {
      imperative.createElement<Panel>();
      return 0;
    } catch (const std::logic_error&) { return 1; }
  }
  EMSCRIPTEN_KEEPALIVE void basic_empty_handler() {
    using namespace ladybyte::ui::declarative;
    setContent(declarative::Panel(
      declarative::Button("No action").id("empty_action").onClick(std::function<void()>{}),
      declarative::Label("Ready").id("empty_label")));
  }
  EMSCRIPTEN_KEEPALIVE void basic_image(int invalid) {
    // The existing Web-only source/alt contract must survive the shared
    // element projection. A missing resource still clears the failed mount.
    using namespace ladybyte::ui::declarative;
    setContent(declarative::Panel(
      declarative::Image().id("basic_image").alt("Cover")
        .source(invalid ? "app://missing.png" : "").css("width:64px")));
  }
  EMSCRIPTEN_KEEPALIVE void basic_context_bound() {
    declarative::unmount();
    bound = std::make_unique<Context>();
    form = BasicForm{};
    declarative::setContent(*bound, declarative::Component<BasicForm>(form));
  }
  EMSCRIPTEN_KEEPALIVE void basic_viewport() {
    declarative::setContent(declarative::Component<ViewportProbe>(&imperative));
  }
  EMSCRIPTEN_KEEPALIVE void basic_context_release() { bound.reset(); }
  EMSCRIPTEN_KEEPALIVE void basic_imperative() {
    declarative::unmount();
    auto& p = imperative.createElement<Panel>();
    p.setId("after_basic");
    p.createElement<Label>("Ready");
  }
}

int main() { basic_restart(); }
