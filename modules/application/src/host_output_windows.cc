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
    if(!hwnd||!IsWindow(hwnd)||!IsWindowVisible(hwnd)||IsIconic(hwnd)||
        (SDL_GetWindowFlags(window)&(SDL_WINDOW_HIDDEN|SDL_WINDOW_MINIMIZED)))return 0;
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

    std::uint64_t adapterKey(LUID id) noexcept {
      return (std::uint64_t(std::uint32_t(id.HighPart))<<32)|id.LowPart;
    }
    bool sameAdapter(LUID a,LUID b) noexcept {
      return a.HighPart==b.HighPart&&a.LowPart==b.LowPart;
    }

    std::optional<std::vector<WindowsScanPath>> scanSnapshot(const MONITORINFOEXW& monitor) noexcept {
      try {
        if(GetSystemMetrics(SM_REMOTESESSION))return {};
        UINT32 flags=QDC_ONLY_ACTIVE_PATHS;
#ifdef QDC_VIRTUAL_MODE_AWARE
        flags|=QDC_VIRTUAL_MODE_AWARE;
#endif
        // The buffer can become too small while the user changes displays.
        // Retry a bounded number of times; never use a partial path table.
        for(int attempt=0;attempt<4;++attempt) {
          UINT32 pathCount=0,modeCount=0;
          auto status=GetDisplayConfigBufferSizes(flags,&pathCount,&modeCount);
#ifdef QDC_VIRTUAL_MODE_AWARE
          if(status==ERROR_INVALID_PARAMETER&&(flags&QDC_VIRTUAL_MODE_AWARE)){
            flags=QDC_ONLY_ACTIVE_PATHS;continue;
          }
#endif
          if(status!=ERROR_SUCCESS||!pathCount||!modeCount||pathCount>1024||modeCount>4096)return {};
          std::vector<DISPLAYCONFIG_PATH_INFO> paths(pathCount);
          std::vector<DISPLAYCONFIG_MODE_INFO> modes(modeCount);
          status=QueryDisplayConfig(flags,&pathCount,paths.data(),&modeCount,modes.data(),nullptr);
#ifdef QDC_VIRTUAL_MODE_AWARE
          if(status==ERROR_INVALID_PARAMETER&&(flags&QDC_VIRTUAL_MODE_AWARE)){
            flags=QDC_ONLY_ACTIVE_PATHS;continue;
          }
#endif
          if(status==ERROR_INSUFFICIENT_BUFFER)continue;
          if(status!=ERROR_SUCCESS||pathCount>paths.size()||modeCount>modes.size())return {};
          std::vector<WindowsScanPath> result;
          for(UINT32 index=0;index<pathCount;++index) {
            const auto& entry=paths[index];
            const auto& src=entry.sourceInfo;const auto& dst=entry.targetInfo;
            DISPLAYCONFIG_SOURCE_DEVICE_NAME name{};
            name.header.type=DISPLAYCONFIG_DEVICE_INFO_GET_SOURCE_NAME;
            name.header.size=sizeof(name);name.header.adapterId=src.adapterId;name.header.id=src.id;
            // If any source lookup fails, the table cannot establish that
            // every active clone of this GDI monitor was considered.
            if(DisplayConfigGetDeviceInfo(&name.header)!=ERROR_SUCCESS||!name.viewGdiDeviceName[0])return {};
            if(std::wcscmp(name.viewGdiDeviceName,monitor.szDevice)!=0)continue;
            WindowsScanPath path;
            path.sourceAdapter=adapterKey(src.adapterId);path.targetAdapter=adapterKey(dst.adapterId);
            path.sourceId=src.id;path.targetId=dst.id;
            path.active=(entry.flags&DISPLAYCONFIG_PATH_ACTIVE)&&(src.statusFlags&DISPLAYCONFIG_SOURCE_IN_USE)&&
              (dst.statusFlags&DISPLAYCONFIG_TARGET_IN_USE);
            path.available=dst.targetAvailable!=FALSE;
            // Reject forced availability and virtual/indirect/wireless
            // sinks, whose active mode need not be a physical display.
            constexpr UINT32 forced=DISPLAYCONFIG_TARGET_FORCED_AVAILABILITY_BOOT|
              DISPLAYCONFIG_TARGET_FORCED_AVAILABILITY_PATH|DISPLAYCONFIG_TARGET_FORCED_AVAILABILITY_SYSTEM;
            const auto technology=static_cast<UINT32>(dst.outputTechnology);
            path.physical=!(dst.statusFlags&forced)&&technology!=0xffffffffu&&
              technology!=15u&&technology!=16u&&technology!=17u; // Miracast/indirect wired/virtual
            path.pathOrdering=static_cast<UINT32>(dst.scanLineOrdering);
            path.signature={entry.flags,src.statusFlags,dst.statusFlags,technology,
              static_cast<UINT32>(dst.rotation),static_cast<UINT32>(dst.scaling),dst.refreshRate.Numerator,
              dst.refreshRate.Denominator};
            UINT32 modeIndex=dst.modeInfoIdx,invalid=DISPLAYCONFIG_PATH_MODE_IDX_INVALID;
            UINT32 sourceIndex=src.modeInfoIdx,sourceInvalid=DISPLAYCONFIG_PATH_MODE_IDX_INVALID;
            if(entry.flags&0x00000008u) { // DISPLAYCONFIG_PATH_SUPPORT_VIRTUAL_MODE
#if defined(QDC_VIRTUAL_MODE_AWARE) && defined(DISPLAYCONFIG_PATH_SUPPORT_VIRTUAL_MODE)
              if(!(flags&QDC_VIRTUAL_MODE_AWARE))return {};
              modeIndex=dst.targetModeInfoIdx;invalid=DISPLAYCONFIG_PATH_TARGET_MODE_IDX_INVALID;
              sourceIndex=src.sourceModeInfoIdx;sourceInvalid=DISPLAYCONFIG_PATH_SOURCE_MODE_IDX_INVALID;
              path.signature[24]=src.cloneGroupId;
#else
              // A legacy SDK cannot safely decode the virtual union.
              return {};
#endif
            }
            if(sourceIndex!=sourceInvalid) {
              if(sourceIndex>=modeCount)return {};
              const auto& mode=modes[sourceIndex];
              if(mode.infoType!=DISPLAYCONFIG_MODE_INFO_TYPE_SOURCE||mode.id!=src.id||
                  !sameAdapter(mode.adapterId,src.adapterId))return {};
              const auto& source=mode.sourceMode;
              if(!source.width||!source.height)return {};
              path.signature[18]=source.width;path.signature[19]=source.height;
              path.signature[20]=static_cast<std::uint32_t>(source.position.x);
              path.signature[21]=static_cast<std::uint32_t>(source.position.y);
              path.signature[22]=static_cast<std::uint32_t>(source.pixelFormat);
              path.signature[23]=1; // source mode present
            }
            if(modeIndex!=invalid) {
              if(modeIndex>=modeCount)return {};
              const auto& mode=modes[modeIndex];
              if(mode.infoType!=DISPLAYCONFIG_MODE_INFO_TYPE_TARGET||mode.id!=dst.id||
                  !sameAdapter(mode.adapterId,dst.adapterId))return {};
              const auto& signal=mode.targetMode.targetVideoSignalInfo;
              if(!signal.activeSize.cx||!signal.activeSize.cy)return {};
              path.targetOrdering=static_cast<UINT32>(signal.scanLineOrdering);
              path.signature[8]=signal.pixelRate;
              path.signature[9]=signal.hSyncFreq.Numerator;path.signature[10]=signal.hSyncFreq.Denominator;
              path.signature[11]=signal.vSyncFreq.Numerator;path.signature[12]=signal.vSyncFreq.Denominator;
              path.signature[13]=signal.activeSize.cx;path.signature[14]=signal.activeSize.cy;
              path.signature[15]=signal.totalSize.cx;path.signature[16]=signal.totalSize.cy;
              path.signature[17]=1; // target mode present
            }
            result.push_back(path);
          }
          return result;
        }
      } catch(...) { /* Out of memory or a failed snapshot: stay unknown. */ }
      return {};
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
    const auto scanBefore=scanSnapshot(before);
    WindowsOutputFacts facts;
    readPalette(before,facts);
#if defined(LB_HAS_DXGI_OUTPUT6)
    facts.colorWireBits=wireDepth(monitor);
#endif
    // Reject a removed or reassigned monitor rather than applying a
    // stale sample to a window on a different physical display.
    if(!monitorInfo(monitor,after)||std::wcscmp(before.szDevice,after.szDevice)!=0||
        !EqualRect(&before.rcMonitor,&after.rcMonitor))return {};
    const auto scanAfter=scanSnapshot(after);
    MONITORINFOEXW final{};
    if(!monitorInfo(monitor,final)||std::wcscmp(before.szDevice,final.szDevice)!=0||
        !EqualRect(&before.rcMonitor,&final.rcMonitor))return {};
    auto result=withVisualOutput(facts.capabilities(),true);
    result.scan=stableWindowsScan(scanBefore,scanAfter);
    return result;
  }
}
