#pragma once

#include <ladybyte/css/media.h>

namespace ladybyte::ui::portable_detail {
  // Native AppKit window style, not window geometry or its zoom state.
  struct MacPresentationFacts {
    bool attached{},onscreen{},miniaturized{},fullscreen{};
    std::optional<css::MediaDisplayMode> mode() const noexcept {
      if(!attached||!onscreen||miniaturized)return {};
      return fullscreen?css::MediaDisplayMode::Fullscreen:css::MediaDisplayMode::Standalone;
    }
  };

  enum class AppleScenePresentation { Unknown, ForegroundActive, ForegroundInactive, Background, Unattached };
  struct UIKitPresentationFacts {
    bool attached{},visible{},rootController{};
    AppleScenePresentation scene{};
    // SDL can request immersive styling without actually owning the
    // display. That request does not prove a specific applied mode.
    bool ambiguousFullscreenRequest{};
    std::optional<css::MediaDisplayMode> mode() const noexcept {
      if(!attached||!visible||!rootController||ambiguousFullscreenRequest)return {};
      if(scene!=AppleScenePresentation::ForegroundActive&&
         scene!=AppleScenePresentation::ForegroundInactive)return {};
      // Native UIKit app shell, including windowed/multitasking scenes.
      // No distinct confirmed fullscreen presentation is supplied by UIKit.
      return css::MediaDisplayMode::Standalone;
    }
  };
}
