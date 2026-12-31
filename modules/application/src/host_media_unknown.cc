#include "host_media.h"

namespace ladybyte::application::detail {
  std::optional<bool> readNativeReducedMotion() noexcept { return {}; }
#if defined(__APPLE__)
  css::MediaInputCapabilities readNativeInputCapabilities() noexcept { return {}; }
#endif
  // Other native OS sources are connected separately; absence is unknown.
  css::MediaAccessibilityPreferences readNativeAccessibilityPreferences() noexcept { return {}; }
  void resetNativeHostMedia() noexcept {}
}
