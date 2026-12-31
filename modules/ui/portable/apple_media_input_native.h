#pragma once

#include "apple_media_input.h"
#import <TargetConditionals.h>

#if TARGET_OS_IPHONE
#import <UIKit/UIKit.h>
#import <GameController/GameController.h>

namespace ladybyte::ui::portable_detail {
  inline css::MediaInputCapabilities readUIKitInputCapabilities(bool indirectPointerEnabled=true) {
    // All callers sample on the native UI/SDL main thread.
    if(!NSThread.isMainThread)return {};
#if TARGET_OS_MACCATALYST
    return {};
#else
    // iOS apps can run on a Mac with phone/pad idiom. Do not invent a
    // touch device or classify a possibly emulated Mac mouse as physical.
    if(@available(iOS 14.0,*)) {
      if([NSProcessInfo.processInfo isiOSAppOnMac])return {};
    }
    const auto idiom=UIDevice.currentDevice.userInterfaceIdiom;
    if(idiom!=UIUserInterfaceIdiomPhone&&idiom!=UIUserInterfaceIdiomPad)
      return {};
    bool mouse=false;
    if(@available(iOS 14.0,*)) {
      if(indirectPointerEnabled)mouse=[GCMouse mice].count!=0;
    }
    return uiKitInputCapabilities(UIKitInputHost::Touch,mouse);
#endif
  }
}
#else
#import <AppKit/AppKit.h>
#import <IOKit/IOKitLib.h>
#import <IOKit/hid/IOHIDKeys.h>
#include <functional>
#include <utility>

namespace ladybyte::ui::portable_detail {
  namespace mac_input {
    struct RegistryObject {
      io_object_t object=IO_OBJECT_NULL;
      explicit RegistryObject(io_object_t value=IO_OBJECT_NULL):object(value){}
      ~RegistryObject(){if(object)IOObjectRelease(object);}
      RegistryObject(const RegistryObject&)=delete;
      RegistryObject& operator=(const RegistryObject&)=delete;
    };

    inline id property(io_service_t device,CFStringRef key) {
      // Read only the chosen public metadata property. No device interface,
      // input-report subscription, opening, or identity/serial data.
      return CFBridgingRelease(IORegistryEntryCreateCFProperty(
        device,key,kCFAllocatorDefault,0));
    }
    inline std::optional<std::uint16_t> usageNumber(id value) {
      if(![value isKindOfClass:NSNumber.class])return {};
      const auto number=[(NSNumber*)value longLongValue];
      if(number<0||number>0xffff||[(NSNumber*)value doubleValue]!=double(number))return {};
      return static_cast<std::uint16_t>(number);
    }

    inline MacHidDeviceFacts describe(io_service_t device) {
      MacHidDeviceFacts result;
      id transport=property(device,CFSTR(kIOHIDTransportKey));
      if([transport isKindOfClass:NSString.class]) {
        const auto* name=[(NSString*)transport UTF8String];
        result.physicalTransport=name&&macPhysicalHidTransport(name);
      }
      if(!result.physicalTransport)return result;
      // Apple publicly documents this property name and the equivalent
      // kIOHIDGCSyntheticDeviceKey macro in GameController. Query its
      // value so ordinary devices without the macOS 14+ key still work.
      id synthetic=property(device,CFSTR("GCSyntheticDevice"));
      if(synthetic&&(![synthetic isKindOfClass:NSNumber.class]||
                     [(NSNumber*)synthetic boolValue])) {
        result.synthetic=true;return result;
      }
      id pairsValue=property(device,CFSTR(kIOHIDDeviceUsagePairsKey));
      if([pairsValue isKindOfClass:NSArray.class]) {
        NSArray* pairs=(NSArray*)pairsValue;
        result.usagePairsComplete=pairs.count!=0;
        for(id value in pairs) {
          if(![value isKindOfClass:NSDictionary.class]) {
            result.usagePairsComplete=false;continue;
          }
          NSDictionary* pair=(NSDictionary*)value;
          auto page=usageNumber(pair[(__bridge NSString*)CFSTR(kIOHIDDeviceUsagePageKey)]);
          auto usage=usageNumber(pair[(__bridge NSString*)CFSTR(kIOHIDDeviceUsageKey)]);
          if(!page||!usage){result.usagePairsComplete=false;continue;}
          result.observeUsage(*page,*usage);
        }
      }
      if(!result.usagePairsComplete) {
        // Primary usage is not a complete list of behaviors. A positive
        // direct-touch collection still counts, but cannot prove a mouse
        // collection is free of a touchscreen/pen emulation alias.
        auto page=usageNumber(property(device,CFSTR(kIOHIDPrimaryUsagePageKey)));
        auto usage=usageNumber(property(device,CFSTR(kIOHIDPrimaryUsageKey)));
        if(page&&usage)result.observeUsage(*page,*usage);
      }
      return result;
    }
    inline CFMutableDictionaryRef matching() {
      return IOServiceMatching(kIOHIDDeviceKey);
    }
    inline void drain(io_iterator_t iterator) {
      while(auto object=IOIteratorNext(iterator))IOObjectRelease(object);
    }
  }

  inline css::MediaInputCapabilities readMacInputCapabilities() {
    if(!NSThread.isMainThread)return {};
    @autoreleasepool {
      auto dictionary=mac_input::matching();
      if(!dictionary)return {};
      io_iterator_t iterator=IO_OBJECT_NULL;
      // The matching dictionary is consumed by IOKit. Use the default
      // I/O registry port; do not open HID devices or the input stream.
      const auto status=IOServiceGetMatchingServices(MACH_PORT_NULL,dictionary,&iterator);
      mac_input::RegistryObject guard(iterator);
      if(status!=KERN_SUCCESS||!iterator)return {};
      MacInputFacts facts;
      while(auto device=IOIteratorNext(iterator)) {
        mac_input::RegistryObject release(device);
        facts.observe(mac_input::describe(device));
      }
      return facts.capabilities();
    }
  }

  // Observe only IOKit service arrival/removal metadata on the main run
  // loop. No input event monitoring, device open, or new polling timer.
  class MacInputObservation {
    public:
      MacInputObservation()=default;
      MacInputObservation(const MacInputObservation&)=delete;
      MacInputObservation& operator=(const MacInputObservation&)=delete;
      ~MacInputObservation(){stop();}

      bool start(std::function<void()> changed) {
        stop();
        if(!NSThread.isMainThread)return false;
        changed_=std::move(changed);
        port_=IONotificationPortCreate(MACH_PORT_NULL);
        if(!port_){stop();return false;}
        if(!registerNotification(kIOFirstMatchNotification,added_)||
           !registerNotification(kIOTerminatedNotification,removed_)) {
          stop();return false;
        }
        source_=IONotificationPortGetRunLoopSource(port_);
        if(!source_){stop();return false;}
        CFRunLoopAddSource(CFRunLoopGetMain(),source_,kCFRunLoopCommonModes);
        return true;
      }

      void stop() noexcept {
        changed_={};
        if(source_)CFRunLoopRemoveSource(CFRunLoopGetMain(),source_,kCFRunLoopCommonModes);
        source_=nullptr;
        if(added_)IOObjectRelease(added_);
        if(removed_)IOObjectRelease(removed_);
        added_=removed_=IO_OBJECT_NULL;
        if(port_)IONotificationPortDestroy(port_);
        port_=nullptr;
      }

    private:
      IONotificationPortRef port_=nullptr;
      CFRunLoopSourceRef source_=nullptr; // borrowed from the port
      io_iterator_t added_=IO_OBJECT_NULL,removed_=IO_OBJECT_NULL;
      std::function<void()> changed_;

      bool registerNotification(const char* type,io_iterator_t& iterator) {
        auto dictionary=mac_input::matching();
        if(!dictionary)return false;
        if(IOServiceAddMatchingNotification(port_,type,dictionary,&notify,this,&iterator)!=KERN_SUCCESS)
          return false;
        if(!iterator)return false;
        mac_input::drain(iterator); // arm the notification; initial state sampled separately
        return true;
      }
      static void notify(void* context,io_iterator_t iterator) {
        mac_input::drain(iterator); // rearm before refreshing the host
        auto* self=static_cast<MacInputObservation*>(context);
        try {
          // A refresh can release the host/observer. Copy the callable
          // and don't access self after invoking user-side style work.
          auto changed=self->changed_;
          if(changed)changed();
        } catch(...) {}
      }
  };
}
#endif
