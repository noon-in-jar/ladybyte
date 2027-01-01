#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "host_output.h"

#include <windows.h>
#include <cwchar>
#include <memory>

#if __has_include(<dxgi1_6.h>) && defined(LOAD_LIBRARY_SEARCH_SYSTEM32)
#include <dxgi1_6.h>
#define LB_HAS_DXGI_OUTPUT6 1
#endif

namespace ladybyte::application::detail {
  OutputIdentity windowsOutputIdentity(SDL_Window* window) noexcept {
    if(!window)return 0;
    const auto properties=SDL_GetWindowProperties(window);
    if(!properties)return 0;
    auto hwnd=static_cast<HWND>(SDL_GetPointerProperty(properties,SDL_PROP_WINDOW_WIN32_HWND_POINTER,nullptr));
    if(!hwnd||!IsWindow(hwnd))return 0;
    // Do not silently substitute the primary monitor for an offscreen
    // window. Windows selects the largest intersecting desktop monitor.
    return reinterpret_cast<OutputIdentity>(MonitorFromWindow(hwnd,MONITOR_DEFAULTTONULL));
  }

  namespace {
    bool monitorInfo(HMONITOR monitor,MONITORINFOEXW& info) noexcept {
      info={};
      info.cbSize=sizeof(info);
      return monitor&&GetMonitorInfoW(monitor,reinterpret_cast<MONITORINFO*>(&info))&&info.szDevice[0];
    }

    void readPalette(const MONITORINFOEXW& info,WindowsOutputFacts& facts) noexcept {
      // A DC for the exact display, not GetDC(nullptr) or a spanning window.
      auto dc=CreateDCW(L"DISPLAY",info.szDevice,nullptr,nullptr);
      if(!dc)return;
      if(GetDeviceCaps(dc,TECHNOLOGY)==DT_RASDISPLAY) {
        const auto raster=GetDeviceCaps(dc,RASTERCAPS);
        if(raster>0) {
          facts.paletteBased=(raster&RC_PALETTE)!=0;
          if(facts.paletteBased==true) {
            const auto entries=GetDeviceCaps(dc,SIZEPALETTE);
            if(entries>0)facts.paletteEntries=static_cast<std::uint32_t>(entries);
          }
        }
      }
      DeleteDC(dc);
    }

#if defined(LB_HAS_DXGI_OUTPUT6)
    template<class T> struct Release {void operator()(T* value) const noexcept {if(value)value->Release();}};
    template<class T> using ComPtr=std::unique_ptr<T,Release<T>>;
    struct Module {
      HMODULE handle=LoadLibraryExW(L"dxgi.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
      ~Module(){if(handle)FreeLibrary(handle);}
    };

    std::optional<std::uint32_t> wireDepth(HMONITOR monitor) noexcept {
      // DXGI is an optional system API. Retain no adapter/output objects
      // between periodic samples: a display configuration may change.
      Module dxgi;
      if(!dxgi.handle)return {};
      using CreateFactory=HRESULT (WINAPI*)(REFIID,void**);
      const auto create=reinterpret_cast<CreateFactory>(GetProcAddress(dxgi.handle,"CreateDXGIFactory1"));
      if(!create)return {};
      IDXGIFactory1* rawFactory=nullptr;
      const auto factoryResult=create(__uuidof(IDXGIFactory1),reinterpret_cast<void**>(&rawFactory));
      ComPtr<IDXGIFactory1> factory(rawFactory);
      if(FAILED(factoryResult)||!factory)return {};
      std::optional<std::uint32_t> depth;
      for(UINT a=0;;++a) {
        IDXGIAdapter1* rawAdapter=nullptr;
        const auto adapterResult=factory->EnumAdapters1(a,&rawAdapter);
        ComPtr<IDXGIAdapter1> adapter(rawAdapter);
        if(adapterResult==DXGI_ERROR_NOT_FOUND)break;
        if(FAILED(adapterResult)||!adapter)return {};
        for(UINT o=0;;++o) {
          IDXGIOutput* rawOutput=nullptr;
          const auto outputResult=adapter->EnumOutputs(o,&rawOutput);
          ComPtr<IDXGIOutput> output(rawOutput);
          if(outputResult==DXGI_ERROR_NOT_FOUND)break;
          if(FAILED(outputResult)||!output)return {};
          DXGI_OUTPUT_DESC desc{};
          if(FAILED(output->GetDesc(&desc)))return {};
          if(desc.Monitor!=monitor||!desc.AttachedToDesktop)continue;
          IDXGIOutput6* rawExtended=nullptr;
          const auto queried=output->QueryInterface(__uuidof(IDXGIOutput6),reinterpret_cast<void**>(&rawExtended));
          ComPtr<IDXGIOutput6> extended(rawExtended);
          if(FAILED(queried)||!extended)return {};
          DXGI_OUTPUT_DESC1 observed{};
          if(FAILED(extended->GetDesc1(&observed))||observed.Monitor!=monitor||
              !observed.AttachedToDesktop||!observed.BitsPerColor)return {};
          // GetDesc1 documents these two current display color spaces.
          // scRGB is an intermediary swap-chain space, not evidence of
          // an output's wire precision; custom/unknown is not inferred.
          if(observed.ColorSpace!=DXGI_COLOR_SPACE_RGB_FULL_G22_NONE_P709&&
              observed.ColorSpace!=DXGI_COLOR_SPACE_RGB_FULL_G2084_NONE_P2020)return {};
          const auto bits=static_cast<std::uint32_t>(observed.BitsPerColor);
          if(depth&&*depth!=bits)return {}; // disagreeing duplicate output
          depth=bits;
        }
      }
      if(!factory->IsCurrent())return {};
      return depth;
    }
#endif
  }

  css::MediaOutputCapabilities readWindowsOutputCapabilities(OutputIdentity identity) noexcept {
    auto monitor=reinterpret_cast<HMONITOR>(identity);
    MONITORINFOEXW before{},after{};
    if(!monitorInfo(monitor,before))return {};
    WindowsOutputFacts facts;
    readPalette(before,facts);
#if defined(LB_HAS_DXGI_OUTPUT6)
    facts.colorWireBits=wireDepth(monitor);
#endif
    // Reject a removed or reassigned monitor rather than applying a
    // stale sample to a window on a different physical display.
    if(!monitorInfo(monitor,after)||std::wcscmp(before.szDevice,after.szDevice)!=0||
        !EqualRect(&before.rcMonitor,&after.rcMonitor))return {};
    return withVisualOutput(facts.capabilities(),true);
  }
}
