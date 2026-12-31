#pragma once

#include <ladybyte/css/media.h>

namespace ladybyte::ui::portable_detail {
  // The UIKit host's interface capability, not the current viewport or
  // last input event. Mac-hosted iOS/Catalyst and unrecognized idioms
  // must not be inferred to have a touchscreen merely from their UI.
  enum class UIKitInputHost { Touch, Unclassified };

  inline css::MediaInputCapabilities uiKitInputCapabilities(
      UIKitInputHost host,bool connectedMouse) {
    css::MediaInputCapabilities result;
    if(host!=UIKitInputHost::Touch)return result;
    result.primaryPointer=css::MediaPointer::Coarse;
    result.primaryHover=false;
    result.anyCoarse=true;
    // GameController gives positive mouse evidence on iOS/iPadOS.
    // A missing mouse does not establish that no pen or other fine or
    // hovering device is available. Keep those facts independently unknown.
    if(connectedMouse) {
      result.anyFine=true;
      result.anyHover=true;
    }
    return result;
  }
}
