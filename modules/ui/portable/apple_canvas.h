#pragma once
#include "bridge.h"
#include <ladybyte/ui/declarative.h>
#import <CoreGraphics/CoreGraphics.h>
#if defined(LB_UI_IOS)
#import <UIKit/UIKit.h>
#else
#import <AppKit/AppKit.h>
#endif
#include <algorithm>
#include <cmath>
#include <type_traits>
#import <dispatch/dispatch.h>

// Real CoreGraphics playback on a native view, using the same display-list
// value types as the SDL/Cairo recorder and the browser Canvas2D adapter.
namespace ladybyte::ui::portable_detail {
  namespace apple_canvas {
    using namespace graphics;
    inline CGRect rect(core::Rect<float> r) { return CGRectMake(r.x,r.y,r.width,r.height); }
    struct GraphicsState {
      CGContextRef ctx;
      explicit GraphicsState(CGContextRef context):ctx(context){CGContextSaveGState(ctx);}
      ~GraphicsState(){CGContextRestoreGState(ctx);}
      GraphicsState(const GraphicsState&)=delete;
      GraphicsState& operator=(const GraphicsState&)=delete;
    };
    inline void paint(CGContextRef ctx, const Paint& p) {
      GraphicsState saved(ctx);
      CGContextSetBlendMode(ctx,p.composite==Composite::Source?kCGBlendModeCopy:
        p.composite==Composite::Add?kCGBlendModePlusLighter:kCGBlendModeNormal);
      CGContextSetAlpha(ctx,std::clamp(p.opacity,0.f,1.f));
      if(p.style==PaintStyle::Stroke) {
        if(p.strokeWidth<=0){CGContextBeginPath(ctx);return;}
        CGContextSetLineWidth(ctx,p.strokeWidth);
        CGContextSetLineCap(ctx,p.cap==Cap::Round?kCGLineCapRound:p.cap==Cap::Square?kCGLineCapSquare:kCGLineCapButt);
        CGContextSetLineJoin(ctx,p.join==Join::Round?kCGLineJoinRound:p.join==Join::Bevel?kCGLineJoinBevel:kCGLineJoinMiter);
        std::vector<CGFloat> dash(p.dashes.begin(),p.dashes.end());
        CGContextSetLineDash(ctx,p.dashOffset,dash.data(),dash.size());
      }
      if(std::holds_alternative<std::monostate>(p.gradient)){
        auto c=p.color;
        if(p.style==PaintStyle::Fill){CGContextSetRGBFillColor(ctx,c.red/255.,c.green/255.,c.blue/255.,c.alpha/255.);CGContextFillPath(ctx);}
        else {CGContextSetRGBStrokeColor(ctx,c.red/255.,c.green/255.,c.blue/255.,c.alpha/255.);CGContextStrokePath(ctx);}
      } else {
        if(p.style==PaintStyle::Stroke)CGContextReplacePathWithStrokedPath(ctx);
        CGContextClip(ctx);
        auto draw=[&](const auto& g,auto render){
          if(g.stops.empty())return;
          auto stops=g.stops;
          std::stable_sort(stops.begin(),stops.end(),[](auto a,auto b){return a.offset<b.offset;});
          std::vector<CGFloat> components,positions;
          for(auto stop:stops){
            positions.push_back(std::clamp(stop.offset,0.,1.));
            const auto c=stop.color;components.insert(components.end(),{CGFloat(c.red/255.),CGFloat(c.green/255.),CGFloat(c.blue/255.),CGFloat(c.alpha/255.)});
          }
          if(stops.size()==1){positions={0,1};const auto c=components;components.insert(components.end(),c.begin(),c.end());}
          auto space=CGColorSpaceCreateDeviceRGB();
          auto gradient=CGGradientCreateWithColorComponents(space,components.data(),positions.data(),positions.size());
          if(gradient){render(gradient);CGGradientRelease(gradient);}
          CGColorSpaceRelease(space);
        };
        constexpr auto options=CGGradientDrawingOptions(kCGGradientDrawsBeforeStartLocation|kCGGradientDrawsAfterEndLocation);
        if(auto* g=std::get_if<LinearGradient>(&p.gradient))
          draw(*g,[&](auto gradient){CGContextDrawLinearGradient(ctx,gradient,CGPointMake(g->start.x,g->start.y),CGPointMake(g->end.x,g->end.y),options);});
        else if(auto* g=std::get_if<RadialGradient>(&p.gradient))
          draw(*g,[&](auto gradient){CGContextDrawRadialGradient(ctx,gradient,CGPointMake(g->center.x,g->center.y),0,CGPointMake(g->center.x,g->center.y),g->radius,options);});
      }
    }
    inline void image(CGContextRef ctx,const DrawImage& d) {
      const auto size=d.image->size();const auto pixels=d.image->pixels();
      // CoreGraphics may retain a provider past the immediate call. Its
      // release callback holds the shared immutable image backing.
      auto retained=new ImageResource(d.image);
      auto data=CGDataProviderCreateWithData(retained,pixels.data(),pixels.size_bytes(),
        [](void* info,const void*,size_t){delete static_cast<ImageResource*>(info);});
      if(!data){delete retained;return;}
      auto space=CGColorSpaceCreateDeviceRGB();
      if(!space){CGDataProviderRelease(data);return;}
      auto img=CGImageCreate(size.width,size.height,8,32,size_t(size.width)*4,space,
        CGBitmapInfo(kCGBitmapByteOrder32Host|kCGImageAlphaPremultipliedFirst),data,nullptr,false,kCGRenderingIntentDefault);
      if(img){
        auto crop=CGImageCreateWithImageInRect(img,CGRectMake(d.source.x,d.source.y,d.source.width,d.source.height));
        if(crop){
          CGContextSaveGState(ctx);
          CGContextSetAlpha(ctx,d.opacity);
          CGContextSetInterpolationQuality(ctx,d.filter==Filter::Nearest?kCGInterpolationNone:kCGInterpolationMedium);
          auto r=d.destination;
          CGContextTranslateCTM(ctx,r.x,r.y+r.height);CGContextScaleCTM(ctx,1,-1);
          CGContextDrawImage(ctx,CGRectMake(0,0,r.width,r.height),crop);
          CGContextRestoreGState(ctx);CGImageRelease(crop);
        }
        CGImageRelease(img);
      }
      CGColorSpaceRelease(space);CGDataProviderRelease(data);
    }
    inline void draw(CGContextRef ctx,const DisplayList& list,Size size) {
      if(!ctx)return;
      int depth=0;
      for(const auto& c:list.commands()){
        if(std::holds_alternative<Save>(c))++depth;
        else if(std::holds_alternative<Restore>(c)&&depth--<=0)throw std::invalid_argument("Unbalanced Canvas restore");
        else if(std::holds_alternative<DrawGlyphRun>(c))throw std::invalid_argument("Canvas shaped text playback requires the native SDL text engine");
      }
      if(depth)throw std::invalid_argument("Unbalanced Canvas save");
      GraphicsState saved(ctx);
      CGContextClipToRect(ctx,CGRectMake(0,0,size.width,size.height));
      struct Stack {
        CGContextRef ctx;int count{};
        ~Stack(){while(count>0){CGContextRestoreGState(ctx);--count;}}
      } stack{ctx};
      for(const auto& command:list.commands())std::visit([&](const auto& c){
        using T=std::decay_t<decltype(c)>;
        if constexpr(std::is_same_v<T,Save>){CGContextSaveGState(ctx);++stack.count;}
        else if constexpr(std::is_same_v<T,Restore>){CGContextRestoreGState(ctx);--stack.count;}
        else if constexpr(std::is_same_v<T,Translate>)CGContextTranslateCTM(ctx,c.offset.x,c.offset.y);
        else if constexpr(std::is_same_v<T,Transform>){auto& m=c.matrix;CGContextConcatCTM(ctx,CGAffineTransformMake(m[0][0],m[0][1],m[1][0],m[1][1],m[2][0],m[2][1]));}
        else if constexpr(std::is_same_v<T,ClipRect>)CGContextClipToRect(ctx,rect(c.rect));
        else if constexpr(std::is_same_v<T,DrawImage>)image(ctx,c);
        else if constexpr(std::is_same_v<T,DrawRect>){
          if(c.rect.width<=0||c.rect.height<=0)return;
          CGContextBeginPath(ctx);
          if(c.radius>0){auto r=std::min({c.radius,c.rect.width/2,c.rect.height/2});auto path=CGPathCreateWithRoundedRect(rect(c.rect),r,r,nullptr);CGContextAddPath(ctx,path);CGPathRelease(path);}
          else CGContextAddRect(ctx,rect(c.rect));
          paint(ctx,c.paint);
        } else if constexpr(std::is_same_v<T,DrawEllipse>){
          if(c.rect.width<=0||c.rect.height<=0)return;
          CGContextBeginPath(ctx);CGContextAddEllipseInRect(ctx,rect(c.rect));paint(ctx,c.paint);
        } else if constexpr(std::is_same_v<T,DrawPath>){
          CGContextBeginPath(ctx);
          for(auto s:c.path.segments)switch(s.verb){
            case Path::Verb::Move:CGContextMoveToPoint(ctx,s.end.x,s.end.y);break;
            case Path::Verb::Line:CGContextAddLineToPoint(ctx,s.end.x,s.end.y);break;
            case Path::Verb::Cubic:CGContextAddCurveToPoint(ctx,s.first.x,s.first.y,s.second.x,s.second.y,s.end.x,s.end.y);break;
            case Path::Verb::Close:CGContextClosePath(ctx);break;
          }
          paint(ctx,c.paint);
        }
      },command);
    }
    inline void reportError(std::string message) {
      // A host error resets native views. Defer it until drawing/layout or
      // the current responder event has unwound; never destroy a View record
      // from its own measurement callback.
      dispatch_async(dispatch_get_main_queue(),^{try {apply(0,"error",message);} catch (...) {}});
    }
    inline void invoke(int id,Action action,Vec2 origin,Vec2 local,std::uint32_t key=0,bool repeat=false,Modifiers flags={},Vec2 delta={}) {
      try { canvasInput(id,Input{action,origin+local,key,repeat,flags,delta},origin); declarative::update(); }
      catch(const std::exception& e){reportError(e.what());}
    }
    inline void render(int id,CGContextRef ctx,Size size,Vec2 origin) {
      try { auto list=canvasRecord(id,size,origin);draw(ctx,list,size); }
      catch(const std::exception& e){reportError(e.what());}
    }
    inline Size measure(int id,Size available){
      try{return canvasMeasure(id,available);}
      catch(const std::exception& e){reportError(e.what());return {};}
    }
  }
}

#if defined(LB_UI_IOS)
@interface LBCanvasView : UIView
@property(nonatomic) int canvasId;
@property(nonatomic,weak) UITouch* activeTouch;
@property(nonatomic) BOOL releasedPointer;
- (CGPoint)lbOrigin;
- (void)lbInvalidate;
- (void)lbLayout;
- (void)lbCapture;
- (void)lbRelease;
@end
@implementation LBCanvasView
- (BOOL)canBecomeFirstResponder {return ladybyte::ui::portable_detail::interactive(self.canvasId);}
- (BOOL)becomeFirstResponder {
  const BOOL was=self.isFirstResponder;const BOOL ok=[super becomeFirstResponder];
  if(ok&&!was){auto o=[self lbOrigin];ladybyte::ui::portable_detail::apple_canvas::invoke(self.canvasId,ladybyte::ui::Action::Focus,{float(o.x),float(o.y)},{});}
  return ok;
}
- (BOOL)resignFirstResponder {
  const BOOL was=self.isFirstResponder;const BOOL ok=[super resignFirstResponder];
  if(ok&&was){auto o=[self lbOrigin];ladybyte::ui::portable_detail::apple_canvas::invoke(self.canvasId,ladybyte::ui::Action::Blur,{float(o.x),float(o.y)},{});}
  return ok;
}
- (CGPoint)lbOrigin {return [self convertPoint:CGPointZero toView:nil];}
- (CGSize)sizeThatFits:(CGSize)available {
  auto s=ladybyte::ui::portable_detail::apple_canvas::measure(self.canvasId,{float(available.width),float(available.height)});
  return CGSizeMake(s.width,s.height);
}
- (CGSize)intrinsicContentSize {
  auto size=self.superview.bounds.size;
  return [self sizeThatFits:CGSizeMake(size.width>0?size.width:CGFLOAT_MAX,size.height>0?size.height:CGFLOAT_MAX)];
}
- (void)lbInvalidate {[self setNeedsDisplay];}
- (void)lbLayout {[self invalidateIntrinsicContentSize];[self setNeedsDisplay];}
- (void)lbCapture {self.releasedPointer=NO;}
- (void)lbRelease {self.releasedPointer=YES;}
- (void)drawRect:(CGRect)dirty {
  (void)dirty; auto b=self.bounds.size;auto o=[self lbOrigin];
  ladybyte::ui::portable_detail::apple_canvas::render(self.canvasId,UIGraphicsGetCurrentContext(),{float(b.width),float(b.height)},{float(o.x),float(o.y)});
}
- (void)lbSend:(ladybyte::ui::Action)action touch:(UITouch*)touch {
  auto p=[touch locationInView:self];auto o=[self lbOrigin];
  ladybyte::ui::portable_detail::apple_canvas::invoke(self.canvasId,action,{float(o.x),float(o.y)},{float(p.x),float(p.y)});
}
- (void)touchesBegan:(NSSet<UITouch*>*)touches withEvent:(UIEvent*)event {
  (void)event;if(self.activeTouch||!ladybyte::ui::portable_detail::interactive(self.canvasId))return;
  __attribute__((objc_precise_lifetime)) LBCanvasView* keepAlive=self;
  self.activeTouch=touches.anyObject;self.releasedPointer=NO;
  [self becomeFirstResponder];[self lbSend:ladybyte::ui::Action::Down touch:self.activeTouch];
}
- (void)touchesMoved:(NSSet<UITouch*>*)touches withEvent:(UIEvent*)event {
  (void)event;if(!self.releasedPointer&&self.activeTouch&&[touches containsObject:self.activeTouch])[self lbSend:ladybyte::ui::Action::Move touch:self.activeTouch];
}
- (void)touchesEnded:(NSSet<UITouch*>*)touches withEvent:(UIEvent*)event {
  (void)event;if(self.activeTouch&&[touches containsObject:self.activeTouch]){auto touch=self.activeTouch;self.activeTouch=nil;[self lbSend:ladybyte::ui::Action::Up touch:touch];}
}
- (void)touchesCancelled:(NSSet<UITouch*>*)touches withEvent:(UIEvent*)event {
  (void)event;if(self.activeTouch&&[touches containsObject:self.activeTouch]){auto touch=self.activeTouch;self.activeTouch=nil;[self lbSend:ladybyte::ui::Action::Cancel touch:touch];}
}
- (void)lbKey:(UIPress*)press action:(ladybyte::ui::Action)action {
  UIKey* key=press.key;if(!key)return;
  auto code=key.keyCode;NSString* chars=key.charactersIgnoringModifiers;
  uint32_t value=chars.length?[chars characterAtIndex:0]:0;
  if(code>=79&&code<=82)value=1073741824u+uint32_t(code);
  if(code==40)value=13;if(code==41)value=27;if(code==42)value=8;if(code==43)value=9;
  auto o=[self lbOrigin];auto f=key.modifierFlags;
  ladybyte::ui::portable_detail::apple_canvas::invoke(self.canvasId,action,{float(o.x),float(o.y)},{},value,false,
    {bool(f&UIKeyModifierControl),bool(f&UIKeyModifierShift),bool(f&UIKeyModifierAlternate),bool(f&UIKeyModifierCommand)});
}
- (void)pressesBegan:(NSSet<UIPress*>*)presses withEvent:(UIPressesEvent*)event {
  [super pressesBegan:presses withEvent:event];for(UIPress* press in presses)[self lbKey:press action:ladybyte::ui::Action::KeyDown];
}
- (void)pressesEnded:(NSSet<UIPress*>*)presses withEvent:(UIPressesEvent*)event {
  [super pressesEnded:presses withEvent:event];for(UIPress* press in presses)[self lbKey:press action:ladybyte::ui::Action::KeyUp];
}
@end
#else
@interface LBCanvasView : NSView
@property(nonatomic) int canvasId;
@property(nonatomic) BOOL heldPointer;
@property(nonatomic,strong) NSTrackingArea* lbTracking;
- (NSPoint)lbOrigin;
- (void)lbInvalidate;
- (void)lbLayout;
- (void)lbCapture;
- (void)lbRelease;
@end
@implementation LBCanvasView
- (BOOL)isFlipped {return YES;}
- (BOOL)acceptsFirstResponder {return ladybyte::ui::portable_detail::interactive(self.canvasId);}
- (BOOL)becomeFirstResponder {
  const BOOL ok=[super becomeFirstResponder];
  if(ok){auto o=[self lbOrigin];ladybyte::ui::portable_detail::apple_canvas::invoke(self.canvasId,ladybyte::ui::Action::Focus,{float(o.x),float(o.y)},{});}
  return ok;
}
- (BOOL)resignFirstResponder {
  const BOOL ok=[super resignFirstResponder];
  if(ok){auto o=[self lbOrigin];ladybyte::ui::portable_detail::apple_canvas::invoke(self.canvasId,ladybyte::ui::Action::Blur,{float(o.x),float(o.y)},{});}
  return ok;
}
- (NSPoint)lbOrigin {
  NSView* host=self.window.contentView;
  NSPoint p=[self convertPoint:NSZeroPoint toView:host];
  if(host&&!host.isFlipped)p.y=host.bounds.size.height-p.y;
  return p;
}
- (NSSize)intrinsicContentSize {
  auto size=self.superview.bounds.size;
  auto s=ladybyte::ui::portable_detail::apple_canvas::measure(self.canvasId,{float(size.width>0?size.width:CGFLOAT_MAX),float(size.height>0?size.height:CGFLOAT_MAX)});
  return NSMakeSize(s.width,s.height);
}
- (void)lbInvalidate {[self setNeedsDisplay:YES];}
- (void)lbLayout {[self invalidateIntrinsicContentSize];[self setNeedsDisplay:YES];}
- (void)lbCapture {self.heldPointer=YES;}
- (void)lbRelease {self.heldPointer=NO;}
- (void)drawRect:(NSRect)dirty {
  (void)dirty;auto size=self.bounds.size;auto origin=[self lbOrigin];
  ladybyte::ui::portable_detail::apple_canvas::render(self.canvasId,NSGraphicsContext.currentContext.CGContext,
    {float(size.width),float(size.height)},{float(origin.x),float(origin.y)});
}
- (void)updateTrackingAreas {
  [super updateTrackingAreas];
  if(self.lbTracking)[self removeTrackingArea:self.lbTracking];
  self.lbTracking=[[NSTrackingArea alloc]initWithRect:NSZeroRect options:NSTrackingMouseEnteredAndExited|NSTrackingMouseMoved|NSTrackingActiveInKeyWindow|NSTrackingInVisibleRect owner:self userInfo:nil];
  [self addTrackingArea:self.lbTracking];
}
- (void)lbSend:(ladybyte::ui::Action)action event:(NSEvent*)e key:(uint32_t)key {
  auto p=[self convertPoint:e.locationInWindow fromView:nil];auto o=[self lbOrigin];auto f=e.modifierFlags;
  ladybyte::ui::portable_detail::apple_canvas::invoke(self.canvasId,action,{float(o.x),float(o.y)},{float(p.x),float(p.y)},key,
    (action==ladybyte::ui::Action::KeyDown&&e.isARepeat),
    {bool(f&NSEventModifierFlagControl),bool(f&NSEventModifierFlagShift),bool(f&NSEventModifierFlagOption),bool(f&NSEventModifierFlagCommand)},
    action==ladybyte::ui::Action::Wheel?ladybyte::ui::Vec2{float(-e.scrollingDeltaX),float(-e.scrollingDeltaY)}:ladybyte::ui::Vec2{});
}
- (void)mouseDown:(NSEvent*)e {
  if(!ladybyte::ui::portable_detail::interactive(self.canvasId)){[super mouseDown:e];return;}
  __attribute__((objc_precise_lifetime)) LBCanvasView* keepAlive=self;
  self.heldPointer=YES;[self.window makeFirstResponder:self];[self lbSend:ladybyte::ui::Action::Down event:e key:0];
}
- (void)mouseDragged:(NSEvent*)e {if(self.heldPointer)[self lbSend:ladybyte::ui::Action::Move event:e key:0];}
- (void)mouseUp:(NSEvent*)e {self.heldPointer=NO;[self lbSend:ladybyte::ui::Action::Up event:e key:0];}
- (void)mouseMoved:(NSEvent*)e {[self lbSend:ladybyte::ui::Action::Move event:e key:0];}
- (void)mouseEntered:(NSEvent*)e {[self lbSend:ladybyte::ui::Action::Enter event:e key:0];}
- (void)mouseExited:(NSEvent*)e {[self lbSend:ladybyte::ui::Action::Leave event:e key:0];}
- (void)scrollWheel:(NSEvent*)e {[self lbSend:ladybyte::ui::Action::Wheel event:e key:0];[super scrollWheel:e];}
- (uint32_t)lbKey:(NSEvent*)e {
  auto c=e.charactersIgnoringModifiers;
  uint32_t key=c.length?[c characterAtIndex:0]:0;
  switch(key){case NSRightArrowFunctionKey:return 1073741903;case NSLeftArrowFunctionKey:return 1073741904;case NSDownArrowFunctionKey:return 1073741905;case NSUpArrowFunctionKey:return 1073741906;default:return key;}
}
- (void)keyDown:(NSEvent*)e {auto k=[self lbKey:e];if(k==9){[super keyDown:e];return;}[self lbSend:ladybyte::ui::Action::KeyDown event:e key:k];}
- (void)keyUp:(NSEvent*)e {[self lbSend:ladybyte::ui::Action::KeyUp event:e key:[self lbKey:e]];}
@end
#endif
