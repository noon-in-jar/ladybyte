#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "host_media.h"
#include "host_forced_palette.h"

#include <windows.h>
#include <vector>

// The optional C++/WinRT projection is supplied by the Windows SDK, not
// a bundled dependency. Older SDKs and non-MSVC toolchains keep this fact
// unknown instead of guessing from undocumented registry settings.
#if defined(_MSC_VER) && __has_include(<winrt/Windows.UI.ViewManagement.h>)
#include <roapi.h>
#include <winrt/Windows.UI.ViewManagement.h>
#define LB_HAS_WINRT_UI_SETTINGS 1
#endif

namespace ladybyte::application::detail {
  std::optional<bool> readNativeReducedMotion() noexcept {
    BOOL enabled = FALSE;
    // The Windows client-area animation parameter is the accessibility
    // preference. Failure is unknown, not "reduce" or "no preference".
    if (!SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &enabled, 0))
      return {};
    return enabled == FALSE;
  }
  css::MediaInputCapabilities readNativeInputCapabilities() noexcept {
    WindowsDeviceFacts facts;
    facts.remoteSession=GetSystemMetrics(SM_REMOTESESSION)!=0;
    facts.mouseMetricAbsent=GetSystemMetrics(SM_MOUSEPRESENT)==0;
    // Query the current Raw Input inventory rather than trusting a
    // permanently-present virtual mouse port or a stale SDL device list.
    try {
      UINT count=0;
      if (GetRawInputDeviceList(nullptr,&count,sizeof(RAWINPUTDEVICELIST))!=UINT(-1)) {
        if (count==0) facts.rawMouse=false;
        else {
          std::vector<RAWINPUTDEVICELIST> devices(count);
          const auto received=GetRawInputDeviceList(devices.data(),&count,sizeof(RAWINPUTDEVICELIST));
          if (received!=UINT(-1) && received<=devices.size()) {
            facts.rawMouse=false;
            for (UINT i=0;i<received;++i) {
              if (devices[i].dwType==RIM_TYPEMOUSE && devices[i].hDevice) {
                facts.rawMouse=true; break;
              }
            }
          }
        }
      }
    } catch (...) {} // allocation or classification failure is unknown

    // The pointer inventory covers touch and pen digitizers separately
    // from Raw Input mice. Touchpads may be omitted on older Windows or
    // when the thread has not opted into touchpad-specific input routing.
    // Do not change input routing just to classify CSS media queries.
#if defined(_WIN32_WINNT) && _WIN32_WINNT >= 0x0602
    try {
      UINT32 count=0;
      if (GetPointerDevices(&count,nullptr)) {
        if (count==0) {facts.touch=false;facts.pen=false;}
        else {
          std::vector<POINTER_DEVICE_INFO> devices(count);
          if (GetPointerDevices(&count,devices.data()) && count<=devices.size()) {
            facts.touch=false;facts.pen=false;
            for (UINT32 i=0;i<count;++i) {
              const auto& device=devices[i];
              // Win32 documents a zero displayOrientation for injected
              // touch, which is not an attached physical touchscreen.
              if (!device.device || (device.pointerDeviceType==POINTER_DEVICE_TYPE_TOUCH &&
                                     device.displayOrientation==0)) continue;
              switch (device.pointerDeviceType) {
                case POINTER_DEVICE_TYPE_TOUCH: facts.touch=true;break;
                case POINTER_DEVICE_TYPE_INTEGRATED_PEN:
                case POINTER_DEVICE_TYPE_EXTERNAL_PEN: facts.pen=true;break;
#if _WIN32_WINNT >= 0x0603
                case POINTER_DEVICE_TYPE_TOUCH_PAD: facts.precisionTouchpad=true;break;
#endif
                default: if(facts.pen!=true)facts.pen.reset();break;
              }
            }
          }
        }
      }
    } catch (...) {}
#endif
    // SM_DIGITIZER is useful on older/partially enumerated hosts too. A
    // zero result (service unavailable) is not evidence that touch is absent.
    const auto digitizer=GetSystemMetrics(SM_DIGITIZER);
    if ((digitizer & NID_READY)!=0) {
      if ((digitizer & (NID_INTEGRATED_TOUCH|NID_EXTERNAL_TOUCH))!=0) facts.touch=true;
      if ((digitizer & (NID_INTEGRATED_PEN|NID_EXTERNAL_PEN))!=0) facts.pen=true;
    }
    return facts.capabilities();
  }
  namespace {
    std::optional<bool> readContrastTheme() noexcept {
      HIGHCONTRASTW settings{};
      settings.cbSize=sizeof(settings);
      if(!SystemParametersInfoW(SPI_GETHIGHCONTRAST,settings.cbSize,&settings,0))return {};
      return (settings.dwFlags & HCF_HIGHCONTRASTON)!=0;
    }
    WindowsContrastColors readContrastColors() noexcept {
      WindowsContrastColors colors;
      using C=WindowsContrastColor;
      const auto read=[&](C role,int index) {
        // These are supported, documented Win32 indices. RGB 0 is valid
        // black, not a failure code. COLORREF has no alpha channel.
        const auto color=GetSysColor(index);
        colors[static_cast<std::size_t>(role)]=ui::Color{
          GetRValue(color),GetGValue(color),GetBValue(color),255};
      };
      read(C::Window,COLOR_WINDOW);
      read(C::WindowText,COLOR_WINDOWTEXT);
      read(C::ButtonFace,COLOR_BTNFACE);
      read(C::ButtonText,COLOR_BTNTEXT);
      read(C::GrayText,COLOR_GRAYTEXT);
      read(C::Highlight,COLOR_HIGHLIGHT);
      read(C::HighlightText,COLOR_HIGHLIGHTTEXT);
      read(C::Hotlight,COLOR_HOTLIGHT);
      return colors;
    }
  }

  HostForcedPalette readWindowsForcedPalette() noexcept {
    return sampleWindowsForcedPalette(readContrastTheme,readContrastColors);
  }

  css::MediaAccessibilityPreferences readNativeAccessibilityPreferences() noexcept {
    const auto highContrast=readContrastTheme();
    std::optional<bool> advancedEffects;
#if defined(LB_HAS_WINRT_UI_SETTINGS)
    auto initialized=RoInitialize(RO_INIT_SINGLETHREADED);
    if (initialized==RPC_E_CHANGED_MODE) initialized=RoInitialize(RO_INIT_MULTITHREADED);
    if (SUCCEEDED(initialized)) {
      struct Apartment { ~Apartment() { RoUninitialize(); } } apartment;
      try {
        // Windows 10 1703+: this public property reads the system's
        // Transparency effects setting. Unsupported interfaces throw.
        advancedEffects=winrt::Windows::UI::ViewManagement::UISettings().AdvancedEffectsEnabled();
      } catch (...) {}
    }
#endif
    // High contrast alone is not evidence that Ladybyte enforces a palette.
    return windowsAccessibilityPreferences(highContrast,advancedEffects);
  }
  void resetNativeHostMedia() noexcept {}
}
