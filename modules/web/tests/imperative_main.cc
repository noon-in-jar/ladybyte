#include "../../ui/tests/imperative_view.h"
#include <ladybyte/ui/declarative.h>
#include <emscripten.h>

namespace {
  ladybyte::ui::Context context;
  std::unique_ptr<ImperativeView> view;
}

extern "C" {
  EMSCRIPTEN_KEEPALIVE void imperative_restart() {
    view.reset();
    context.setRoot({});
    view = std::make_unique<ImperativeView>(context);
  }

  EMSCRIPTEN_KEEPALIVE int imperative_replace() { return view->replaceButton(); }
  EMSCRIPTEN_KEEPALIVE int imperative_guarded() { return view->protectedDuringDispatch; }
  EMSCRIPTEN_KEEPALIVE void imperative_enable(int enabled) { view->button->setEnabled(enabled); }
  EMSCRIPTEN_KEEPALIVE void imperative_show(int visible) { view->panel.setVisible(visible); }
  EMSCRIPTEN_KEEPALIVE int imperative_second_context_rejected() {
    ladybyte::ui::Context other;
    try {
      other.createElement<ladybyte::ui::Panel>();
      return 0;
    } catch (const std::logic_error&) {
      return 1;
    }
  }
  EMSCRIPTEN_KEEPALIVE int imperative_context_destruction() {
    std::weak_ptr<void> lifetime;
    {
      ladybyte::ui::Context temporary;
      auto& root = temporary.createElement<ladybyte::ui::Panel>();
      lifetime = root.lifetime();
      root.createElement<ladybyte::ui::Label>("Temporary");
    }
    return lifetime.expired();
  }
  EMSCRIPTEN_KEEPALIVE int imperative_declarative_rejected() {
    try {
      ladybyte::ui::declarative::setContent(ladybyte::ui::declarative::Label("Other"));
      return 0;
    } catch (const std::logic_error&) { return 1; }
  }
}

int main() { imperative_restart(); }
