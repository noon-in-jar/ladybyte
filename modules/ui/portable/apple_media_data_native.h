#pragma once
#include "apple_media_data.h"
#import <TargetConditionals.h>
#import <Foundation/Foundation.h>
#import <Network/Network.h>
#import <dispatch/dispatch.h>
#if TARGET_OS_OSX
#import <AppKit/AppKit.h>
#elif TARGET_OS_IOS
#import <UIKit/UIKit.h>
#endif
#include <functional>
#include <memory>
#include <utility>

namespace ladybyte::ui::portable_detail {
#if TARGET_OS_OSX || TARGET_OS_IOS
  // Main-thread lifecycle, serial path delivery and an atomic snapshot.
  // No endpoint, connection, reachability probe or network request.
  class AppleReducedDataObservation {
    struct Controller : std::enable_shared_from_this<Controller> {
      nw_path_monitor_t monitor=nil;
      std::shared_ptr<AppleDataPathSnapshot> snapshot;
      NSArray* tokens=nil;
      std::function<void()> changed;
      std::atomic<bool> alive{true};

      static bool foreground() noexcept {
#if TARGET_OS_OSX
        return NSApp&&NSApp.isActive&&!NSApp.isHidden;
#else
        return UIApplication.sharedApplication.applicationState==UIApplicationStateActive;
#endif
      }

      void notify() noexcept {
        try {
          // The callback may release the host. Keep the copied callable
          // alive independently of this controller.
          if(!alive.load())return;
          auto fn=changed;
          if(fn)fn();
        } catch(...) {}
      }

      void suspend(bool report) noexcept {
        if(snapshot)snapshot->cancel();
        snapshot.reset();
        auto previous=monitor;
        monitor=nil;
        if(@available(macOS 10.15,iOS 13.0,*)) {
          if(previous)nw_path_monitor_cancel(previous);
        }
        if(report)notify();
      }

      void resume() {
        if(!alive.load()||monitor||!foreground())return;
        if(@available(macOS 10.15,iOS 13.0,*)) {
          auto next=nw_path_monitor_create();
          if(!next)return;
          auto facts=std::make_shared<AppleDataPathSnapshot>();
          auto queue=dispatch_queue_create("org.ladybyte.default-path",DISPATCH_QUEUE_SERIAL);
          if(!queue)return;
          std::weak_ptr<Controller> weak=shared_from_this();
          std::weak_ptr<AppleDataPathSnapshot> weakFacts=facts;
          nw_path_monitor_set_queue(next,queue);
          nw_path_monitor_set_update_handler(next,^(nw_path_t path) {
            auto current=weakFacts.lock();
            if(!current)return;
            bool satisfied=false;
            std::optional<bool> constrained;
            if(@available(macOS 10.15,iOS 13.0,*)) {
              if(path&&nw_path_get_status(path)==nw_path_status_satisfied) {
                satisfied=true;
                constrained=nw_path_is_constrained(path);
              }
            }
            if(!current->observe(satisfied,constrained))return;
            dispatch_async(dispatch_get_main_queue(),^{
              auto owner=weak.lock();
              auto observed=weakFacts.lock();
              if(!owner||!owner->alive.load()||!observed||!observed->active()||
                 owner->snapshot!=observed||!Controller::foreground())return;
              owner->notify();
            });
          });
          snapshot=std::move(facts);
          monitor=next;
          nw_path_monitor_start(next);
        }
      }

      void install() {
        std::weak_ptr<Controller> weak=shared_from_this();
        auto center=NSNotificationCenter.defaultCenter;
        NSMutableArray* observers=[NSMutableArray array];
#if TARGET_OS_OSX
        NSArray* starts=@[NSApplicationDidBecomeActiveNotification,NSApplicationDidUnhideNotification];
        NSArray* stops=@[NSApplicationWillResignActiveNotification,NSApplicationDidHideNotification,
                          NSApplicationWillTerminateNotification];
#else
        NSArray* starts=@[UIApplicationDidBecomeActiveNotification];
        NSArray* stops=@[UIApplicationWillResignActiveNotification,UIApplicationDidEnterBackgroundNotification,
                          UIApplicationWillTerminateNotification];
#endif
        for(NSNotificationName name in starts)
          [observers addObject:[center addObserverForName:name object:nil queue:NSOperationQueue.mainQueue
            usingBlock:^(NSNotification*) {
              if(auto owner=weak.lock()) {
                try{owner->resume();}catch(...){}
              }
            }]];
        for(NSNotificationName name in stops)
          [observers addObject:[center addObserverForName:name object:nil queue:NSOperationQueue.mainQueue
            usingBlock:^(NSNotification*) {
              if(auto owner=weak.lock())owner->suspend(true);
            }]];
        tokens=observers;
        resume();
      }

      void stop() noexcept {
        changed={};
        for(id token in tokens)[NSNotificationCenter.defaultCenter removeObserver:token];
        tokens=nil;
        suspend(false);
      }
    };
    public:
      AppleReducedDataObservation()=default;
      AppleReducedDataObservation(const AppleReducedDataObservation&)=delete;
      AppleReducedDataObservation& operator=(const AppleReducedDataObservation&)=delete;
      ~AppleReducedDataObservation(){stop();}

      void start(std::function<void()> changed={}) noexcept {
        if(!NSThread.isMainThread||owner_)return;
        if(@available(macOS 10.15,iOS 13.0,*)) {
          try {
            owner_=std::make_shared<Controller>();
            owner_->changed=std::move(changed);
            owner_->install();
          } catch(...) {stop();}
        }
      }

      std::optional<bool> preference() const noexcept {
        if(!NSThread.isMainThread||!owner_||!Controller::foreground()||!owner_->snapshot)return {};
        return owner_->snapshot->preference();
      }

      void stop() noexcept {
        auto owner=std::move(owner_);
        if(!owner)return;
        owner->alive.store(false);
        if(NSThread.isMainThread)owner->stop();
        else dispatch_async(dispatch_get_main_queue(),^{owner->stop();});
      }
    private:
      std::shared_ptr<Controller> owner_;
  };
#endif
}
