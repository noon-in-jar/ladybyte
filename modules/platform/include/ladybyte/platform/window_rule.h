#pragma once

namespace ladybyte::platform {
  enum class WindowRole {
    Normal,   ///< Standard application window
    Utility,  ///< Floating tool or auxiliary window
    Popup,    ///< Temporary native popup surface
  };
}  // namespace ladybyte::platform
