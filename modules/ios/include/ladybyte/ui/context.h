#pragma once
#include <ladybyte/ui/declarative.h>

namespace ladybyte::ui {
  // One description tree per UIKit scene.
  struct Context {
    std::optional<declarative::Description> root;
  };

  namespace declarative {
    inline void setContent(Context& context, Description root) {
      context.root = std::move(root);
    }
  }
}
