#include "host_media.h"

namespace ladybyte::application::detail {
  namespace {
    ReducedMotionSampler motion;
  }

  void refreshHostMedia(ui::Context& context) {
    motion.refresh(context, ReducedMotionSampler::Clock::now(), readNativeReducedMotion);
  }

  void resetHostMedia() noexcept { motion.reset(); resetNativeHostMedia(); }
}
