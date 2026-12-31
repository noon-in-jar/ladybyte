#pragma once
#include "host_media.h"
#include "host_forced_palette.h"
#include "../../ui/src/forced_palette_access.h"

namespace ladybyte::application::detail {
  // Sample once per main-thread cadence for every visible SDL window.
  // Cache an immutable palette only when an actual enabled host reports
  // a complete palette. No contrast preference by itself activates CSS.
  class ForcedPaletteSampler : public HostMediaSampler<std::shared_ptr<const ui::detail::ForcedPalette>> {
  public:
    template<class Reader>
    void refresh(ui::Context& context,Clock::time_point now,Reader&& reader) {
      auto value=sample(now,[&]() -> std::shared_ptr<const ui::detail::ForcedPalette> {
        auto observed=std::forward<Reader>(reader)();
        if(observed.requested!=true||!observed.palette||!observed.palette->complete())return {};
        return std::make_shared<const ui::detail::ForcedPalette>(std::move(*observed.palette));
      });
      ui::detail::ForcedPaletteAccess::setFromHost(context,std::move(value));
    }
  };
}
