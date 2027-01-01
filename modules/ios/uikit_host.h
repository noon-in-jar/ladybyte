#pragma once
#import <UIKit/UIKit.h>

namespace ladybyte::ui::ios_detail {
  // The scene owns the Context and the host view. Only the main thread may
  // mount or mutate UIKit widgets.
  void bindHost(UIView* view, NSDictionary* assets, NSArray<NSString*>* globals);
  void releaseHost() noexcept;
  void layoutPopups();
  void refreshDisplayMedia();
  // Generated application event observation never consumes native events.
  void observePointerEvent(UIEvent*) noexcept;
  void pointerLayoutChanged() noexcept;
  void cancelPointer() noexcept;
  void dismissPopups(UIView* host);
  void showError(const char* message);
}
