#pragma once

#include <ladybyte/css/media.h>
#include <ladybyte/graphics/color.h>
#include <type_traits>

namespace ladybyte::ui::detail {
  // Current authored CSS paint pipeline (not the monitor, system-owned
  // native controls, video plane, or a future HDR/wide-gamut renderer).
  // Cairo draws byte sRGB channels into RGB24 and SDL uploads XRGB8888;
  // AppKit/ UIKit paint the same mapped byte values via native colors.
  // Never claim wide gamut/HDR from a capable display alone.
  inline css::MediaColorCapabilities nativeCssColorCapabilities() noexcept {
    static_assert(std::is_same_v<decltype(graphics::Color::red),std::uint8_t>);
    static_assert(std::is_same_v<decltype(graphics::Color::green),std::uint8_t>);
    static_assert(std::is_same_v<decltype(graphics::Color::blue),std::uint8_t>);
    return {.srgb=true,.p3=false,.rec2020=false,.standardRange=true,.highRange=false};
  }
}
