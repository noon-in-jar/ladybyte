#include "host_media.h"

namespace ladybyte::application::detail {
  std::optional<bool> readNativeReducedMotion() noexcept { return {}; }
#if defined(__APPLE__)
  css::MediaInputCapabilities readNativeInputCapabilities() noexcept { return {}; }
#endif
  void resetNativeHostMedia() noexcept {}
}
