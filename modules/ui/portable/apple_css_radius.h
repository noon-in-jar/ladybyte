#pragma once
#import <QuartzCore/QuartzCore.h>
#include <ladybyte/ui/detail/css_values.h>
#include <algorithm>

namespace ladybyte::ui::portable_detail {
  // Shape layers are only installed for explicitly authored nonuniform or
  // elliptical corners. Unstyled native controls keep their system material.
  inline CAShapeLayer* cssCornerLayer(CALayer* layer) {
    for(CALayer* child in layer.sublayers)
      if([child.name isEqualToString:@"ladybyte.css.corners"] &&
          [child isKindOfClass:CAShapeLayer.class]) return (CAShapeLayer*)child;
    auto* shape=[CAShapeLayer layer];
    shape.name=@"ladybyte.css.corners";
    [layer insertSublayer:shape atIndex:0];
    return shape;
  }
  inline void clearCssCornerLayer(CALayer* layer) {
    for(CALayer* child in [layer.sublayers copy])
      if([child.name isEqualToString:@"ladybyte.css.corners"]) [child removeFromSuperlayer];
  }
  inline CGMutablePathRef cssCornerPath(CGRect bounds,detail::CornerRadii radii) {
    auto x=CGRectGetMinX(bounds),y=CGRectGetMinY(bounds);
    auto right=CGRectGetMaxX(bounds),bottom=CGRectGetMaxY(bounds);
    auto [tl,tr,br,bl]=radii;
    constexpr CGFloat k=.5522847498307936;
    auto* p=CGPathCreateMutable();
    CGPathMoveToPoint(p,nullptr,x+tl.x,y);
    CGPathAddLineToPoint(p,nullptr,right-tr.x,y);
    CGPathAddCurveToPoint(p,nullptr,right-tr.x+k*tr.x,y,right,y+tr.y-k*tr.y,right,y+tr.y);
    CGPathAddLineToPoint(p,nullptr,right,bottom-br.y);
    CGPathAddCurveToPoint(p,nullptr,right,bottom-br.y+k*br.y,right-br.x+k*br.x,bottom,right-br.x,bottom);
    CGPathAddLineToPoint(p,nullptr,x+bl.x,bottom);
    CGPathAddCurveToPoint(p,nullptr,x+bl.x-k*bl.x,bottom,x,bottom-bl.y+k*bl.y,x,bottom-bl.y);
    CGPathAddLineToPoint(p,nullptr,x,y+tl.y);
    CGPathAddCurveToPoint(p,nullptr,x,y+tl.y-k*tl.y,x+tl.x-k*tl.x,y,x+tl.x,y);
    CGPathCloseSubpath(p);
    return p;
  }
  inline void paintCssCornerLayer(CALayer* layer,const detail::Frame& frame,
      CGColorRef background,CGColorRef border,float width) {
    auto bounds=layer.bounds;
    auto size=Size{float(bounds.size.width),float(bounds.size.height)};
    auto radii=detail::resolveCornerRadii(frame,size);
    auto* shape=cssCornerLayer(layer);
    [CATransaction begin];
    [CATransaction setDisableActions:YES];
    shape.frame=bounds;
    auto* path=cssCornerPath(shape.bounds,radii);
    // Outer fill and an even-odd inner cutout keep uniform CSS borders
    // inside the authored border box rather than stroking outside it.
    shape.fillColor=background;
    shape.path=path;
    CGPathRelease(path);
    shape.strokeColor=nullptr;
    CAShapeLayer* stroke=nil;
    for(CALayer* child in shape.sublayers)
      if([child.name isEqualToString:@"ladybyte.css.border"]) {stroke=(CAShapeLayer*)child;break;}
    if(width>0&&border) {
      if(!stroke) {
        stroke=[CAShapeLayer layer];stroke.name=@"ladybyte.css.border";
        [shape addSublayer:stroke];
      }
      stroke.frame=shape.bounds;
      auto* ring=cssCornerPath(stroke.bounds,radii);
      if(size.width>width*2&&size.height>width*2) {
        for(auto& r:radii) {
          r.x=std::max(0.f,r.x-width);r.y=std::max(0.f,r.y-width);
          if(r.x==0||r.y==0)r={};
        }
        auto inner=CGRectInset(stroke.bounds,width,width);
        auto* hole=cssCornerPath(inner,detail::normalizeCornerRadii(
          {float(inner.size.width),float(inner.size.height)},radii));
        CGPathAddPath(ring,nullptr,hole);CGPathRelease(hole);
      }
      stroke.fillRule=kCAFillRuleEvenOdd;stroke.fillColor=border;stroke.path=ring;
      CGPathRelease(ring);
    } else [stroke removeFromSuperlayer];
    layer.backgroundColor=nullptr;layer.borderWidth=0;layer.cornerRadius=0;
    [CATransaction commit];
  }
}
