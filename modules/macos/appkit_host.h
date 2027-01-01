#pragma once
#import <AppKit/AppKit.h>

namespace ladybyte::ui::appkit_detail {
  void bindHost(NSView*, NSDictionary*, NSArray<NSString*>*);
  void releaseHost() noexcept;
  void resizeHost();
  void refreshDisplayMedia();
  void showError(const char* message);
}  // namespace ladybyte::ui::appkit_detail
