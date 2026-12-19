#pragma once

#include <cstdint>
#include <optional>
#include <string>

#include "window_id.h"
#include "window_rule.h"

namespace ladybyte::platform {
  struct WindowDescriptor {
      std::string title = "Ladybyte";

      std::int32_t width = 800;
      std::int32_t height = 600;

      WindowRole role = WindowRole::Normal;
      std::optional<WindowId> parent;

      bool resizeable = true;
      bool decorated = true;
      bool visible = true;
      bool modal = false;
      bool highPixelDensity = true;
  };
}  // namespace ladybyte::platform
