#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "host_media.h"

#include <windows.h>

namespace ladybyte::application::detail {
  std::optional<bool> readNativeReducedMotion() noexcept {
    BOOL enabled = FALSE;
    // The Windows client-area animation parameter is the accessibility
    // preference. Failure is unknown, not "reduce" or "no preference".
    if (!SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &enabled, 0))
      return {};
    return enabled == FALSE;
  }
  void resetNativeHostMedia() noexcept {}
}
