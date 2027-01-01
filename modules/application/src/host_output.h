#pragma once

#include "host_media.h"
#if defined(__APPLE__)
#include <TargetConditionals.h>
#endif

namespace ladybyte::application::detail {
  using OutputIdentity=std::uintptr_t;

  // Per-window lifetime: never carry the previous monitor's color facts
  // over to the next monitor, even within the ordinary sampling interval.
  class WindowOutputSampler {
  public:
    using Clock=HostMediaSampler<css::MediaOutputCapabilities>::Clock;
    template<class Reader>
    void refresh(ui::Context& context,Clock::time_point now,OutputIdentity output,Reader&& reader) {
      if(output!=identity_){sampler_.reset();identity_=output;}
      if(!output){context.setHostOutputCapabilities({});return;}
      context.setHostOutputCapabilities(sampler_.sample(now,[&] {
        return std::forward<Reader>(reader)(output);
      }));
    }
    void reset() noexcept {sampler_.reset();identity_=0;}
  private:
    OutputIdentity identity_{};
    HostMediaSampler<css::MediaOutputCapabilities> sampler_;
  };

  // Windows can independently report the active display wire depth
  // and whether the specific output device uses an indexed palette.
  // Wire depth is not the lookup table's component precision.
  struct WindowsOutputFacts {
    std::optional<std::uint32_t> colorWireBits;
    std::optional<bool> paletteBased;
    std::optional<std::uint32_t> paletteEntries;

    css::MediaOutputCapabilities capabilities() const noexcept {
      css::MediaOutputCapabilities result;
      if(paletteBased==false)result.colorIndexEntries=0;
      else if(paletteBased==true&&paletteEntries&&*paletteEntries>0)
        result.colorIndexEntries=paletteEntries;
      if(colorWireBits&&*colorWireBits>0) {
        result.monochromeBits=0; // confirmed color wire output
        if(paletteBased==false)result.colorBits=colorWireBits;
      }
      return result;
    }
  };

#if defined(_WIN32)
  OutputIdentity windowsOutputIdentity(SDL_Window*) noexcept;
  css::MediaOutputCapabilities readWindowsOutputCapabilities(OutputIdentity) noexcept;
#elif defined(__APPLE__) && TARGET_OS_OSX
  OutputIdentity macOutputIdentity(SDL_Window*) noexcept;
  css::MediaOutputCapabilities readMacOutputCapabilities(SDL_Window*,OutputIdentity) noexcept;
#elif defined(__APPLE__) && TARGET_OS_IOS
  OutputIdentity uiKitOutputIdentity(SDL_Window*) noexcept;
  css::MediaOutputCapabilities readUIKitOutputCapabilities(SDL_Window*,OutputIdentity) noexcept;
#endif
  void refreshWindowOutput(WindowOutputSampler&,ui::Context&,SDL_Window*);
}
