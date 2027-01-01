#pragma once

#include <ladybyte/css/media.h>

namespace ladybyte::ui::portable_detail {
  // Root presentation topology, independent of authored CSS overflow,
  // content measurement, scroller visibility and window geometry.
  enum class AppleRootOverflowModel { Unknown, WidthConstrainedScroll, FixedSafeArea };
  inline css::MediaOverflowCapabilities appleRootOverflowCapabilities(
      AppleRootOverflowModel model, bool associated) noexcept {
    if(!associated)return {};
    using B=css::MediaOverflowBlock;using I=css::MediaOverflowInline;
    switch(model) {
      // AppKit always lays out the document at clip width and permits
      // vertical expansion. It explicitly resets horizontal offsets.
      case AppleRootOverflowModel::WidthConstrainedScroll:return {B::Scroll,I::None};
      // UIKit mounts directly into the safe-area host with constraints,
      // not into a root scrolling or paginated presentation.
      case AppleRootOverflowModel::FixedSafeArea:return {B::None,I::None};
      default:return {};
    }
  }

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
