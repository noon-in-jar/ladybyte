#pragma once

#include <ladybyte/css/media.h>
#include <cstdint>
#include <string_view>

namespace ladybyte::ui::portable_detail {
  // The UIKit host's interface capability, not the current viewport or
  // last input event. Mac-hosted iOS/Catalyst and unrecognized idioms
  // must not be inferred to have a touchscreen merely from their UI.
  enum class UIKitInputHost { Touch, Unclassified };

  inline css::MediaInputCapabilities uiKitInputCapabilities(
      UIKitInputHost host,bool connectedMouse) {
    css::MediaInputCapabilities result;
    if(host!=UIKitInputHost::Touch)return result;
    result.primaryPointer=css::MediaPointer::Coarse;
    result.primaryHover=false;
    result.anyCoarse=true;
    // GameController gives positive mouse evidence on iOS/iPadOS.
    // A missing mouse does not establish that no pen or other fine or
    // hovering device is available. Keep those facts independently unknown.
    if(connectedMouse) {
      result.anyFine=true;
      result.anyHover=true;
    }
    return result;
  }

  // The Apple HID property is transport metadata, not a device name or
  // identity. Unknown transports and explicit synthetic devices cannot
  // establish physical pointer evidence.
  inline bool macPhysicalHidTransport(std::string_view transport) {
    return transport=="USB"||transport=="Bluetooth"||transport=="Bluetooth Low Energy"||
      transport=="SPI"||transport=="I2C"||transport=="ADB";
  }

  struct MacHidDeviceFacts {
    bool physicalTransport{},synthetic{},usagePairsComplete{};
    bool mouse{},touchpad{},touchscreen{},otherDigitizer{};

    void observeUsage(std::uint16_t page,std::uint16_t usage) {
      // USB HID Usage Tables: Generic Desktop Mouse and Digitizer
      // Touch Screen/Touch Pad application collections.
      if(page==0x01&&usage==0x02)mouse=true;
      if(page==0x0d) {
        if(usage==0x04)touchscreen=true;
        else if(usage==0x05)touchpad=true;
        else otherDigitizer=true;
      }
    }
  };

  struct MacInputFacts {
    bool cursor{},directTouch{};

    void observe(const MacHidDeviceFacts& device) {
      if(!device.physicalTransport||device.synthetic)return;
      directTouch|=device.touchscreen;
      // A touchscreen or pen may also publish a mouse collection to
      // emulate clicks. Require complete usage-pair metadata and an
      // unambiguous mouse/indirect trackpad collection for fine hover.
      cursor|=device.usagePairsComplete&&(device.mouse||device.touchpad)&&
        !device.touchscreen&&!device.otherDigitizer;
    }

    css::MediaInputCapabilities capabilities() const {
      css::MediaInputCapabilities result;
      if(cursor) {
        result.primaryPointer=css::MediaPointer::Fine;
        result.primaryHover=true;
        result.anyFine=true;
        result.anyHover=true;
      }
      if(directTouch)result.anyCoarse=true;
      // An incomplete registry inventory cannot establish absence of
      // an ordinary cursor, pen, remote/Sidecar surface or touch device.
      // Touch alone therefore proves the union, not the primary.
      return result;
    }
  };
}
