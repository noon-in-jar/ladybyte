#pragma once
#import <AppKit/AppKit.h>
#include <cstdlib>

static NSColor* LBStartupColor(NSString* value,NSColor* fallback) {
  if(value.length!=7||![value hasPrefix:@"#"])return fallback;
  const auto rgb=std::strtoul(value.UTF8String+1,nullptr,16);
  return [NSColor colorWithSRGBRed:((rgb>>16)&255)/255.0 green:((rgb>>8)&255)/255.0
                        blue:(rgb&255)/255.0 alpha:1];
}

@interface LBStartupPanel : NSPanel
- (instancetype)initWithSettings:(NSDictionary*)settings name:(NSString*)name;
- (instancetype)initWithSettings:(NSDictionary*)settings name:(NSString*)name logo:(NSImage*)logo;
- (void)report:(double)value known:(BOOL)known message:(NSString*)message;
@end

@implementation LBStartupPanel {
  NSProgressIndicator* _progress;
  NSTextField* _message;
}
- (instancetype)initWithSettings:(NSDictionary*)settings name:(NSString*)name {
  NSString* path=[NSBundle.mainBundle pathForResource:@"LadybyteSplash" ofType:@"png"];
  NSImage* logo=path?[[NSImage alloc] initWithContentsOfFile:path]:nil;
  return [self initWithSettings:settings name:name logo:logo];
}
- (instancetype)initWithSettings:(NSDictionary*)settings name:(NSString*)name logo:(NSImage*)logo {
  self=[super initWithContentRect:NSMakeRect(0,0,440,300)
      styleMask:NSWindowStyleMaskBorderless backing:NSBackingStoreBuffered defer:NO];
  if(!self)return nil;
  self.releasedWhenClosed=NO;
  self.floatingPanel=YES;
  self.hidesOnDeactivate=NO;
  self.title=name;
  self.backgroundColor=LBStartupColor(settings[@"Background"],NSColor.windowBackgroundColor);
  NSColor* ink=LBStartupColor(settings[@"Foreground"],NSColor.labelColor);
  NSStackView* stack=[[NSStackView alloc] init];
  stack.orientation=NSUserInterfaceLayoutOrientationVertical;
  stack.alignment=NSLayoutAttributeCenterX;
  stack.spacing=16;
  stack.translatesAutoresizingMaskIntoConstraints=NO;
  if(logo) {
    NSImageView* image=[[NSImageView alloc] init];
    image.image=logo;
    image.imageScaling=NSImageScaleProportionallyUpOrDown;
    [stack addArrangedSubview:image];
    [NSLayoutConstraint activateConstraints:@[[image.widthAnchor constraintEqualToConstant:160],
      [image.heightAnchor constraintEqualToConstant:160]]];
  }
  if([settings[@"Progress"] boolValue]) {
    _progress=[[NSProgressIndicator alloc] init];
    _progress.style=NSProgressIndicatorStyleBar;
    _progress.indeterminate=YES;
    _progress.minValue=0;
    _progress.maxValue=1;
    [_progress startAnimation:nil];
    [stack addArrangedSubview:_progress];
    [_progress.widthAnchor constraintEqualToConstant:240].active=YES;
  }
  _message=[NSTextField labelWithString:@"Loading…"];
  _message.textColor=ink;
  _message.alignment=NSTextAlignmentCenter;
  [stack addArrangedSubview:_message];
  NSView* host=self.contentView;
  [host addSubview:stack];
  [NSLayoutConstraint activateConstraints:@[[stack.centerXAnchor constraintEqualToAnchor:host.centerXAnchor],
    [stack.centerYAnchor constraintEqualToAnchor:host.centerYAnchor],
    [stack.leadingAnchor constraintGreaterThanOrEqualToAnchor:host.leadingAnchor constant:24],
    [stack.trailingAnchor constraintLessThanOrEqualToAnchor:host.trailingAnchor constant:-24]]];
  [self center];
  return self;
}
- (void)report:(double)value known:(BOOL)known message:(NSString*)message {
  if(message.length)_message.stringValue=message;
  if(known) {
    [_progress stopAnimation:nil];_progress.indeterminate=NO;_progress.doubleValue=value;
  } else {
    _progress.indeterminate=YES;[_progress startAnimation:nil];
  }
  [self.contentView layoutSubtreeIfNeeded];
  [self displayIfNeeded];
}
@end

