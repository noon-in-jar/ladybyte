#pragma once
#include <cstdint>

namespace ladybyte::ui::detail {
  // Logical key codes forwarded by WindowUiHost (SDL3 SDL_keycode.h).
  constexpr std::uint32_t pageUp = 0x4000004b, pageDown = 0x4000004e;
  constexpr std::uint32_t home = 0x4000004a, end = 0x4000004d, right = 0x4000004f,
                          left = 0x40000050, down = 0x40000051, up = 0x40000052;
}  // namespace ladybyte::ui::detail
