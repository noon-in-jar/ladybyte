#pragma once

#include "host_media.h"
#include <array>
#include <span>
#include <vector>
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
    // Wayland emits a display-change event from actual surface output
    // enter events. SDL's generic display getter can fall back to primary.
    void observeDisplayChange(SDL_DisplayID display) noexcept {observedDisplay_=display;reset();}
    SDL_DisplayID observedDisplay() const noexcept {return observedDisplay_;}
  private:
    OutputIdentity identity_{};
    SDL_DisplayID observedDisplay_{};
    HostMediaSampler<css::MediaOutputCapabilities> sampler_;
  };

  // Standard range matches any visual device. No screen gamut or HDR
  // threshold is inferred from a window, pixel format, or bit depth.
  inline css::MediaOutputCapabilities withVisualOutput(css::MediaOutputCapabilities result,
      bool associated) noexcept {
    if(associated)result.visual.standardRange=true;
    return result;
  }

  inline bool windowIntersectsDisplay(const SDL_Rect& window,const SDL_Rect& display) noexcept {
    if(window.w<=0||window.h<=0||display.w<=0||display.h<=0)return false;
    return std::int64_t(window.x)<std::int64_t(display.x)+display.w&&
      std::int64_t(display.x)<std::int64_t(window.x)+window.w&&
      std::int64_t(window.y)<std::int64_t(display.y)+display.h&&
      std::int64_t(display.y)<std::int64_t(window.y)+window.h;
  }

  enum class LinuxDisplayBackend { Unknown, X11, Wayland };
  inline OutputIdentity linuxVisualOutputIdentity(LinuxDisplayBackend backend,bool visible,
      bool nativeSurface,SDL_DisplayID reported,bool validDisplay,
      bool intersects,SDL_DisplayID observed) noexcept {
    if(!visible||!nativeSurface||!reported||!validDisplay)return 0;
    if(backend==LinuxDisplayBackend::X11&&intersects)return reported;
    if(backend==LinuxDisplayBackend::Wayland&&observed==reported)return reported;
    return 0;
  }

  // Stable value representation of an actual QueryDisplayConfig path.
  // Raw ordering values follow DISPLAYCONFIG_SCANLINE_ORDERING (1=progressive,
  // 2/3=interlace). Comparisons retain the actual signal/identity metadata
  // so a topology change between reads cannot be mistaken for a valid sample.
  struct WindowsScanPath {
    std::uint64_t sourceAdapter{},targetAdapter{};
    std::uint32_t sourceId{},targetId{};
    bool active{},available{},physical{};
    std::uint32_t pathOrdering{};
    std::optional<std::uint32_t> targetOrdering;
    std::array<std::uint64_t,25> signature{};
    bool operator==(const WindowsScanPath&) const = default;
  };
  inline std::optional<css::MediaScan> windowsScanOrdering(std::uint32_t value) noexcept {
    if(value==1)return css::MediaScan::Progressive;
    if(value==2||value==3)return css::MediaScan::Interlace;
    return {};
  }
  inline std::optional<css::MediaScan> windowsScanConsensus(std::span<const WindowsScanPath> paths) noexcept {
    if(paths.empty())return {};
    std::optional<css::MediaScan> result;
    const auto& first=paths.front();
    for(std::size_t i=0;i<paths.size();++i) {
      const auto& p=paths[i];
      if(!p.active||!p.available||!p.physical||
         p.sourceAdapter!=first.sourceAdapter||p.sourceId!=first.sourceId)return {};
      // A duplicate target cannot independently verify another output.
      for(std::size_t j=0;j<i;++j)
        if(p.targetAdapter==paths[j].targetAdapter&&p.targetId==paths[j].targetId)return {};
      auto path=windowsScanOrdering(p.pathOrdering);
      if(p.pathOrdering&&!path)return {};
      auto observed=p.targetOrdering?windowsScanOrdering(*p.targetOrdering):path;
      if(!observed||(path&&*path!=*observed))return {};
      if(result&&*result!=*observed)return {};
      result=observed;
    }
    return result;
  }
  inline std::optional<css::MediaScan> stableWindowsScan(
      const std::optional<std::vector<WindowsScanPath>>& before,
      const std::optional<std::vector<WindowsScanPath>>& after) noexcept {
    if(!before||!after||*before!=*after)return {};
    return windowsScanConsensus(*before);
  }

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
#elif defined(__ANDROID__)
  css::MediaOutputCapabilities readAndroidOutputCapabilities(SDL_Window*,OutputIdentity) noexcept;
#elif defined(__APPLE__) && TARGET_OS_OSX
  OutputIdentity macOutputIdentity(SDL_Window*) noexcept;
  css::MediaOutputCapabilities readMacOutputCapabilities(SDL_Window*,OutputIdentity) noexcept;
#elif defined(__APPLE__) && TARGET_OS_IOS
  OutputIdentity uiKitOutputIdentity(SDL_Window*) noexcept;
  css::MediaOutputCapabilities readUIKitOutputCapabilities(SDL_Window*,OutputIdentity) noexcept;
#endif
  void refreshWindowOutput(WindowOutputSampler&,ui::Context&,SDL_Window*);
}
