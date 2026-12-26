#pragma once
#include <ladybyte/ui.h>

#include <stdexcept>
#include <string>

/// Identical view implementation for the native and Web regression drivers.
/// No LBX, backend types, conditional compilation or DOM calls.
struct ImperativeView {
    ladybyte::ui::Context& context;
    ladybyte::ui::Panel& panel;
    ladybyte::ui::Label& label;
    ladybyte::ui::Button* button{};
    ladybyte::core::EventConnection connection;
    int count{};
    bool protectedDuringDispatch{};

    explicit ImperativeView(ladybyte::ui::Context& context)
      : context(context),
        panel(context.createElement<ladybyte::ui::Panel>(ladybyte::ui::Orientation::Horizontal, 12)),
        label(panel.createElement<ladybyte::ui::Label>("0")) {
      panel.setId("imperative");
      panel.setCss("background-color: #edebdd");
      label.setId("count");
      label.setClasses({"counter-label"});
      label.setCss("color: red");
      ladybyte::ui::Box box;
      box.limits.min.width = 32;
      label.setBox(box);
      addButton();
    }

    void addButton() {
      using namespace ladybyte::ui;
      button = &panel.createElement<Button>("Add one");
      button->setId("increment");
      connection = button->clicked.subscribe<Clicked>([this](const Clicked&) {
        label.setText(std::to_string(++count));
        try {
          panel.remove(*button);
        } catch (const std::logic_error&) {
          protectedDuringDispatch = true;
        }
      });
    }

    bool replaceButton() {
      auto old = button->lifetime();
      auto detached = panel.remove(*button);
      if (!detached || detached->parent() || old.expired()) return false;
      detached.reset();
      addButton();
      panel.moveChild(*button, 0);
      return old.expired();
    }
};
