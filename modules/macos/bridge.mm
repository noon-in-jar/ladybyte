#include "../ui/portable/bridge.h"
#include <ladybyte/ui/detail/native_css_color.h>
#include <ladybyte/ui/detail/native_css_scripting.h>
#include <ladybyte/ui/detail/native_css_display.h>
#include "../ui/portable/apple_canvas.h"
#include "../ui/portable/apple_font_metrics.h"
#include "../ui/portable/apple_media_input_native.h"
#include "../ui/portable/apple_media_accessibility_native.h"
#include "../ui/portable/apple_media_data_native.h"
#include "../ui/portable/apple_media_output_native.h"
#include "../ui/portable/apple_media_presentation_native.h"
#include "../ui/portable/apple_css_radius.h"
#include "../ui/portable/apple_picker.h"
#include "../ui/portable/apple_file_grant.h"
#include <ladybyte/ui/detail/list_marker.h>
#include <ladybyte/ui/detail/system_colors.h>
#include <ladybyte/ui/detail/zero_text_projection.h>
#include <ladybyte/ui/detail/overlay_projection.h>
#include "../ui/portable/apple_inline_links.h"

#include <ladybyte/ui/declarative.h>

#import <AvailabilityMacros.h>
#import <CoreFoundation/CoreFoundation.h>
#import <QuartzCore/QuartzCore.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#import <dispatch/dispatch.h>
#include <limits>
#include <map>
#include <memory>
#include <stdexcept>

#include "../ios/numeric_projection.h"
#include "../ios/style_tree.h"
#import "appkit_dropdown.h"
#import "appkit_editor.h"
#import "appkit_spinbox.h"
#import "appkit_host.h"
#include "layout_projection.h"
#include "projection.h"

using namespace ladybyte::ui;

// Native target/action objects are retained by their widget records. Their
// blocks capture handles, not the widgets, so callbacks may replace the tree.
@interface LBMacAction : NSObject
@property (nonatomic, copy) void (^invoke)(void);
- (void)activate:(id)sender;
@end
@implementation LBMacAction

- (void)activate:(id)sender {
  (void)sender;
  auto action = self.invoke;
  if (action) {
    action();
  }
}

@end

@interface LBMacSlider : NSSlider
@property (nonatomic) BOOL trackingPointer;
@property (nonatomic, copy) void (^begin)(void);
@property (nonatomic, copy) void (^commit)(void);
@end
@implementation LBMacSlider

- (void)mouseDown:(NSEvent*)event {
  __attribute__((objc_precise_lifetime)) LBMacSlider* keepAlive = self;
  self.trackingPointer = YES;
  if (self.begin) {
    self.begin();
  }
  [super mouseDown:event];
  self.trackingPointer = NO;
  auto commit = self.commit;
  if (commit) {
    commit();
  }
}

@end

// A supplemental palette focus cue never participates in input or the
// accessibility tree. Native controls retain their responder behavior.
@interface LBMacForcedFocusView : NSView
@end
@implementation LBMacForcedFocusView
- (NSView*)hitTest:(NSPoint)point { (void)point;return nil; }
@end

// Native progress animation follows the actual view presentation.
@interface LBMacProgress : NSProgressIndicator
- (void)refreshAnimation;
@end
@implementation LBMacProgress {
  BOOL _running;
}
- (void)refreshAnimation {
  const BOOL running=self.indeterminate && self.window && ![self isHiddenOrHasHiddenAncestor];
  if(running==_running)return;
  _running=running;
  if(running)[self startAnimation:nil];else [self stopAnimation:nil];
}
- (void)viewDidMoveToWindow {
  [super viewDidMoveToWindow];[self refreshAnimation];
}
- (void)viewDidHide { [super viewDidHide];[self refreshAnimation]; }
- (void)viewDidUnhide { [super viewDidUnhide];[self refreshAnimation]; }
@end

// NSImageView handles natural/contain/stretch. Cover crops the image using
// its original proportions instead of stretching it to the window aspect.
@interface LBMacImage : NSImageView
@property (nonatomic) BOOL cover;
@end
@implementation LBMacImage

- (void)drawRect:(NSRect)dirtyRect {
  if (!self.cover) {
    [super drawRect:dirtyRect];
    return;
  }
  NSImage* image = self.image;
  const NSRect bounds = self.bounds;
  if (!image || bounds.size.width <= 0 || bounds.size.height <= 0) {
    return;
  }
  const auto size = image.size;
  if (size.width <= 0 || size.height <= 0) {
    return;
  }
  const CGFloat scale = std::max(bounds.size.width / size.width, bounds.size.height / size.height);
  const CGFloat width = bounds.size.width / scale, height = bounds.size.height / scale;
  [image drawInRect:bounds
           fromRect:NSMakeRect((size.width - width) / 2, (size.height - height) / 2, width, height)
          operation:NSCompositingOperationSourceOver
           fraction:1
     respectFlipped:YES
              hints:nil];
}

@end

// Manual, top-left logical frames insulate the resizable NSWindow from
// internal control intrinsic sizes and required Auto Layout constraints.
@interface LBMacFlippedView : NSView
@property(nonatomic) int ladybyteHandle;
@end
@implementation LBMacFlippedView

- (BOOL)isFlipped {
  return YES;
}

@end

// A visual-only backdrop must never become an authored event or focus target.
@interface LBMacBackdrop : NSView
@end
@implementation LBMacBackdrop
- (NSView*)hitTest:(NSPoint)point { (void)point; return nil; }
@end

@implementation LBRubyTextField {
  BOOL _plainZeroText;
  CGFloat _plainZeroHeight;
}
- (void)setPlainZeroText:(BOOL)active height:(CGFloat)height {
  if(_plainZeroText==active&&_plainZeroHeight==height)return;
  _plainZeroText=active;_plainZeroHeight=height;
  [self invalidateIntrinsicContentSize];
  [self setNeedsDisplay:YES];
  [self setNeedsLayout:YES];
}
- (NSSize)intrinsicContentSize {
  if(_plainZeroText)return NSMakeSize(0,_plainZeroHeight);
  if (!ladybyte::ui::portable_detail::needsRichCoreText(self.attributedStringValue))
    return [super intrinsicContentSize];
  return ladybyte::ui::portable_detail::rubyTextSize(self.attributedStringValue, self.preferredMaxLayoutWidth);
}
- (void)drawRect:(NSRect)dirtyRect {
  if(_plainZeroText)return;
  if (!ladybyte::ui::portable_detail::needsRichCoreText(self.attributedStringValue)) {
    [super drawRect:dirtyRect];
    return;
  }
  ladybyte::ui::portable_detail::drawRubyText(self.attributedStringValue,
    NSGraphicsContext.currentContext.CGContext, self.bounds, self.isFlipped);
}
@end

// A tracking area supplies window-edge enter/exit notifications without
// intercepting NSControl mouse handling or changing the responder chain.
@interface LBMacPointerTracking : NSObject
@property(nonatomic,copy) void (^changed)(void);
@end
@implementation LBMacPointerTracking
- (void)mouseEntered:(NSEvent*)event {(void)event;if(self.changed)self.changed();}
- (void)mouseExited:(NSEvent*)event {(void)event;if(self.changed)self.changed();}
- (void)mouseMoved:(NSEvent*)event {(void)event;if(self.changed)self.changed();}
@end

namespace ladybyte::ui::portable_detail {
  namespace {
    using ios_detail::BasicCssStyle;

    struct View {
        Type type;
        FileSelectionOptions fileOptions;
        FileSelectionResult fileResult=std::optional<SelectedFiles>{};
        std::uint64_t fileGeneration{};
        NSView* container;
        NSView* surface;
        NSView* content;
        NSControl* control = nil;
        NSTextField* caption = nil;
        NSTextField* listMarker = nil;
        NSView* generatedBox[2]{};
        NSTextField* generatedLabel[2]{};
        std::size_t markerOrdinal{}, markerCount{};
        LBMacAction* action = nil;
        LBMacEditor* editor = nil;
        LBMacDropdown* dropdown = nil;
        LBMacSpinBox* spin = nil;
        NSFont* defaultFont = nil;
        NSColor* defaultText = nil;
        NSColor* defaultTrack = nil;
        NSColor* defaultMeterFill = nil;
        NSColor* defaultMeterWarning = nil;
        NSColor* defaultMeterCritical = nil;
        bool forcedMeterPaint{};
        bool forcedDatePaint{};
        NSColor* originalDateBackground=nil;
        NSColor* originalDateText=nil;
        BOOL originalDateDrawsBackground=NO;
        NSColor* defaultTint = nil;
        BOOL defaultBordered = NO;
        NSBezelStyle defaultBezel{};
        BasicCssStyle style;
        ios_detail::UsedStyle presentation;
        ios_detail::UniformBorder border;
        LBMacForcedFocusView* forcedFocusView=nil;
        Orientation orientation = Orientation::Vertical;
        Box box;
        SizeReference contentReference,containingReference;
        float spacing{};
        int parent{};
        std::vector<int> children;
        detail::OverlayProjection overlay;
        NSView* overlayBackdrop=nil;
        bool overlayShown{};
        unsigned long long overlayOrder{};
        __weak NSResponder* previousFocus=nil;

        int columnSpan=1;
        std::size_t tableTracks=1;
        bool visible = true, enabled = true, checked = false, indeterminate=false, disclosureOpen=false;
        Range range;
        double value{};
        ios_detail::SliderGesture gesture;
        std::string text, source, alt, accessible, placeholder, publicId;
        core::RichTextReceiver richReceiver;
        std::optional<core::RichText> rich;
    };

    __weak NSView* host;
    NSDictionary* assets;
    NSTextField* errorView;
    std::map<int, std::unique_ptr<View>> views;
    std::unique_ptr<ios_detail::StyleTree> styles;
    int serial = 0;
    unsigned long long overlaySerial=0;
    id overlayMonitor=nil;
    id focusInputMonitor=nil;
    CFRunLoopObserverRef focusObserver=nullptr;
    bool keyboardFocusOrigin=true;
    LBMacPointerTracking* pointerTrackingTarget=nil;
    NSTrackingArea* pointerTrackingArea=nil;
    int primaryPointerOwner{},pointerHoverOwner{};
    std::size_t primaryPointerLink{},pointerHoverLink{},primaryPointerInline{},pointerHoverInline{};
    bool pointerDirty=true,pointerStyleLayout=false;
    NSPoint lastPointerPosition{};
    bool lastPointerPresent=false;
    int sceneRoot = 0;
    NSScrollView* rootScroll;
    LBMacFlippedView* document;
    id clipFrameObserver;
    id reducedMotionObserver=nil;
    NSArray* inputCapabilityObservers=nil;
    std::uint64_t inputCapabilityEpoch=0;
    css::MediaInputCapabilities nativeInputCapabilities;
    css::MediaAccessibilityPreferences nativeAccessibilityPreferences;
    AppleReducedDataObservation nativeDataObservation;
    std::unique_ptr<MacInputObservation> inputDeviceObservation;
    bool layoutQueued = false;
    bool layingOut = false;
    void layoutHost();
    void queueLayout();
    bool originalHostLayer = false;
    NSColor* originalHostBackground;

    void mainThread() {
      if (![NSThread isMainThread]) {
        throw std::logic_error("AppKit UI requires the main thread");
      }
    }

    NSString* stringValue(std::string_view value) {
      if (value.contains('\0')) {
        throw std::invalid_argument("Invalid AppKit string");
      }
      NSString* result = [[NSString alloc] initWithBytes:value.data()
                                                  length:value.size()
                                                encoding:NSUTF8StringEncoding];
      if (!result) {
        throw std::invalid_argument("Invalid AppKit UTF-8");
      }
      return result;
    }

    NSColor* color(Color c) {
      return [NSColor colorWithSRGBRed:c.red / 255.0
                                 green:c.green / 255.0
                                  blue:c.blue / 255.0
                                 alpha:c.alpha / 255.0];
    }

    View& record(int id) {
      auto found = views.find(id);
      if (found == views.end()) {
        throw std::logic_error("Unknown AppKit widget handle");
      }
      return *found->second;
    }

    bool panel(Type type) {
      return isPanelType(type);
    }

    bool toggle(Type type) {
      return type == Type::CheckBox || type == Type::RadioButton || type == Type::Switch;
    }

    bool localVisible(const View& v) {
      return v.visible && (!v.parent || record(v.parent).type!=Type::Details ||
        record(v.parent).disclosureOpen || v.type==Type::Summary);
    }
    const View* topModal() {
      const View* result=nullptr;
      for(auto& [id,v]:views)if(isOverlayType(v->type)&&v->overlay.modal&&v->overlayShown)
        if(!result||v->overlayOrder>result->overlayOrder)result=v.get();
      return result;
    }
    bool effective(const View& v) {
      if(auto* modal=topModal()) {
        bool inside=false;
        for(auto* p=&v;p;p=p->parent? &record(p->parent):nullptr)if(p==modal){inside=true;break;}
        if(!inside)return false;
      }
      if (!localVisible(v) || !v.enabled || (isOverlayType(v.type)&&!v.overlay.interactive)) {
        return false;
      }
      for (int p = v.parent; p; p = record(p).parent) {
        if (!localVisible(record(p)) || !record(p).enabled || (isOverlayType(record(p).type)&&!record(p).overlay.interactive)) {
          return false;
        }
      }
      return true;
    }

    NSView* accessibilityView(View& v) {
      return v.editor ? v.editor.controlView : v.spin ? v.spin.controlView
        : v.control ? (NSView*)v.control : v.content;
    }

    void accessibility(View& v) {
      const auto& text = v.accessible.empty() ? ((v.type == Type::Image || v.type == Type::Picture) ? v.alt
                                                    : v.editor         ? v.placeholder
                                                                       : v.text)
                                              : v.accessible;
      if (v.spin) [v.spin setAccessibleName:text.empty() ? nil : stringValue(text)];
      else [accessibilityView(v) setAccessibilityLabel:text.empty() ? nil : stringValue(text)];
    }

    void refreshHost(bool restoreNative=false) {
      NSView* view = host;
      if (!view) {
        return;
      }
      auto brush=restoreNative?std::nullopt:
        sceneRoot?ios_detail::usedBackgroundPaint(record(sceneRoot).presentation,true,record(sceneRoot).visible).scene:
        styles?styles->forcedSceneCanvas():std::nullopt;
      // Explicit scene color covers the window content without changing the
      // native title bar/toolbar materials or respecting a fixed aspect ratio.
      if (brush) {
        view.wantsLayer = YES;
        view.layer.backgroundColor = color(*brush).CGColor;
      } else {
        if (view.layer) {
          view.layer.backgroundColor =
            originalHostBackground ? originalHostBackground.CGColor : nullptr;
        }
        view.wantsLayer = originalHostLayer;
      }
    }

    void refreshStyles(int subtree = 0);

    void projectEnabled() {
      for (auto& [id, v] : views) {
        if ((v->type == Type::Label || isTextBlock(v->type)))
          [(LBLinkTextField*)v->content setLinksEnabled:effective(*v)];
        if (v->editor) {
          [v->editor setEnabled:effective(*v)];
        } else if (v->dropdown) {
          [v->dropdown setEnabled:effective(*v)];
        } else if (v->spin) {
          [v->spin setEnabled:effective(*v)];
        } else if (v->control) {
          v->control.enabled = effective(*v);
        }
      }
      if (styles) refreshStyles();
    }

    void removeArranged(View& v) {
      if(v.overlayBackdrop){[v.overlayBackdrop removeFromSuperview];v.overlayBackdrop=nil;}
      [v.container removeFromSuperview];
    }

    void arrange(int id) {
      auto& v = record(id);
      if (!v.parent) {
        return;
      }
      auto& parent = record(v.parent);
      if(isOverlayType(v.type)) {
        if(v.container.superview!=host) {removeArranged(v);[host addSubview:v.container positioned:NSWindowAbove relativeTo:nil];}
        queueLayout();return;
      }
      if (!localVisible(v)) {
        [v.dropdown close];
        removeArranged(v);
        return;
      }
      if (v.container.superview != parent.content) {
        removeArranged(v);
        [parent.content addSubview:v.container];
      }
      queueLayout();
    }

    void detach(int id, View& v) {
      if (v.parent) {
        auto& siblings = record(v.parent).children;
        std::erase(siblings, id);
      }
      removeArranged(v);
      v.parent = 0;
      if (sceneRoot == id) {
        sceneRoot = 0;
        refreshHost();
      }
    }

    void disconnect(View& v) {
      [v.editor disconnect];
      [v.dropdown disconnect];
      [v.spin disconnect];
      if (v.action) {
        v.action.invoke = nil;
        v.control.target = nil;
      }
      if (v.type == Type::Slider) {
        ((LBMacSlider*)v.control).begin = nil;
        ((LBMacSlider*)v.control).commit = nil;
      }
    }

    void reset() {
      primaryPointerOwner=pointerHoverOwner=0;primaryPointerLink=pointerHoverLink=primaryPointerInline=pointerHoverInline=0;pointerDirty=true;lastPointerPresent=false;pointerStyleLayout=false;
      if(overlayMonitor){[NSEvent removeMonitor:overlayMonitor];overlayMonitor=nil;}
      // Retire handles and callbacks together; parent records remain valid
      // through all detach operations during exceptional teardown.
      for (auto& [id, v] : views) {
        disconnect(*v);
      }
      for (auto& [id, v] : views) {
        detach(id, *v);
      }
      views.clear();
      sceneRoot = 0;
      refreshHost(true);
      if (styles) {
        styles->reset();
      }
      [errorView removeFromSuperview];
      errorView = nil;
    }

    NSFont* styledFont(NSFont* original, const BasicCssStyle& style) {
      if (!original) {
        original = [NSFont systemFontOfSize:NSFont.systemFontSize];
      }
      if (!style.fontSize && !style.family && !style.bold && !style.italic) {
        return original;
      }
      const auto size = style.fontSize.value_or(original.pointSize);
      NSFont* font =
        [NSFont fontWithName:original.fontName size:size] ?: [NSFont systemFontOfSize:size];
      if (style.family) {
        auto family = *style.family;
        if (family.size() >= 2 && (family.front() == '"' || family.front() == '\'')
          && family.front() == family.back()) {
          family = family.substr(1, family.size() - 2);
        }
        if (family == "system" || family == "system-ui" || family=="sans-serif") {
          font = [NSFont systemFontOfSize:size];
        } else if (family=="monospace") {
          font=[NSFont monospacedSystemFontOfSize:size weight:NSFontWeightRegular];
        } else if (NSFont* requested = [NSFont fontWithName:stringValue(family) size:size]) {
          font = requested;
        } else {
          styles->warn("AppKit CSS font not available: " + family);
        }
      }
      auto* manager = NSFontManager.sharedFontManager;
      if (style.bold) {
        font = *style.bold ? [manager convertFont:font toHaveTrait:NSBoldFontMask]
                           : [manager convertFont:font toNotHaveTrait:NSBoldFontMask];
      }
      if (style.italic) {
        font = *style.italic ? [manager convertFont:font toHaveTrait:NSItalicFontMask]
                             : [manager convertFont:font toNotHaveTrait:NSItalicFontMask];
      }
      return font ?: original;
    }

    void updateGeneratedBoxes(View& v) {
      if(!detail::generatedContainerHost(v.type))return;
      for(std::size_t i=0;i<2;++i) {
        const auto& spec=v.presentation.style.generatedText[i];
        if(!spec.present) {
          [v.generatedBox[i] removeFromSuperview];
          v.generatedBox[i]=nil;v.generatedLabel[i]=nil;
          continue;
        }
        if(!v.generatedBox[i]) {
          auto* box=[[LBMacFlippedView alloc] init];
          auto* label=[NSTextField wrappingLabelWithString:@""];
          label.selectable=NO;label.editable=NO;label.maximumNumberOfLines=0;
          [label setAccessibilityElement:NO];[box setAccessibilityElement:NO];
          box.wantsLayer=YES;box.layer.masksToBounds=YES;
          [box addSubview:label];[v.content addSubview:box];
          v.generatedBox[i]=box;v.generatedLabel[i]=label;
        }
        auto* box=v.generatedBox[i];auto* label=v.generatedLabel[i];
        label.stringValue=stringValue(spec.text);
        label.font=styledFont([NSFont systemFontOfSize:NSFont.systemFontSize],v.style);
        label.textColor=spec.color?color(*spec.color):
          v.style.foreground?color(*v.style.foreground):NSColor.labelColor;
        label.alignment=NSTextAlignmentNatural;
        label.baseWritingDirection=!v.style.textDirection?NSWritingDirectionNatural:
          *v.style.textDirection==Direction::RightToLeft?NSWritingDirectionRightToLeft:NSWritingDirectionLeftToRight;
        if(spec.cornerShape)paintCssCornerLayer(box.layer,*spec.cornerShape,spec.background?color(*spec.background).CGColor:nullptr,nullptr,0);
        else {
          clearCssCornerLayer(box.layer);
          box.layer.backgroundColor=spec.background?color(*spec.background).CGColor:nullptr;
          box.layer.cornerRadius=spec.radius;
        }
      }
    }

    void refreshForcedFocus(View& v) {
      if(!v.presentation.focusRing) {
        [v.forcedFocusView removeFromSuperview];v.forcedFocusView=nil;return;
      }
      if(!v.forcedFocusView) {
        auto* cue=[[LBMacForcedFocusView alloc] initWithFrame:v.container.bounds];
        cue.wantsLayer=YES;
        cue.autoresizingMask=NSViewWidthSizable|NSViewHeightSizable;
        [cue setAccessibilityElement:NO];
        v.forcedFocusView=cue;
        [v.container addSubview:cue positioned:NSWindowAbove relativeTo:nil];
      }
      v.forcedFocusView.layer.borderWidth=2;
      v.forcedFocusView.layer.borderColor=color(*v.presentation.focusRing).CGColor;
      v.forcedFocusView.layer.cornerRadius=v.border.radius;
    }

    void applyAppearance(int id, View& v) {
      const auto& author=v.style;
      const auto& s=v.rich?author:v.presentation.style;
      const auto border=ios_detail::presentationBorder(v.border,v.presentation);
      auto forced=s.colorScheme?s.colorScheme->forcedDark():std::nullopt;
      v.container.appearance=forced?[NSAppearance appearanceNamed:(*forced?NSAppearanceNameDarkAqua:NSAppearanceNameAqua)]:nil;
      const auto direction = s.direction == Direction::RightToLeft
        ? NSUserInterfaceLayoutDirectionRightToLeft : NSUserInterfaceLayoutDirectionLeftToRight;
      v.container.userInterfaceLayoutDirection = v.surface.userInterfaceLayoutDirection =
        v.content.userInterfaceLayoutDirection = direction;
      auto paint = ios_detail::usedBackgroundPaint(v.presentation, sceneRoot == id, v.visible);
      const bool customFrame =
        !v.border.mixedSides && std::ranges::any_of(author.frame.sides, [](const auto& line) {
          return line.width || line.style || line.color || line.currentColor;
        });
      const bool customRadius =
        std::ranges::any_of(s.frame.corners, [](const auto& r) {
          return r.has_value();
        });
      // Do not install a custom layer on unstyled native controls; the OS
      // owns their materials, animation, tint and control sizing.
      const bool surface = paint.surface || customFrame || customRadius;
      if (surface) {
        v.surface.wantsLayer = YES;
      }
      if(v.surface.layer && border.cornerShape) {
        paintCssCornerLayer(v.surface.layer,*border.cornerShape,
          paint.surface?color(*paint.surface).CGColor:nullptr,
          border.color?color(*border.color).CGColor:NSColor.labelColor.CGColor,border.width);
      } else if (v.surface.layer) {
        clearCssCornerLayer(v.surface.layer);
        v.surface.layer.backgroundColor = paint.surface ? color(*paint.surface).CGColor : nullptr;
        v.surface.layer.borderWidth = border.width;
        v.surface.layer.borderColor =
          border.color ? color(*border.color).CGColor : NSColor.labelColor.CGColor;
        v.surface.layer.cornerRadius = border.radius;
      }
      if (!surface) {
        v.surface.wantsLayer = NO;
      }
      refreshForcedFocus(v);
      if (sceneRoot == id) {
        refreshHost();
      }
      NSColor* foreground = s.foreground ? color(*s.foreground) : nil;
      if (v.editor) {
        [v.editor styleFont:styledFont(v.editor.defaultFont, s)
                      color:foreground
           placeholderColor:s.placeholderFromText ? (foreground ?: v.editor.defaultColor) : s.placeholder ? color(*s.placeholder) : nil];
        [v.editor setTextDirection:s.textDirection ?
          (*s.textDirection == Direction::RightToLeft ? 1 : 0) : -1];
        const auto& editor=v.presentation.editor;
        [v.editor setForcedCaret:editor?color(editor->caret):nil
                       selection:editor?color(editor->selection):nil
                             ink:editor?color(editor->selectedText):nil];
        [v.editor setForcedSuggestionPaint:v.presentation.choice];
      } else if (v.spin) {
        [v.spin styleFont:styledFont(v.spin.defaultFont, s) color:foreground];
        [v.spin setForcedFieldBackground:v.presentation.picker?color(v.presentation.picker->field):nil];
      } else if (v.dropdown) {
        [v.dropdown styleFont:styledFont(v.defaultFont, s) color:foreground];
        [v.dropdown setForcedChoicePaint:v.presentation.choice];
        v.dropdown.view.bordered =
          v.defaultBordered && !(paint.suppressNative || customFrame || customRadius);
      }
      if(v.type==Type::DatePicker) {
        auto* picker=(NSDatePicker*)v.control;
        if(auto& palette=v.presentation.picker;palette) {
          if(!v.forcedDatePaint) {
            v.originalDateBackground=picker.backgroundColor;
            v.originalDateText=picker.textColor;
            v.originalDateDrawsBackground=picker.drawsBackground;
          }
          picker.drawsBackground=YES;
          picker.backgroundColor=color(palette->field);
          picker.textColor=color(palette->fieldInk);
          v.forcedDatePaint=true;
        } else if(v.forcedDatePaint) {
          picker.backgroundColor=v.originalDateBackground;
          picker.textColor=v.originalDateText;
          picker.drawsBackground=v.originalDateDrawsBackground;
          v.originalDateBackground=nil;v.originalDateText=nil;v.forcedDatePaint=false;
        }
      }
      // NSColorWell's color and the system color panel are owned by the
      // application and OS respectively; only the outer CSS surface/focus
      // cue is projected. Never modify the literal swatch for contrast.
      if (v.caption) {
        const auto& before=v.presentation.style.generatedText[0];const auto& after=v.presentation.style.generatedText[1];
        auto zero=detail::plainZeroTextSize(s.fontSize,s.lineHeight,bool(v.rich),v.text,before.text,after.text);
        const bool label=(v.type==Type::Label||isTextBlock(v.type));
        v.caption.font = label&&s.fontSize==0.f?v.defaultFont:styledFont(v.defaultFont,s);
        v.caption.textColor = foreground ?: v.defaultText;
        v.caption.alignment = !s.textDirection ? NSTextAlignmentNatural
          : *s.textDirection == Direction::RightToLeft ? NSTextAlignmentRight : NSTextAlignmentLeft;
        v.caption.baseWritingDirection = !s.textDirection ? NSWritingDirectionNatural
          : *s.textDirection == Direction::RightToLeft ? NSWritingDirectionRightToLeft : NSWritingDirectionLeftToRight;
        if (v.rich) {
          NSMutableParagraphStyle* paragraph = [[NSMutableParagraphStyle alloc] init];
          paragraph.alignment = v.caption.alignment;
          paragraph.baseWritingDirection = v.caption.baseWritingDirection;
          paragraphLineHeight(paragraph,s.lineHeight,s.fontSize.value_or(float(v.caption.font.pointSize)),true);
          v.caption.attributedStringValue = attributedRichText(*v.rich, v.caption.font, v.caption.textColor, paragraph,
            styles->richUsedResolver(id, richFontBase(v.caption.font), *v.rich), styles->richUsedInitial(id), styles->requiresPointerRefresh(),v.presentation.style.generatedText,s.fontSize,s.lineHeight,&zero,styles->richInitial(id));
        } else if(detail::generatedTextHost(v.type)) {
          const auto& before=v.presentation.style.generatedText[0]; const auto& after=v.presentation.style.generatedText[1];
          if(before.text.empty()&&after.text.empty()&&!hasExplicitLineHeight(s.lineHeight))v.caption.stringValue=stringValue(v.text);
          else {
            auto* paragraph=[[NSMutableParagraphStyle alloc] init];
            paragraph.alignment=v.caption.alignment;paragraph.baseWritingDirection=v.caption.baseWritingDirection;
            paragraphLineHeight(paragraph,s.lineHeight,s.fontSize.value_or(float(v.caption.font.pointSize)),false);
            auto* attributed=[[NSMutableAttributedString alloc] init];
            auto append=[&](const std::string& text,std::optional<graphics::Color> ink={},bool nativeFallback=false) {
              if(text.empty())return;
              [attributed appendAttributedString:[[NSAttributedString alloc] initWithString:stringValue(text)
                attributes:@{NSParagraphStyleAttributeName:paragraph,NSFontAttributeName:v.caption.font,
                  NSForegroundColorAttributeName:ink?color(*ink):nativeFallback?(v.defaultText?:NSColor.labelColor):v.caption.textColor}]];
            };
            append(before.text,before.color,v.presentation.generatedNativeInk[0]);append(v.text);append(after.text,after.color,v.presentation.generatedNativeInk[1]);
            v.caption.attributedStringValue=attributed;
          }
        }
        if(label)[(LBLinkTextField*)v.caption setPlainZeroText:bool(zero) height:(zero?zero->height:0)];
      }
      if (v.type == Type::Button || v.type == Type::FileInput || v.type==Type::Summary || v.type == Type::CheckBox || v.type == Type::RadioButton) {
        NSButton* button = (NSButton*)v.control;
        NSFont* font = v.type==Type::Button&&s.fontSize==0.f?v.defaultFont:styledFont(v.defaultFont,s);
        button.font = font;
        if (v.type == Type::CheckBox || v.type == Type::RadioButton)
          button.contentTintColor = v.presentation.control ? color(v.presentation.control->indicator)
            : s.themeIndicator ? color(*s.themeIndicator) : v.defaultTint;
        // Replacing a push-button bezel is opt-in. The check/radio glyphs
        // remain native even when their enclosing surface has a CSS color.
        if (v.type == Type::Button || v.type == Type::FileInput) {
          button.bordered =
            v.defaultBordered && !(paint.suppressNative || customFrame || customRadius);
          button.bezelStyle = v.defaultBezel;
#if __MAC_OS_X_VERSION_MAX_ALLOWED >= 260000
          // A toolbar is the appropriate control layer for native Glass.
          // Older OS/SDK combinations keep the ordinary native bezel.
          if (@available(macOS 26.0, *)) {
            if (button.bordered && v.parent && record(v.parent).type == Type::Toolbar) {
              button.bezelStyle = NSBezelStyleGlass;
            }
          }
#endif
        }
        NSString* title = stringValue(v.text);
        if(v.type==Type::Summary && v.parent) {
          auto& details=record(v.parent);
          NSString* symbol=details.disclosureOpen?@"▾":(s.direction==Direction::RightToLeft?@"◂":@"▸");
          title=s.direction==Direction::RightToLeft?[NSString stringWithFormat:@"%@ %@",title,symbol]:[NSString stringWithFormat:@"%@ %@",symbol,title];
          button.accessibilityValue=details.disclosureOpen?@"Expanded":@"Collapsed";
        }
        const auto& before=v.presentation.style.generatedText[0];
        const auto& after=v.presentation.style.generatedText[1];
        if(v.type==Type::Button&&s.fontSize==0.f) {
          button.attributedTitle=[[NSAttributedString alloc] initWithString:@""];
          button.title=@"";
        } else if(v.type==Type::Button&&(!before.text.empty()||!after.text.empty())) {
          auto* attributed=[[NSMutableAttributedString alloc] init];
          auto append=[&](const std::string& text,std::optional<graphics::Color> ink={},bool nativeFallback=false) {
            if(text.empty())return;
            auto* attributes=[NSMutableDictionary dictionary];
            if(font)attributes[NSFontAttributeName]=font;
            if(auto* resolved=ink?color(*ink):nativeFallback?NSColor.controlTextColor:foreground)attributes[NSForegroundColorAttributeName]=resolved;
            [attributed appendAttributedString:[[NSAttributedString alloc] initWithString:stringValue(text) attributes:attributes]];
          };
          append(before.text,before.color,v.presentation.generatedNativeInk[0]);append(v.text);append(after.text,after.color,v.presentation.generatedNativeInk[1]);
          button.attributedTitle=attributed;
        } else if (foreground) {
          NSMutableDictionary* attributes = [NSMutableDictionary dictionary];
          attributes[NSForegroundColorAttributeName] = foreground;
          if (font) {
            attributes[NSFontAttributeName] = font;
          }
          button.attributedTitle = [[NSAttributedString alloc] initWithString:title
                                                                   attributes:attributes];
        } else {
          button.title = title;
        }
        if(v.type==Type::Button)accessibility(v);
      } else if (v.type == Type::Slider) {
        ((NSSlider*)v.control).trackFillColor = v.presentation.control ? color(v.presentation.control->active)
          : foreground ?: v.defaultTrack;
      } else if(v.type==Type::Meter) {
        auto* meter=(NSLevelIndicator*)v.content;
        if(v.presentation.control) {
          meter.fillColor=meter.warningFillColor=meter.criticalFillColor=color(v.presentation.control->active);
          v.forcedMeterPaint=true;
        } else if(v.forcedMeterPaint) {
          meter.fillColor=v.defaultMeterFill;meter.warningFillColor=v.defaultMeterWarning;
          meter.criticalFillColor=v.defaultMeterCritical;v.forcedMeterPaint=false;
        }
      } else if (isRuleType(v.type)) {
        NSBox* separator = (NSBox*)v.content;
        if (foreground) {
          separator.boxType = NSBoxCustom;
          separator.borderType = NSNoBorder;
          separator.fillColor = foreground;
        } else {
          separator.boxType = NSBoxSeparator;
        }
      }
      // NSProgressIndicator controls its own native bar tint.
      updateGeneratedBoxes(v);
    }

    using appkit_detail::Frame;
    using appkit_detail::stackFrames;
    using appkit_detail::StackItem;
    using appkit_detail::stackSize;

    Box projectedBox(const View& v, SizeReference reference = {}) {
      auto box = v.box;
      box.limits=v.style.resolvedConstraints(box.limits,reference);
      if (v.style.alignSelf) box.align=*v.style.alignSelf;
      return box;
    }

    float listInset(View& v) {
      const auto em = v.style.fontSize.value_or(float(NSFont.systemFontSize));
      if (v.type == Type::Dd) return 1.5f * em;
      if (!v.listMarker || !v.parent) return 0;
      const auto parent = record(v.parent).type;
      auto marker = detail::listMarker(parent, v.style.listStyleType, v.markerOrdinal);
      v.listMarker.stringValue = stringValue(marker);
      v.listMarker.hidden = marker.empty();
      if (marker.empty()) return 0;
      v.listMarker.font = styledFont([NSFont systemFontOfSize:NSFont.systemFontSize], v.style);
      const auto& paint=v.presentation.style;
      const auto ink=paint.markerColor?paint.markerColor:paint.foreground;
      v.listMarker.textColor=ink?color(*ink):NSColor.labelColor;
      const bool rtl = v.style.direction == Direction::RightToLeft;
      v.listMarker.alignment = rtl ? NSTextAlignmentLeft : NSTextAlignmentRight;
      v.listMarker.baseWritingDirection = NSWritingDirectionLeftToRight;
      return std::max(float(v.listMarker.intrinsicContentSize.width) + em * .4f,
        detail::listMarkerEms(parent, v.style.listStyleType, v.markerCount) * em);
    }

    Insets innerInsets(View& v) {
      auto edges = v.style.resolvedPadding({},v.containingReference);
      auto inset = listInset(v);
      if (v.style.direction == Direction::RightToLeft) edges.right += inset;
      else edges.left += inset;
      edges.left += v.border.width;
      edges.right += v.border.width;
      edges.top += v.border.width;
      edges.bottom += v.border.width;
      return edges;
    }

    NSRect nsFrame(Frame f) {
      return NSMakeRect(f.x, f.y, f.width, f.height);
    }

    Size measure(View& v, float width, SizeReference reference = {}, SizeReference assigned = {});

    // Stack cells may designate an internal generated box without inventing
    // an authored handle. Its origin is the enclosing View.
    struct StackRef { int child{};std::size_t generated{}; };
    Size measureGenerated(View& v,std::size_t index,float width,SizeReference reference) {
      const auto& spec=v.style.generatedText[index];
      auto* label=v.generatedLabel[index];
      const auto limits=spec.resolvedLimits(reference);
      const auto padding=spec.resolvedPadding(reference);
      Size natural{};
      width=std::min(std::max(0.f,width),limits.max.width);
      const float innerWidth=std::max(0.f,width-padding.left-padding.right);
      if(!spec.text.empty()) {
        label.preferredMaxLayoutWidth=std::max(1.f,innerWidth);
        auto size=label.intrinsicContentSize;
        natural={std::min(innerWidth,float(std::max<CGFloat>(0,size.width))),
                 float(std::max<CGFloat>(0,size.height))};
      }
      return {std::clamp(std::min(width,natural.width+padding.left+padding.right),limits.min.width,limits.max.width),
        std::clamp(natural.height+padding.top+padding.bottom,limits.min.height,limits.max.height)};
    }

    std::vector<StackItem> cells(View& v, float width, std::vector<StackRef>& ids, SizeReference reference) {
      ids.clear();
      std::vector<StackItem> items;
      const auto count = isList(v.type) ? std::ranges::count_if(v.children, [](int id) {
        return record(id).visible;
      }) : 0;
      std::size_t ordinal = 0;
      auto appendGenerated=[&](std::size_t index) {
        if(!v.generatedBox[index])return;
        Box box;
        box.limits=v.style.generatedText[index].resolvedLimits(reference);
        items.push_back({measureGenerated(v,index,width,reference),{},box,true});
        ids.push_back({0,index});
      };
      appendGenerated(0);
      for (int id : v.children) {
        auto& child = record(id);
        if (!localVisible(child) || isTableMetadata(child.type) || isOverlayType(child.type)) {
          continue;
        }
        if (isList(v.type)) {
          child.markerOrdinal = ++ordinal;
          child.markerCount = static_cast<std::size_t>(count);
        }
        auto margin = child.style.resolvedMargin(child.box.margin,reference);
        auto box = projectedBox(child,reference);
        SizeReference assigned;
        if(box.align==Align::Stretch) {
          const auto available=detail::insetReference(reference,margin);
          if(v.orientation==Orientation::Vertical)assigned.width=available.width;
          else if(panel(child.type)||child.type==Type::Element||isRuleType(child.type))assigned.height=available.height;
        }
        auto size = measure(child, std::max(0.f, width - margin.left - margin.right),reference,assigned);
        // Horizontal native inputs, labels, and buttons keep normal height.
        bool stretch = v.orientation == Orientation::Vertical || panel(child.type)
          || child.type == Type::Element || isRuleType(child.type);
        items.push_back({size, margin, box, stretch});
        ids.push_back({id,0});
      }
      appendGenerated(1);
      if (v.orientation == Orientation::Horizontal) {
        // Re-measure wrapped labels and nested vertical groups using allocated widths.
        auto frames = stackFrames(items,
          {width, stackSize(items, v.orientation, v.style.resolvedGap(v.spacing,reference,v.orientation)).height},
          v.orientation,
          v.style.resolvedGap(v.spacing,reference,v.orientation));
        for (std::size_t i = 0; i < items.size(); ++i) {
          items[i].desired = ids[i].child?measure(record(ids[i].child),frames[i].width,reference,
              {reference.width?std::optional(frames[i].width):std::nullopt,{}}):
            measureGenerated(v,ids[i].generated,frames[i].width,reference);
          // Keep the allocated row width; only remeasure the intrinsic height.
          // Otherwise the second size pass can undo compression or expansion.
          items[i].desired.width = frames[i].width;
        }
      }
      return items;
    }

    Size measure(View& v, float width, SizeReference reference, SizeReference assigned) {
      if (isTableMetadata(v.type)) return {};
      if (v.type==Type::Table) {
        const auto count=detail::tableColumns(&v,
          [](View* n){return n->type;},
          [](View* n){std::vector<View*> result;for(int id:n->children) result.push_back(&record(id));return result;},
          [](View* n){return n->visible;},[](View* n){return std::size_t(n->columnSpan);});
        for(int id:v.children) {
          auto& node=record(id);
          if(node.type==Type::Tr) node.tableTracks=count;
          else if(isTableSection(node.type)) for(int r:node.children) record(r).tableTracks=count;
        }
      }
      const auto b = projectedBox(v,reference);
      v.containingReference=reference;
      const auto e = innerInsets(v);
      v.contentReference=detail::definiteContentReference(b.limits,{{},{std::max(0.f,width),unbounded}},e,assigned);
      // Measure text at the real available width even when an authored minimum
      // is larger. The desired size below still carries that minimum to layout.
      width = std::min(std::max(0.f, width), b.limits.max.width);
      const float inner = std::max(0.f, width - e.left - e.right);
      Size natural{};
      if (v.type==Type::Tr) {
        natural.width=inner;
        for(int id:v.children) {
          auto& cell=record(id);
          if(!cell.visible) continue;
          const auto m=cell.style.resolvedMargin(cell.box.margin);
          const auto track=inner*cell.columnSpan/v.tableTracks;
          natural.height=std::max(natural.height,measure(cell,std::max(0.f,track-m.left-m.right)).height+m.top+m.bottom);
        }
      } else if (panel(v.type)) {
        std::vector<StackRef> ids;
        natural = stackSize(cells(v, inner, ids,v.contentReference), v.orientation, v.style.resolvedGap(v.spacing,v.contentReference,v.orientation));
      } else if(v.type==Type::Canvas) {
        natural=apple_canvas::measure(((LBCanvasView*)v.content).canvasId,{inner,unbounded});
      } else {
        NSSize n = v.editor        ? v.editor.preferredSize
          : v.spin                 ? v.spin.preferredSize
          : v.type == Type::Switch ? v.content.fittingSize
                                   : v.content.intrinsicContentSize;
        natural = {float(std::max<CGFloat>(0, n.width)), float(std::max<CGFloat>(0, n.height))};
        if ((v.type == Type::Label || isTextBlock(v.type))) {
          v.caption.preferredMaxLayoutWidth = std::max(1.f, inner);
          auto fitting = v.caption.intrinsicContentSize;
          natural.width = std::min(float(std::max<CGFloat>(0, fitting.width)), inner);
          natural.height = float(std::max<CGFloat>(0, fitting.height));
        }
        if (v.dropdown) {
          natural.width = std::max(160.f, natural.width);
        }
        if (v.type == Type::Slider) {
          natural = {std::max(100.f, natural.width), std::max(20.f, natural.height)};
        }
        if (v.type == Type::ProgressBar || v.type == Type::Meter) {
          natural = {std::max(100.f, natural.width), std::max(16.f, natural.height)};
        }
        if (isRuleType(v.type)) {
          natural = v.orientation == Orientation::Horizontal ? Size{1, 1} : Size{1, 20};
        }
      }
      natural.width = std::clamp(std::min(width, natural.width + e.left + e.right),
        b.limits.min.width,
        b.limits.max.width);
      natural.height =
        std::clamp(natural.height + e.top + e.bottom, b.limits.min.height, b.limits.max.height);
      return natural;
    }

    void arrangeFrame(View& v, Frame frame) {
      // Container and surface are flipped, content is the real native control.
      v.container.frame = nsFrame(frame);
      v.surface.frame = NSMakeRect(0, 0, frame.width, frame.height);
      if(v.border.cornerShape && v.surface.layer) {
        const auto paint=ios_detail::usedBackgroundPaint(v.presentation,sceneRoot && record(sceneRoot).container==v.container,v.visible);
        const auto border=ios_detail::presentationBorder(v.border,v.presentation);
        paintCssCornerLayer(v.surface.layer,*border.cornerShape,
          paint.surface?color(*paint.surface).CGColor:nullptr,
          border.color?color(*border.color).CGColor:NSColor.labelColor.CGColor,border.width);
      }
      const auto e = innerInsets(v);
      const Size size{std::max(0.f, frame.width - e.left - e.right),
        std::max(0.f, frame.height - e.top - e.bottom)};
      v.content.frame = NSMakeRect(e.left, e.top, size.width, size.height);
      if (v.listMarker && !v.listMarker.hidden) {
        const auto gutter = listInset(v);
        const auto em = v.style.fontSize.value_or(float(NSFont.systemFontSize));
        const auto markerWidth = std::max(0.f, gutter - em * .3f);
        const auto x = v.style.direction == Direction::RightToLeft
          ? e.left + size.width + em * .3f : e.left - gutter;
        v.listMarker.frame = NSMakeRect(x, e.top, markerWidth,
          std::min(float(v.listMarker.intrinsicContentSize.height), size.height));
      }
      if (v.spin) [v.spin layout];
      if (!panel(v.type) || isTableMetadata(v.type)) return;
      if (v.type==Type::Tr) {
        std::size_t first=0;
        for(int id:v.children) {
          auto& cell=record(id);
          if(!cell.visible) continue;
          const auto track=detail::tableTrack(size.width,v.tableTracks,first,cell.columnSpan,v.style.direction==Direction::RightToLeft);
          const auto m=cell.style.resolvedMargin(cell.box.margin);
          arrangeFrame(cell,{track.x+m.left,m.top,std::max(0.f,track.width-m.left-m.right),std::max(0.f,size.height-m.top-m.bottom)});
          first+=cell.columnSpan;
        }
        return;
      }
      std::vector<StackRef> ids;
      // Use arranged content dimensions only on axes established as
      // definite during measurement; an intrinsic result must not turn
      // a cyclic percentage into a definite value on a later pass.
      auto reference=v.contentReference;
      if(reference.width)reference.width=size.width;
      if(reference.height)reference.height=size.height;
      auto items = cells(v, size.width, ids,reference);
      auto frames = stackFrames(items, size, v.orientation, v.style.resolvedGap(v.spacing,reference,v.orientation),
        v.style.direction.value_or(Direction::LeftToRight));
      for (std::size_t i = 0; i < frames.size(); ++i) {
        if(ids[i].child)arrangeFrame(record(ids[i].child),frames[i]);
        else {
          const auto index=ids[i].generated;
          const auto& frame=frames[i];const auto& spec=v.style.generatedText[index];
          auto* box=v.generatedBox[index];auto* label=v.generatedLabel[index];
          box.frame=nsFrame(frame);
          // Repaint relative/elliptical corner paths after resizing from
          // the used brush, not the original author color.
          const auto& usedSpec=v.presentation.style.generatedText[index];
          if(spec.cornerShape)paintCssCornerLayer(box.layer,*spec.cornerShape,usedSpec.background?color(*usedSpec.background).CGColor:nullptr,nullptr,0);
          const auto padding=spec.resolvedPadding(reference);
          const float w=std::max(0.f,frame.width-padding.left-padding.right);
          const float h=std::max(0.f,frame.height-padding.top-padding.bottom);
          label.preferredMaxLayoutWidth=std::max(1.f,w);
          const float labelHeight=spec.text.empty()?0:std::min(h,float(std::max<CGFloat>(0,label.intrinsicContentSize.height)));
          label.frame=NSMakeRect(padding.left,padding.top+(h-labelHeight)/2,w,labelHeight);
        }
      }
    }

    bool logicalVisible(const View& v) {
      for(auto* p=&v;p;p=p->parent? &record(p->parent):nullptr)if(!localVisible(*p))return false;
      return true;
    }
    void presentOverlays(NSRect area) {
      if(!host)return;
      const Size viewport{float(area.size.width),float(area.size.height)};
      std::vector<int> ordered,newlyOpened;
      for(auto& [id,v]:views)if(isOverlayType(v->type)&&v->container.superview==host) {
        const bool show=logicalVisible(*v);v->container.hidden=!show;
        if(!show){
          if(v->overlayBackdrop){[v->overlayBackdrop removeFromSuperview];v->overlayBackdrop=nil;}
          if(v->overlayShown&&v->overlay.restore&&v->previousFocus)[host.window makeFirstResponder:v->previousFocus];
          v->overlayShown=false;
        }else{
          if(!v->overlayShown){v->overlayShown=true;v->overlayOrder=++overlaySerial;v->previousFocus=host.window.firstResponder;newlyOpened.push_back(id);}
          ordered.push_back(id);
        }
      }
      std::ranges::sort(ordered,[](int a,int b){auto& x=record(a);auto& y=record(b);if(x.overlay.modal!=y.overlay.modal)return !x.overlay.modal;return x.overlayOrder<y.overlayOrder;});
      for(auto id:ordered){
        auto& v=record(id);const auto& o=v.overlay;
        Rect anchor=o.fixed;
        if(o.anchor){auto it=views.find(o.anchor);if(it!=views.end()){
          auto a=[it->second->container convertRect:it->second->container.bounds toView:host];
          anchor={float(a.origin.x-area.origin.x),float([host isFlipped]?a.origin.y-area.origin.y:NSMaxY(area)-NSMaxY(a)),float(a.size.width),float(a.size.height)};
        }}
        auto frame=detail::overlayFrame(o,viewport,measure(v,viewport.width,{viewport.width,viewport.height}),anchor,v.style.direction==Direction::RightToLeft);
        arrangeFrame(v,{float(area.origin.x)+frame.x,float([host isFlipped]?area.origin.y+frame.y:NSMaxY(area)-frame.y-frame.height),frame.width,frame.height});
        if(o.modal&&v.presentation.style.backdropColor) {
          if(!v.overlayBackdrop) {
            v.overlayBackdrop=[[LBMacBackdrop alloc] initWithFrame:host.bounds];
            v.overlayBackdrop.wantsLayer=YES;
            [v.overlayBackdrop setAccessibilityElement:NO];
          }
          v.overlayBackdrop.frame=host.bounds;
          v.overlayBackdrop.layer.backgroundColor=color(*v.presentation.style.backdropColor).CGColor;
          [host addSubview:v.overlayBackdrop positioned:NSWindowAbove relativeTo:nil];
        } else if(v.overlayBackdrop) {
          [v.overlayBackdrop removeFromSuperview];v.overlayBackdrop=nil;
        }
        [host addSubview:v.container positioned:NSWindowAbove relativeTo:nil];
      }
      if(!ordered.empty()&&!overlayMonitor)overlayMonitor=[NSEvent addLocalMonitorForEventsMatchingMask:(NSEventMaskLeftMouseDown|NSEventMaskRightMouseDown|NSEventMaskKeyDown)
        handler:^NSEvent*(NSEvent* event){
          if(event.window!=host.window)return event;
          int top=0;View* view=nullptr;
          for(auto& [id,v]:views)if(isOverlayType(v->type)&&v->overlayShown&&v->overlay.interactive){
            if(!view||v->overlay.modal>view->overlay.modal||(v->overlay.modal==view->overlay.modal&&v->overlayOrder>view->overlayOrder)){top=id;view=v.get();}
          }
          if(!view)return event;
          if(event.type==NSEventTypeKeyDown){
            if(event.keyCode==53){if(view->overlay.escape){handleEvent(top,18,int(DismissReason::Escape));declarative::update();}return nil;}
            // Restrict keyboard activation of the underlying view while modal.
            if(view->overlay.modal){id responder=host.window.firstResponder;
              if([responder isKindOfClass:NSView.class]&&![(NSView*)responder isDescendantOf:view->container])return nil;
            }return event;
          }
          auto point=[host convertPoint:event.locationInWindow fromView:nil];
          if(NSPointInRect(point,view->container.frame))return event;
          auto dismiss=view->overlay.outside;auto forward=view->overlay.forward;auto modal=view->overlay.modal;auto pass=view->overlay.passThrough;
          if(dismiss){handleEvent(top,18,int(DismissReason::OutsidePress));declarative::update();}
          return modal||(dismiss&&!forward&&!pass)?nil:event;
        }];
      if(ordered.empty()&&overlayMonitor){[NSEvent removeMonitor:overlayMonitor];overlayMonitor=nil;}
      projectEnabled();
      // Enter at an eligible native responder, not the disabled background.
      for(auto id:newlyOpened){
        auto& v=record(id);if(!v.overlay.focus&&!v.overlay.modal)continue;
        const auto find=[&](auto&& self,int handle)->NSView* {
          auto& candidate=record(handle);
          if(!effective(candidate))return nil;
          NSView* control=accessibilityView(candidate);
          if((candidate.control||candidate.editor||candidate.spin||candidate.dropdown)&&[control acceptsFirstResponder])return control;
          for(auto c:candidate.children)if(auto* found=self(self,c))return found;
          return nil;
        };
        if(auto* target=find(find,id))[host.window makeFirstResponder:target];
        else if(v.overlay.modal)[host.window makeFirstResponder:nil];
      }
    }

    void layoutHost() {
      if (!host || !rootScroll || layingOut) {
        return;
      }
      layingOut = true;

      struct Guard {
          bool& busy;

          ~Guard() {
            busy = false;
          }
      } guard{layingOut};

      auto bounds = host.bounds;
      auto safe = host.safeAreaInsets;
      auto width = std::max<CGFloat>(0, bounds.size.width - safe.left - safe.right);
      auto height = std::max<CGFloat>(0, bounds.size.height - safe.top - safe.bottom);
      const NSRect area = NSMakeRect(bounds.origin.x + safe.left,
        bounds.origin.y + ([host isFlipped] ? safe.top : safe.bottom),
        width,
        height);
      if (!NSEqualRects(rootScroll.frame, area)) {
        for (auto& [id, v] : views) {
          [v->dropdown close];
        }
        rootScroll.frame = area;
      }
      [rootScroll tile];
      if (!sceneRoot) {
        return;
      }
      auto& root = record(sceneRoot);
      if (!root.visible) {
        presentOverlays(area);return;
      }
      // A height change can cause the native vertical scroller to appear or
      // disappear, changing the width of the clip view. Re-measure wrapped
      // content at that width, rather than retaining the original document
      // size and creating a few points of horizontal overflow.
      for (int pass = 0; pass < 4; ++pass) {
        const NSSize clip = rootScroll.contentView.bounds.size;
        const Size viewport{float(clip.width), float(clip.height)};
        const SizeReference reference{viewport.width,viewport.height};
        const auto margin=root.style.resolvedMargin(root.box.margin,reference);
        const auto box=projectedBox(root,reference);
        const float width=appkit_detail::rootWidth(viewport.width,margin,box);
        const auto natural = measure(root,width,reference,{width,{}});
        const auto placement = appkit_detail::rootLayout(viewport, margin, box, natural.height);
        const NSSize docSize = NSMakeSize(clip.width, placement.document.height);
        if (!NSEqualSizes(document.frame.size, docSize)) {
          [document setFrameSize:docSize];
        }
        arrangeFrame(root, placement.frame);
        [rootScroll tile];
        if (NSEqualSizes(clip, rootScroll.contentView.bounds.size)) {
          break;
        }
      }
      // There is no horizontal root document expansion. Preserve vertical
      // position when its viewport changes while resetting any stale x offset.
      const auto origin = rootScroll.contentView.bounds.origin;
      if (origin.x != 0) {
        [rootScroll.contentView scrollToPoint:NSMakePoint(0, origin.y)];
        [rootScroll reflectScrolledClipView:rootScroll.contentView];
      }
      presentOverlays(area);
      // A geometry-changing hover rule must not repeatedly hit-test its own
      // resulting layout. A subsequent real input or external layout can.
      if(!std::exchange(pointerStyleLayout,false))pointerDirty=true;
      [host.window recalculateKeyViewLoop];
    }

    void queueLayout() {
      if (layoutQueued || !host) {
        return;
      }
      layoutQueued = true;
      __weak NSView* expected = host;
      dispatch_async(dispatch_get_main_queue(), ^{
        layoutQueued = false;
        if (expected && expected == host) {
          layoutHost();
        }
      });
    }

    void layout(View&) {
      queueLayout();
    }

    void refreshStyles(int subtree) {
      if(styles->requiresFunctionalRefresh())subtree=0;
      for (auto& [id, v] : views) {
        if (subtree) {
          int p = id;
          while(p && p!=subtree) {
            auto found=views.find(p);
            p=found==views.end()?0:found->second->parent;
          }
          if (!p) {
            continue;
          }
        }
        State state{.disabled = !effective(*v), .checked = v->checked};
        auto next = styles->resolve(id,state);
        auto presentation=styles->resolveUsed(id,state,next);
        if (next == v->style && presentation==v->presentation && !v->rich) {
          continue;
        }
        v->style = std::move(next);v->presentation=std::move(presentation);
        v->border = ios_detail::uniformBorder(v->style);
        if (v->border.mixedSides) {
          styles->warn("AppKit CSS skips mixed-side or non-solid borders");
        }
        if (v->border.outline) {
          styles->warn("AppKit CSS skips outlines");
        }
        applyAppearance(id, *v);
        layout(*v);
      }
      if(!sceneRoot)refreshHost();
    }

    int authoredFocusOwner(NSView* view,std::size_t& link) {
      link=0;
      for(auto* candidate=view;candidate;candidate=candidate.superview) {
        if([candidate isKindOfClass:LBInlineLinkButton.class])link=std::size_t(((LBInlineLinkButton*)candidate).tag)+1;
        if([candidate isKindOfClass:LBMacFlippedView.class]) {
          const int handle=((LBMacFlippedView*)candidate).ladybyteHandle;
          const auto found=views.find(handle);
          if(found!=views.end()&&found->second->container==candidate)
            return interactive(handle)?handle:0;
        }
        if(candidate==host)break;
      }
      return 0;
    }

    bool pointerPresented(const View& v) {
      if(!logicalVisible(v)||!v.container.window)return false;
      const auto* modal=topModal();
      bool inside=!modal;
      for(auto* p=&v;p;p=p->parent?&record(p->parent):nullptr) {
        inside|=p==modal;
        if(isOverlayType(p->type)&&(!p->overlayShown||!p->overlay.interactive))return false;
      }
      return inside;
    }

    // Geometric designation is separate from AppKit's responder hit test.
    // It includes native disabled/noninteractive boxes without making them
    // receive events. visibleRect incorporates NSClipView scroll clipping.
    NSView* pointerBox(NSView* v,NSPoint windowPoint) {
      if(!v||v.hidden||[v isKindOfClass:LBMacForcedFocusView.class]||!NSPointInRect([v convertPoint:windowPoint fromView:nil],v.visibleRect))return nil;
      if([v isKindOfClass:LBInlineLinkButton.class]) {
        // An anchor can wrap into disjoint lines; its bounding union is
        // not a hit region. Use the same CoreText fragments as activation.
        const auto local=[v convertPoint:windowPoint fromView:nil];
        bool hit=false;
        for(NSValue* fragment in ((LBInlineLinkButton*)v).fragments)
          if(NSPointInRect(local,fragment.rectValue)){hit=true;break;}
        if(!hit)return nil;
      }
      if([v isKindOfClass:LBMacFlippedView.class]) {
        auto found=views.find(((LBMacFlippedView*)v).ladybyteHandle);
        if(found!=views.end()&&found->second->container==v&&isOverlayType(found->second->type)&&
           !found->second->overlay.interactive)return nil;
      }
      for(NSView* child in v.subviews.reverseObjectEnumerator)
        if(auto* hit=pointerBox(child,windowPoint))return hit;
      return v;
    }

    int pointerOwnerAt(NSPoint point,std::size_t& link,std::size_t& inlineNode) {
      link=inlineNode=0;
      for(auto* candidate=pointerBox(host,point);candidate;candidate=candidate.superview) {
        if([candidate isKindOfClass:LBLinkTextField.class])
          inlineNode=[(LBLinkTextField*)candidate inlineNodeAt:[candidate convertPoint:point fromView:nil]];
        if([candidate isKindOfClass:LBInlineLinkButton.class])
          link=std::size_t(((LBInlineLinkButton*)candidate).tag)+1;
        if([candidate isKindOfClass:LBMacFlippedView.class]) {
          const int handle=((LBMacFlippedView*)candidate).ladybyteHandle;
          const auto found=views.find(handle);
          if(found!=views.end()&&found->second->container==candidate)
            return pointerPresented(*found->second)?handle:0;
        }
        if(candidate==host)break;
      }
      return 0;
    }

    void updateNativePointer() {
      NSView* root=host;
      if(!root||!styles||!styles->requiresPointerRefresh())return;
      NSWindow* window=root.window;
      const NSPoint position=window?window.mouseLocationOutsideOfEventStream:NSZeroPoint;
      const bool present=window.isKeyWindow&&NSPointInRect([root convertPoint:position fromView:nil],root.visibleRect);
      if(!window.isKeyWindow||(NSEvent.pressedMouseButtons&1)==0)primaryPointerOwner=0;
      if(primaryPointerOwner) {
        auto found=views.find(primaryPointerOwner);
        if(found==views.end()||!pointerPresented(*found->second))primaryPointerOwner=0;
      }
      // Also sample at event-loop boundaries: native controls can run their
      // own tracking loop and consume mouse-up before a local monitor.
      if(present!=lastPointerPresent||!NSEqualPoints(position,lastPointerPosition))pointerDirty=true;
      lastPointerPresent=present;lastPointerPosition=position;
      if(pointerDirty) {
        pointerDirty=false;
        pointerHoverOwner=present?pointerOwnerAt(position,pointerHoverLink,pointerHoverInline):0;
      }
      auto found=views.find(pointerHoverOwner);
      if(!present||found==views.end()||!pointerPresented(*found->second))pointerHoverOwner=0;
      if(!pointerHoverOwner)pointerHoverLink=pointerHoverInline=0;
      if(!primaryPointerOwner)primaryPointerLink=primaryPointerInline=0;
      if(styles->pointerState(pointerHoverOwner,primaryPointerOwner,pointerHoverLink,primaryPointerLink,pointerHoverInline,primaryPointerInline)) {
        pointerStyleLayout=true;
        try {refreshStyles();}
        catch(...) {pointerStyleLayout=false;throw;}
        if(!layoutQueued)pointerStyleLayout=false;
      }
    }

    void updateNativeFocus() {
      NSView* root=host;
      if(!root||!styles||!styles->requiresFocusRefresh())return;
      NSWindow* window=root.window;
      if(!window.isKeyWindow) {
        if(styles->focus(0,false))refreshStyles();
        return;
      }
      NSResponder* responder=window.firstResponder;
      int owner=0;
      std::size_t link=0;
      bool textEditing=false;
      if([responder isKindOfClass:NSTextView.class]&&((NSTextView*)responder).isFieldEditor) {
        // AppKit shares one field editor across NSTextFields; map it back
        // to the current native control instead of its temporary superview.
        for(auto& [id,v]:views) {
          auto* control=accessibilityView(*v);
          if([control isKindOfClass:NSControl.class]&&[(NSControl*)control currentEditor]==responder&&interactive(id)) {
            owner=id;textEditing=true;break;
          }
        }
      } else if([responder isKindOfClass:NSView.class]) {
        owner=authoredFocusOwner((NSView*)responder,link);
        if(owner) {
          const auto type=record(owner).type;
          textEditing=type==Type::TextInput||type==Type::TextArea||
            (type==Type::SpinBox&&[responder isKindOfClass:NSTextField.class]);
        }
      }
      if(styles->focus(owner,keyboardFocusOrigin||textEditing,link))refreshStyles();
    }

    void stopFocusObservation() {
      if(focusInputMonitor){[NSEvent removeMonitor:focusInputMonitor];focusInputMonitor=nil;}
      if(pointerTrackingArea)[host removeTrackingArea:pointerTrackingArea];
      pointerTrackingArea=nil;pointerTrackingTarget=nil;
      if(focusObserver){CFRunLoopObserverInvalidate(focusObserver);CFRelease(focusObserver);focusObserver=nullptr;}
      keyboardFocusOrigin=true;
      primaryPointerOwner=pointerHoverOwner=0;primaryPointerLink=pointerHoverLink=primaryPointerInline=pointerHoverInline=0;pointerDirty=true;lastPointerPresent=false;pointerStyleLayout=false;
    }
    void startFocusObservation() {
      stopFocusObservation();
      pointerTrackingTarget=[[LBMacPointerTracking alloc] init];
      pointerTrackingTarget.changed=^{pointerDirty=true;};
      pointerTrackingArea=[[NSTrackingArea alloc] initWithRect:NSZeroRect
        options:NSTrackingMouseEnteredAndExited|NSTrackingMouseMoved|NSTrackingActiveInKeyWindow|NSTrackingInVisibleRect
        owner:pointerTrackingTarget userInfo:nil];
      [host addTrackingArea:pointerTrackingArea];
      focusInputMonitor=[NSEvent addLocalMonitorForEventsMatchingMask:
        NSEventMaskKeyDown|NSEventMaskLeftMouseDown|NSEventMaskRightMouseDown|NSEventMaskOtherMouseDown|
        NSEventMaskLeftMouseUp|NSEventMaskMouseMoved|NSEventMaskLeftMouseDragged|NSEventMaskScrollWheel
        handler:^NSEvent*(NSEvent* event){
          if(event.window==host.window) {
            switch(event.type) {
              case NSEventTypeKeyDown:keyboardFocusOrigin=true;break;
              case NSEventTypeLeftMouseDown:
                keyboardFocusOrigin=false;pointerDirty=true;
                if(styles&&styles->requiresPointerRefresh()) {
                  try {primaryPointerOwner=pointerOwnerAt(event.locationInWindow,primaryPointerLink,primaryPointerInline);}
                  catch(...) {primaryPointerOwner=0;}
                }
                break;
              case NSEventTypeRightMouseDown:case NSEventTypeOtherMouseDown:
                keyboardFocusOrigin=false;pointerDirty=true;break;
              case NSEventTypeLeftMouseUp:primaryPointerOwner=0;pointerDirty=true;break;
              default:pointerDirty=true;break;
            }
          }
          return event;
        }];
      focusObserver=CFRunLoopObserverCreateWithHandler(kCFAllocatorDefault,kCFRunLoopBeforeWaiting,true,0,
        ^(CFRunLoopObserverRef,CFRunLoopActivity){
          try {updateNativeFocus();updateNativePointer();}
          catch(const std::exception& e){NSLog(@"Ladybyte input style: %s",e.what());}
        });
      if(focusObserver)CFRunLoopAddObserver(CFRunLoopGetMain(),focusObserver,kCFRunLoopCommonModes);
    }

    int structuralRefreshRoot(int parent) {
      if(!styles->requiresStructuralRefresh())return parent;
      auto found=views.find(parent);
      return found!=views.end()&&found->second->parent?found->second->parent:parent;
    }

    void place(int id, int parent, std::size_t index) {
      auto& v = record(id);
      const int oldParent=v.parent;
      if (parent) {
        auto& p = record(parent);
        if (!panel(p.type)) {
          throw std::logic_error("Expected an AppKit panel parent");
        }
        if (v.parent == parent) {
          auto found = std::ranges::find(p.children, id);
          if (found != p.children.end()) {
            if (index >= p.children.size()) {
              throw std::logic_error("Invalid AppKit child index");
            }
            if (std::size_t(found - p.children.begin()) != index) {
              // Reorder only the logical positions, preserving the native
              // editor/button and its first responder during a keyed move.
              p.children.erase(found);
              p.children.insert(p.children.begin() + index, id);
              if(styles->place(id,parent,index))refreshStyles(styles->requiresSiblingRefresh()?parent:id);
              queueLayout();
            }
            return;
          }
        }
        detach(id, v);
        if (index > p.children.size()) {
          throw std::logic_error("Invalid AppKit child index");
        }
        p.children.insert(p.children.begin() + index, id);
        v.parent = parent;
        v.container.hidden=!localVisible(v)||isTableMetadata(v.type);
        arrange(id);
      } else {
        if (sceneRoot == id) {
          return;
        }
        NSView* view = host;
        if (!view) {
          throw std::logic_error("AppKit host not connected");
        }
        detach(id, v);
        [document addSubview:v.container];
        sceneRoot = id;
      }
      if(styles->place(id,parent,index)) {
        const bool siblings=styles->requiresSiblingRefresh();
        if(siblings&&oldParent&&oldParent!=parent)refreshStyles(structuralRefreshRoot(oldParent));
        refreshStyles(siblings&&parent?structuralRefreshRoot(parent):id);
      }
      // Placement also determines the system toolbar bezel; sync even when CSS is equal.
      applyAppearance(id, v);
      layout(v);
      projectEnabled();
    }

    void projectToggle(View& v) {
      if (v.type == Type::Switch) {
        ((NSSwitch*)v.control).state = v.checked ? NSControlStateValueOn : NSControlStateValueOff;
      } else {
        auto* button=(NSButton*)v.control;
        if(v.type==Type::CheckBox)button.allowsMixedState=v.indeterminate;
        button.state=v.indeterminate?NSControlStateValueMixed:
          v.checked?NSControlStateValueOn:NSControlStateValueOff;
      }
    }

    void projectRange(View& v) {
      const double fraction = ios_detail::fraction(v.range, v.value);
      if (v.type == Type::Slider) {
        ((NSSlider*)v.control).doubleValue = fraction;
      } else {
        if (v.type == Type::Meter) {
          auto* gauge = (NSLevelIndicator*)v.content;
          gauge.minValue = v.range.minimum;
          gauge.maxValue = v.range.maximum;
          gauge.doubleValue = v.value;
        } else {
          auto* progress=(LBMacProgress*)v.content;
          // Stop the existing animation before changing the native mode.
          if(progress.indeterminate!=v.indeterminate) {
            if(!v.indeterminate)[progress stopAnimation:nil];
            progress.indeterminate=v.indeterminate;
          }
          if(!v.indeterminate)progress.doubleValue=fraction;
          [progress refreshAnimation];
        }
      }
    }

    void sliderEvent(int id, bool commit) {
      auto found = views.find(id);
      if (found == views.end() || !effective(*found->second)) {
        return;
      }
      auto& v = *found->second;
      auto event = v.gesture.event(v.range,
        v.value,
        static_cast<float>(((NSSlider*)v.control).doubleValue),
        commit);
      if (event) {
        handleEvent(id, event->code, event->value);
        declarative::update();
      }
      if (auto current = views.find(id); current != views.end()) {
        projectRange(*current->second);
      }
    }

    void activate(int id) {
      auto found = views.find(id);
      if (found == views.end()) {
        return;
      }
      auto& v = *found->second;
      if (v.dropdown) {
        [v.dropdown toggle];
        return;
      }
      if (v.type == Type::Slider) {
        sliderEvent(id, !((LBMacSlider*)v.control).trackingPointer);
        return;
      }
      if (v.type == Type::ColorPicker || v.type == Type::DatePicker) {
        if (!effective(v)) return;
        if (v.type == Type::ColorPicker) {
          auto* c = [((NSColorWell*)v.control).color colorUsingColorSpace:NSColorSpace.sRGBColorSpace];
          if (c) handleEvent(id,13,detail::colorNumber({
            channelByte(c.redComponent), channelByte(c.greenComponent),
            channelByte(c.blueComponent), channelByte(c.alphaComponent)}));
        } else {
          handleEvent(id,12,civilNumber(((NSDatePicker*)v.control).dateValue));
        }
        declarative::update();
        queueLayout();
        return;
      }
      if (effective(v)) {
        handleEvent(id, v.type==Type::Summary?17:0, 0);
        declarative::update();
      }
      if (auto current = views.find(id); current != views.end() && toggle(current->second->type)) {
        projectToggle(*current->second);
      }
    }

    NSString* imagePath(const std::string& uri) {
      NSString* relative = assets[stringValue(uri)];
      return relative ? [NSBundle.mainBundle.resourcePath stringByAppendingPathComponent:relative]
                      : nil;
    }

    void report(std::string_view message) {
      reset();
      NSView* view = host;
      if (!view) {
        return;
      }
      errorView = [NSTextField wrappingLabelWithString:stringValue(message)];
      errorView.translatesAutoresizingMaskIntoConstraints = NO;
      [view addSubview:errorView];
      [NSLayoutConstraint activateConstraints:@[
        [errorView.leadingAnchor constraintEqualToAnchor:view.leadingAnchor constant:16],
        [errorView.trailingAnchor constraintEqualToAnchor:view.trailingAnchor constant:-16],
        [errorView.topAnchor constraintEqualToAnchor:view.topAnchor constant:-16]
      ]];
      NSLog(@"Ladybyte: %@", errorView.stringValue);
    }
  }  // namespace

  int createWidget(Type type) {
    mainThread();
    if (!host || !styles) {
      throw std::logic_error("AppKit host not connected");
    }
    if (!appkit_detail::supports(type)) {
      throw std::invalid_argument("Widget not yet implemented on AppKit; use --backend sdl");
    }
    if (serial == std::numeric_limits<int>::max()) {
      throw std::overflow_error("AppKit widget handle limit");
    }
    const int id = ++serial;
    auto v = std::make_unique<View>();
    v->type = type;
    v->container = [[LBMacFlippedView alloc] init];
    ((LBMacFlippedView*)v->container).ladybyteHandle=id;
    if (isTableMetadata(type)) v->container.hidden=YES;
    v->surface = [[LBMacFlippedView alloc] init];
    if (panel(type)) {
      v->orientation = type == Type::Toolbar ? Orientation::Horizontal : Orientation::Vertical;
      v->content = [[LBMacFlippedView alloc] init];
    } else if ((type == Type::Label || isTextBlock(type))) {
      LBLinkTextField* label = [[LBLinkTextField alloc] initWithFrame:NSZeroRect];
      label.editable = NO; label.selectable = NO; label.bezeled = NO;
      label.bordered = NO; label.textColor = NSColor.labelColor;
      label.lineBreakMode = NSLineBreakByWordWrapping;
      label.drawsBackground = NO; label.font = [NSFont systemFontOfSize:NSFont.systemFontSize];
      label.cell.wraps = YES; label.cell.usesSingleLineMode = NO;
      label.maximumNumberOfLines = 0;
      label.linksEnabled = YES;
      label.linkAction = ^(NSInteger index){ handleEvent(id,10,index); };
      v->caption = label;
      if (isHeading(type))
        v->caption.font = [NSFont boldSystemFontOfSize:v->caption.font.pointSize * headingScale(type)];
      if (type == Type::Pre)
        v->caption.font = [NSFont monospacedSystemFontOfSize:v->caption.font.pointSize weight:NSFontWeightRegular];
      if (type == Type::Br) [v->caption setAccessibilityElement:NO];
      v->content = v->caption;
      v->defaultFont = v->caption.font;
      v->defaultText = v->caption.textColor;
    } else if (type == Type::Button || type == Type::FileInput || type==Type::Summary || type == Type::CheckBox || type == Type::RadioButton) {
      // Leave system bezel/material defaults alone, allowing the linked
      // macOS SDK and current system appearance to choose native styling.
      NSButton* button = type == Type::CheckBox
        ? [NSButton checkboxWithTitle:@"" target:nil action:nullptr]
        : type == Type::RadioButton ? [NSButton radioButtonWithTitle:@"" target:nil action:nullptr]
                                    : [NSButton buttonWithTitle:@"" target:nil action:nullptr];
      v->control = button;
      v->content = button;
      v->defaultFont = button.font;
      v->defaultBordered = button.bordered;
      v->defaultBezel = button.bezelStyle;
      v->defaultTint = button.contentTintColor;
    } else if (type == Type::Switch) {
      NSSwitch* control = [[NSSwitch alloc] init];
      v->control = control;
      v->caption = [NSTextField labelWithString:@""];
      v->defaultFont = v->caption.font;
      v->defaultText = v->caption.textColor;
      NSStackView* stack = [NSStackView stackViewWithViews:@[v->caption, control]];
      stack.orientation = NSUserInterfaceLayoutOrientationHorizontal;
      stack.alignment = NSLayoutAttributeCenterY;
      stack.spacing = 6;
      v->content = stack;
    } else if (type == Type::Slider) {
      LBMacSlider* slider = [[LBMacSlider alloc] init];
      slider.minValue = 0;
      slider.maxValue = 1;
      slider.continuous = YES;
      slider.begin = ^{
        if (auto f = views.find(id); f != views.end()) {
          f->second->gesture.reset();
        }
      };
      slider.commit = ^{
        sliderEvent(id, true);
      };
      v->control = slider;
      v->content = slider;
      v->defaultTrack = slider.trackFillColor;
    } else if (type == Type::Meter) {
      NSLevelIndicator* meter = [[NSLevelIndicator alloc] init];
      meter.levelIndicatorStyle = NSLevelIndicatorStyleContinuousCapacity;
      meter.minValue = 0;
      meter.maxValue = 1;
      meter.doubleValue = 0;
      meter.editable = NO;
      meter.warningValue = 1;
      meter.criticalValue = 1;
      v->defaultMeterFill=meter.fillColor;v->defaultMeterWarning=meter.warningFillColor;
      v->defaultMeterCritical=meter.criticalFillColor;
      v->content = meter;
    } else if (type == Type::ProgressBar) {
      NSProgressIndicator* progress = [[LBMacProgress alloc] init];
      progress.style = NSProgressIndicatorStyleBar;
      progress.indeterminate = NO;
      progress.minValue = 0;
      progress.maxValue = 1;
      progress.doubleValue = 0;
      v->content = progress;
    } else if (type == Type::SpinBox) {
      v->spin = [[LBMacSpinBox alloc] initWithAction:^(int event, double value) {
        if (!interactive(id)) return;
        handleEvent(id, event, value);
        declarative::update();
        queueLayout();
      }];
      [v->spin setRangeStateAction:^(RangeConstraintState state) {
        if(!styles||!views.contains(id))return;
        if(styles->rangeState(id,state)&&styles->requiresControlStateRefresh())
          dispatch_async(dispatch_get_main_queue(),^{if(styles)refreshStyles();});
      }];
      v->content = v->spin.view;
    } else if (type == Type::ColorPicker) {
      NSColorWell* picker = [[NSColorWell alloc] init];
      v->control = picker;
      v->content = picker;
    } else if (type == Type::DatePicker) {
      NSDatePicker* picker = [[NSDatePicker alloc] init];
      picker.datePickerStyle = NSTextFieldAndStepperDatePickerStyle;
      picker.datePickerElements = NSYearMonthDayDatePickerElementFlag;
      picker.calendar = civilCalendar();
      picker.timeZone = picker.calendar.timeZone;
      picker.minDate = civilDate(10101);
      picker.maxDate = civilDate(99991231);
      v->control = picker;
      v->content = picker;
    } else if (type == Type::TextInput || type == Type::TextArea) {
      v->editor = [[LBMacEditor alloc] initWithMultiline:type == Type::TextArea
                                                  action:^(int event) {
                                                    if (!interactive(id)) {
                                                      return;
                                                    }
                                                    handleEvent(id, event, 0);
                                                    declarative::update();
                                                    queueLayout();
                                                  }];
      [v->editor setSuggestionAction:^(int index) {
        if (!interactive(id)) return;
        handleEvent(id, 11, index);
        declarative::update();
        queueLayout();
      }];
      [v->editor setDisplayedEmptyAction:^(BOOL empty) {
        if(!styles||!views.contains(id))return;
        if(styles->editorState(id,"displayedEmpty",{},empty)&&styles->requiresControlStateRefresh())
          dispatch_async(dispatch_get_main_queue(),^{if(styles)refreshStyles();});
      }];
      v->content = v->editor.view;
    } else if (type == Type::ComboBox || type == Type::Select) {
      v->dropdown = [[LBMacDropdown alloc] initWithAction:^(int index) {
        if (!interactive(id)) {
          return;
        }
        handleEvent(id, 6, index);
        declarative::update();
        queueLayout();
      }];
      v->control = v->dropdown.view;
      v->defaultFont = v->dropdown.view.font;
      v->defaultBordered = v->dropdown.view.bordered;
      [v->dropdown setOpenAction:^(BOOL open) {
        if(!styles||!views.contains(id))return;
        if(styles->attributeFlag(id,"pickerOpen",open)&&styles->requiresControlStateRefresh())
          dispatch_async(dispatch_get_main_queue(),^{if(styles)refreshStyles();});
      }];
      v->content = v->dropdown.view;
    } else if (isRuleType(type)) {
      NSBox* separator = [[NSBox alloc] init];
      separator.boxType = NSBoxSeparator;
      v->content = separator;
    } else if (type == Type::Canvas) {
      LBCanvasView* canvas = [[LBCanvasView alloc] init];
      canvas.canvasId = id;
      v->content=canvas;
    } else if ((type == Type::Image || type == Type::Picture)) {
      LBMacImage* image = [[LBMacImage alloc] init];
      image.imageScaling = NSImageScaleProportionallyUpOrDown;
      v->content = image;
    } else {
      v->content = [[NSView alloc] init];
    }
    if (v->control) {
      v->action = [[LBMacAction alloc] init];
      v->action.invoke = ^{
        activate(id);
      };
      v->control.target = v->action;
      v->control.action = @selector(activate:);
    }
    [v->container addSubview:v->surface];
    [v->surface addSubview:v->content];
    if (type == Type::Li) {
      v->listMarker = [NSTextField labelWithString:@""];
      [v->listMarker setAccessibilityElement:NO];
      v->listMarker.hidden = YES;
      [v->surface addSubview:v->listMarker];
    }
    if (isList(type) || type == Type::Dl) [v->content setAccessibilityRole:NSAccessibilityListRole];
    auto& result = *v;
    views.emplace(id, std::move(v));
    const auto nativeFontSize=result.defaultFont?std::optional(float(result.defaultFont.pointSize)):std::nullopt;
    styles->add(id,type,nativeFontSize);
    try {
      layout(result);
      refreshStyles(id);
    } catch (...) {
      removeWidget(id);
      throw;
    }
    return id;
  }

  void removeWidget(int id) noexcept {
    try {
      mainThread();
      auto found = views.find(id);
      if (found == views.end()) {
        return;
      }
      disconnect(*found->second);
      const int parent=found->second->parent;
      detach(id,*found->second);
      views.erase(found);
      if(styles) {
        styles->remove(id);
        if(parent&&styles->requiresSiblingRefresh())refreshStyles(structuralRefreshRoot(parent));
      }
    } catch (...) {
    }
  }

  bool interactive(int id) {
    mainThread();
    auto f = views.find(id);
    return f != views.end() && effective(*f->second);
  }
  bool captureCanvasPointer(int id) {
    auto found=views.find(id);
    if(found==views.end() || found->second->type!=Type::Canvas || !interactive(id)) return false;
    auto* canvas=(LBCanvasView*)found->second->content;
    if(!((NSEvent.pressedMouseButtons&1)!=0))return false;
    [canvas lbCapture];return true;
  }


  bool hasImage(const std::string& uri) {
    mainThread();
    NSString* path = imagePath(uri);
    return path && [NSFileManager.defaultManager fileExistsAtPath:path];
  }

  bool selectOpen(int id) {
    mainThread();
    return record(id).dropdown.open;
  }

  FileSelectionResult takeFiles(int id) {
    mainThread();
    auto& v=record(id);
    return std::exchange(v.fileResult,std::optional<SelectedFiles>{});
  }

  std::string readText(int id) {
    mainThread();
    auto* editor = record(id).editor;
    if (!editor) {
      throw std::logic_error("Not an AppKit text editor");
    }
    return [editor readText];
  }

  std::size_t countGraphemes(std::string_view value) {
    mainThread();
    NSString* string = stringValue(value);
    __block std::size_t result = 0;
    [string enumerateSubstringsInRange:NSMakeRange(0, string.length)
                               options:NSStringEnumerationByComposedCharacterSequences
      | NSStringEnumerationSubstringNotRequired
                            usingBlock:^(NSString*, NSRange, NSRange, BOOL*) {
                              ++result;
                            }];
    return result;
  }

  bool systemDark() {
    mainThread();
    NSString* appearance = [host.effectiveAppearance bestMatchFromAppearancesWithNames:
      @[NSAppearanceNameAqua, NSAppearanceNameDarkAqua]];
    return [appearance isEqualToString:NSAppearanceNameDarkAqua];
  }

  void applyTheme(std::optional<ThemeTokens> tokens,std::optional<ThemeTokens> light,std::optional<ThemeTokens> dark) {
    mainThread();
    if (!styles || !host) throw std::logic_error("Theme host not connected");
    styles->setThemeTokens(std::move(tokens),std::move(light),std::move(dark));
    refreshStyles();
  }

  void apply(int id, const char* operation, const std::string& data, double number) {
    mainThread();
    std::string_view op(operation);
    if (op=="overlayRefresh") {queueLayout();return;}
    if (op == "language") {
      if(styles->language(id,number ? std::optional<std::string>{data} : std::nullopt))
        refreshStyles();
      return;
    }
    if (op == "direction") {
      auto value = data.empty() ? std::optional<Direction>{} : std::optional(
        data == "rtl" ? Direction::RightToLeft : Direction::LeftToRight);
      if (styles->direction(id, value)) {
        // Parent cross-axis alignment affects children even if they override
        // the inherited direction, so refresh the whole tree.
        refreshStyles();
      }
      return;
    }
    if (op == "validateRichCss") { (void)detail::parseRichDeclarations(data); return; }
    if (op == "validateCss") {
      if (styles) {
        styles->validateInline(data);
      } else {
        ios_detail::StyleTree validation({}, {}, {});
        validation.validateInline(data);
      }
      return;
    }
    if (!id) {
      static std::vector<document::StyleSheet> pendingHead;
      if (op == "headBegin") { pendingHead.clear(); return; }
      if (op == "headStyle" || op == "headLink") {
        pendingHead.push_back({op == "headLink", data}); return;
      }
      if (op == "headTitle" || op == "headMeta" || op == "headIcon") return;
      if (op == "headCommit") {
        if (!styles) throw std::logic_error("Document stylesheet host not connected");
        styles->setDocumentStyles(pendingHead);
        pendingHead.clear();
        refreshStyles();
        return;
      }

      if (op == "reset") {
        reset();
      } else if (op == "start") {
        if (!host) {
          throw std::logic_error("AppKit host not connected");
        }
      } else if (op == "error") {
        report(data);
      } else {
        throw std::logic_error("Unknown AppKit root operation");
      }
      return;
    }
    auto& v = record(id);
    if(v.type==Type::Canvas) {
      auto* canvas=(LBCanvasView*)v.content;
      if(op=="canvasInvalidate"){[canvas lbInvalidate];return;}
      if(op=="canvasLayout"){[canvas lbLayout];queueLayout();return;}
      if(op=="canvasCapture"){[canvas lbCapture];return;}
      if(op=="canvasRelease"){[canvas lbRelease];return;}
    }
    if(v.type==Type::FileInput){
      if(op=="fileAccept"){v.fileOptions.accept=data;return;}
      if(op=="fileMultiple"){v.fileOptions.multiple=number!=0;return;}
      if(op=="fileClear"){++v.fileGeneration;v.fileResult=std::optional<SelectedFiles>{};return;}
      if(op=="fileChoose"){
        if(!host.window){
          v.fileResult=std::unexpected("Open panel is unavailable");handleEvent(id,19,0);return;
        }
        const auto generation=++v.fileGeneration;
        NSOpenPanel* picker=[NSOpenPanel openPanel];
        picker.canChooseFiles=YES;picker.canChooseDirectories=NO;
        picker.allowsMultipleSelection=v.fileOptions.multiple;
        picker.allowedContentTypes=fileContentTypes(v.fileOptions.accept);
        [picker beginSheetModalForWindow:host.window completionHandler:^(NSModalResponse response){
          auto found=views.find(id);
          if(found==views.end()||found->second->fileGeneration!=generation)return;
          found->second->fileResult=response==NSModalResponseOK?acquireFileURLs(picker.URLs):FileSelectionResult(std::optional<SelectedFiles>{});
          handleEvent(id,19,0);declarative::update();queueLayout();
        }];
        return;
      }
    }
    if (op == "place") {
      if (!std::isfinite(number) || number < 0 || std::trunc(number) != number) {
        throw std::invalid_argument("Invalid AppKit placement");
      }
      place(id, std::stoi(data), static_cast<std::size_t>(number));
      return;
    }
    if (op == "css") {
      if (styles->inlineStyle(id, data)) {
        refreshStyles(id);
      }
    } else if (op == "classes") {
      if (styles->classes(id, data)) {
        refreshStyles(styles->requiresSiblingRefresh()&&v.parent?v.parent:id);
      }
    } else if (op == "boundary") {
      if (styles->boundary(id, number != 0)) {
        refreshStyles(id);
      }
    } else if (op == "scope") {
      if (styles->scoped(id, data)) {
        refreshStyles(id);
      }
    } else if (op == "scopeInline") {
      if (styles->scopedInline(id, data)) refreshStyles(id);
    } else if (op == "global") {
      if (styles->global(data)) {
        refreshStyles();
      }
    } else if (op == "finishScope") {
    } else if (op == "id") {
      v.publicId = data;
      [v.container setAccessibilityIdentifier:stringValue(data)];
      [accessibilityView(v) setAccessibilityIdentifier:stringValue(data)];
      if (styles->identity(id, data)) {
        refreshStyles(styles->requiresSiblingRefresh()&&v.parent?v.parent:id);
      }
    } else if(op=="dataAttributes") {
      if(styles->dataAttributes(id,detail::decodeDataAttributes(data))&&styles->requiresAttributeRefresh())
        refreshStyles(styles->requiresSiblingRefresh()&&v.parent?v.parent:id);
    } else if(op=="formName") {
      if(styles->formName(id,data)&&styles->requiresAttributeRefresh())
        refreshStyles(styles->requiresSiblingRefresh()&&v.parent?v.parent:id);
    } else if(op=="buttonRole") {
      if(styles->buttonRole(id,static_cast<ButtonRole>(int(number)))&&styles->requiresControlStateRefresh())refreshStyles();
    } else if(op=="radioGroup") {
      if(styles->radioGroup(id,data)&&styles->requiresControlStateRefresh())refreshStyles();
    } else if (op == "formFocus") {
      NSView* target = accessibilityView(v);
      [target.window makeFirstResponder:target];
    } else if (op == "labelFor" && v.type == Type::Label) {
      LBLinkTextField* label = (LBLinkTextField*)v.caption;
      if (data.empty()) label.associationAction = nil;
      else label.associationAction = ^{ handleEvent(id,14,0); declarative::update(); };
    } else if (op == "name") {
      v.accessible = data;
      accessibility(v);
    } else if (op.starts_with("rich")) {
      if (v.type != Type::Label && !isTextBlock(v.type)) throw std::invalid_argument("Invalid rich text owner");
      if (!receiveRichText(v.richReceiver, op, data, v.rich)) throw std::invalid_argument("Unknown rich text operation");
      if (op == "richCommit") {
        v.text = v.rich->plain();
        const bool richChanged=styles->richText(id,&*v.rich);
        if(richChanged) {
          if(primaryPointerOwner==id)primaryPointerLink=primaryPointerInline=0;
          if(pointerHoverOwner==id){pointerHoverLink=pointerHoverInline=0;pointerDirty=true;}
        }
        const bool textChanged=styles->authoredText(id,!v.rich->nodes().empty());
        if(richChanged&&styles->requiresDirectionRefresh())refreshStyles();
        else if((richChanged&&styles->requiresFunctionalRefresh())||(textChanged&&styles->requiresStructuralRefresh()))
          refreshStyles(v.parent?v.parent:id);
        if(richChanged)refreshStyles(id);
        applyAppearance(id, v);
        accessibility(v);
        layout(v);
      }
    } else if (op == "text") {
      const bool richChanged=styles->richText(id,nullptr);
      if(richChanged) {
        if(primaryPointerOwner==id)primaryPointerLink=primaryPointerInline=0;
        if(pointerHoverOwner==id){pointerHoverLink=pointerHoverInline=0;pointerDirty=true;}
      }
      v.rich.reset();
      v.text = data;
      const bool textChanged=styles->authoredText(id,!data.empty());
      const bool directionChanged=styles->directionText(id,data);
      if((richChanged||directionChanged)&&styles->requiresDirectionRefresh())refreshStyles();
      else if((richChanged&&styles->requiresFunctionalRefresh())||(textChanged&&styles->requiresStructuralRefresh()))
        refreshStyles(v.parent?v.parent:id);
      if(richChanged)refreshStyles(id);
      if (v.caption) {
        v.caption.stringValue = stringValue(data);
        if (v.type == Type::Switch) {
          v.caption.hidden = data.empty();
        }
      }
      applyAppearance(id, v);
      accessibility(v);
      layout(v);
    } else if (op == "checked" && toggle(v.type)) {
      v.checked = number != 0;
      const bool changed=styles->attributeFlag(id,"checked",v.checked);
      if(changed&&styles->requiresControlStateRefresh())refreshStyles();
      else refreshStyles(changed&&styles->requiresAttributeRefresh()&&styles->requiresSiblingRefresh()&&v.parent?v.parent:id);
      projectToggle(v);
    } else if(op=="defaultChecked"&&(v.type==Type::CheckBox||v.type==Type::RadioButton)) {
      if(styles->attributeFlag(id,"defaultChecked",number!=0)&&styles->requiresControlStateRefresh())refreshStyles();
    } else if(op=="indeterminate"&&v.type==Type::CheckBox) {
      v.indeterminate=number!=0;
      const bool changed=styles->attributeFlag(id,"indeterminate",v.indeterminate);
      refreshStyles(changed&&styles->requiresControlStateRefresh()?0:id);
      projectToggle(v);
    } else if(op=="indeterminate"&&v.type==Type::ProgressBar) {
      v.indeterminate=number!=0;
      const bool changed=styles->attributeFlag(id,"indeterminate",v.indeterminate);
      projectRange(v);
      if(changed&&styles->requiresControlStateRefresh())refreshStyles();
    } else if (op == "columnSpan") {
      detail::validateTableSpan(static_cast<int>(number));
      v.columnSpan=static_cast<int>(number);
      layout(v);
    } else if (op == "headerScope") {
      // Native semantic identity is retained; no emulated screen-reader table grid.
    } else if(op=="disclosureOpen") {
      if(v.type!=Type::Details)throw std::invalid_argument("Expected Details");
      v.disclosureOpen=number!=0;
      styles->attributeFlag(id,"open",v.disclosureOpen);
      for(auto child:v.children) {
        auto& current=record(child);
        current.container.hidden=!localVisible(current)||isTableMetadata(current.type);
        arrange(child);
      }
      projectEnabled();
      // The summary's indicator must refresh even if its computed CSS is unchanged.
      for(auto child:v.children)if(record(child).type==Type::Summary)applyAppearance(child,record(child));
      queueLayout();
    } else if(op=="overlayOptions") {
      v.overlay=detail::decodeOverlay(data);
      if(styles->attributeFlag(id,"modal",v.overlay.modal)&&styles->requiresControlStateRefresh())refreshStyles();
      queueLayout();
    } else if(op=="overlayRaise") {v.overlayOrder=++overlaySerial;queueLayout();
    } else if (op == "visible") {
      if (v.visible != (number != 0)) {
        v.visible = number != 0;
        styles->attributeFlag(id,"visible",v.visible);
        v.container.hidden = !localVisible(v) || isTableMetadata(v.type);
        arrange(id);
        layout(v);
        if (sceneRoot == id) {
          refreshHost();
        }
        projectEnabled();
      }
    } else if (op == "enabled") {
      v.enabled = number != 0;
      styles->attributeFlag(id,"enabled",v.enabled);
      projectEnabled();
    } else if (op == "source" && (v.type == Type::Image || v.type == Type::Picture)) {
      if (v.source == data) {
        return;
      }
      NSImage* image =
        data.empty() ? nil : [[NSImage alloc] initWithContentsOfFile:imagePath(data)];
      if (!data.empty() && !image) {
        throw std::invalid_argument("Unable to decode image " + data);
      }
      ((NSImageView*)v.content).image = image;
      v.source = data;
      layout(v);
    } else if (op == "alt" && (v.type == Type::Image || v.type == Type::Picture)) {
      v.alt = data;
      accessibility(v);
    } else if (op == "imageFit" && (v.type == Type::Image || v.type == Type::Picture)) {
      auto* image = (LBMacImage*)v.content;
      image.cover = static_cast<ImageFit>(static_cast<int>(number)) == ImageFit::Cover;
      switch (static_cast<ImageFit>(static_cast<int>(number))) {
        case ImageFit::Natural:
          image.imageScaling = NSImageScaleNone;
          break;
        case ImageFit::Stretch:
          image.imageScaling = NSImageScaleAxesIndependently;
          break;
        case ImageFit::Contain:
        case ImageFit::Cover:
          image.imageScaling = NSImageScaleProportionallyUpOrDown;
          break;
      }
      [image setNeedsDisplay:YES];
    } else if (op == "orientation" && panel(v.type)) {
      auto direction = static_cast<Orientation>(static_cast<int>(number));
      if (direction == v.orientation) {
        return;
      }
      v.orientation = direction;
      layout(v);
    } else if (op == "spacing" && panel(v.type)) {
      v.spacing = static_cast<float>(number);
      layout(v);
    } else if (op == "separatorAxis" && isRuleType(v.type)) {
      v.orientation = static_cast<Orientation>(static_cast<int>(number));
      layout(v);
    } else if (op == "pickerValue" && v.type == Type::ColorPicker) {
      ((NSColorWell*)v.control).color = color(detail::colorFromNumber(static_cast<std::uint32_t>(number)));
    } else if (op == "pickerValue" && v.type == Type::DatePicker) {
      ((NSDatePicker*)v.control).dateValue = civilDate(static_cast<int>(number));
    } else if (v.spin && (op == "min" || op == "max" || op == "step" || op == "value" || op == "spinRestore")) {
      [v.spin apply:op number:number];
      layout(v);
    } else if ((v.type == Type::Slider || v.type == Type::ProgressBar || v.type == Type::Meter)
      && (op == "min" || op == "max" || op == "step" || op == "value")) {
      if (op == "min") {
        v.range.minimum = number;
      } else if (op == "max") {
        v.range.maximum = number;
      } else if (op == "step") {
        v.range.step = number;
      } else {
        v.value = number;
        projectRange(v);
      }
    } else if (v.dropdown
      && (op == "optionsBegin" || op == "option" || op == "optionValue" || op == "optionsGroup" || op == "optionsGroupEnd" || op == "optionsCommit"
        || op == "selectedIndex")) {
      [v.dropdown apply:op data:data number:number];
      if (op == "optionsCommit" || op == "selectedIndex") {
        layout(v);
      }
    } else if ((op == "validationState" || op == "validationInteracted") && v.editor) {
      if(styles->editorState(id,op,data,number)&&styles->requiresControlStateRefresh())refreshStyles();
    } else if (v.editor
      && (op == "suggestionsBegin" || op == "suggestion" || op == "suggestionLabel" || op == "suggestionsCommit" || op == "textValue" || op == "syncTextValue" || op == "restoreTextValue"
        || op == "cancelComposition" || op == "placeholder" || op == "readOnly" || op == "password"
        || op == "inputKind" || op == "required"
        || op == "wrap" || op == "acceptTab" || op == "acceptEnter" || op == "selection")) {
      [v.editor apply:op data:data number:number];
      bool directionChanged=false;
      if(op=="textValue"||op=="syncTextValue"||op=="restoreTextValue")
        directionChanged=styles->directionText(id,data);
      else if(op=="password")directionChanged=styles->directionPassword(id,number!=0);
      const bool authoredEditorChanged=styles->editorState(id,op,data,number);
      // The native editor can ignore a committed snapshot during IME; use
      // the actual displayed emptiness, including marked text.
      const bool displayedChanged=styles->editorState(id,"displayedEmpty",{},v.editor.displayedValueEmpty);
      const bool editorChanged=authoredEditorChanged||displayedChanged;
      if((directionChanged&&styles->requiresDirectionRefresh())||
         (editorChanged&&(styles->requiresControlStateRefresh()||styles->requiresAttributeRefresh())))refreshStyles();
      if (op == "placeholder") {
        v.placeholder = data;
        accessibility(v);
      }
      // Password mode can replace the field with a native secure field.
      if (op == "password") {
        [accessibilityView(v) setAccessibilityIdentifier:stringValue(v.publicId)];
        accessibility(v);
      }
      layout(v);
    } else {
      auto previous = v.box;
      if (op == "expand") {
        v.box.expand = number != 0;
      } else if (op == "align") {
        v.box.align = static_cast<Align>(static_cast<int>(number));
      } else if (op == "minWidth") {
        v.box.limits.min.width = static_cast<float>(number);
      } else if (op == "minHeight") {
        v.box.limits.min.height = static_cast<float>(number);
      } else if (op == "maxWidth") {
        v.box.limits.max.width = static_cast<float>(number);
      } else if (op == "maxHeight") {
        v.box.limits.max.height = static_cast<float>(number);
      } else if (op == "marginTop") {
        v.box.margin.top = static_cast<float>(number);
      } else if (op == "marginRight") {
        v.box.margin.right = static_cast<float>(number);
      } else if (op == "marginBottom") {
        v.box.margin.bottom = static_cast<float>(number);
      } else if (op == "marginLeft") {
        v.box.margin.left = static_cast<float>(number);
      } else {
        throw std::logic_error("Unsupported AppKit operation: " + std::string(op));
      }
      if (previous != v.box) {
        layout(v);
      }
    }
  }
}  // namespace ladybyte::ui::portable_detail

namespace ladybyte::ui::appkit_detail {
  void bindHost(NSView* view, NSDictionary* paths, NSArray<NSString*>* globals) {
    using namespace portable_detail;
    mainThread();
    if (!view || host) {
      throw std::logic_error("AppKit supports one active window");
    }
    std::vector<std::string> uris;
    for (NSString* uri in globals) {
      NSData* bytes = [uri dataUsingEncoding:NSUTF8StringEncoding allowLossyConversion:NO];
      if (!bytes || !bytes.length) {
        throw std::invalid_argument("Invalid global stylesheet URI");
      }
      uris.emplace_back(static_cast<const char*>(bytes.bytes), bytes.length);
    }
    auto next = std::make_unique<ios_detail::StyleTree>(
      [paths](const std::string& uri) {
        NSString* relative = paths[stringValue(uri)];
        if (![relative hasSuffix:@".css"]) {
          throw std::invalid_argument("Unknown stylesheet " + uri);
        }
        NSData* bytes = [NSData dataWithContentsOfFile:[NSBundle.mainBundle.resourcePath
                                                         stringByAppendingPathComponent:relative]];
        if (!bytes) {
          throw std::invalid_argument("Unable to read stylesheet " + uri);
        }
        if (!bytes.length) {
          return std::string{};
        }
        return std::string(static_cast<const char*>(bytes.bytes), bytes.length);
      },
      [](const std::string& warning) {
        NSLog(@"Ladybyte: %@", stringValue(warning));
      },
      uris,float(NSFont.systemFontSize));
    next->setFontMetricLookup([](int handle,const BasicCssStyle& appearance,float size) {
      NSFont* original=nil;
      if(auto found=views.find(handle);found!=views.end())original=found->second->defaultFont;
      auto face=appearance;face.fontSize=size;
      NSFont* font=styledFont(original,face);
      auto measured=appleFontMetrics((__bridge CFStringRef)font.fontName,font.pointSize);
      if(font.xHeight>0)measured.xHeight=float(font.xHeight);
      if(font.capHeight>0)measured.capHeight=float(font.capHeight);
      return detail::cssFontMetrics(measured,size);
    });
    next->setForegroundLookup([](int handle,const BasicCssStyle& appearance)->std::optional<Color> {
      NSColor* native=NSColor.labelColor;
      NSAppearance* nativeAppearance=NSAppearance.currentAppearance;
      if(auto found=views.find(handle);found!=views.end()) {
        auto& v=*found->second;
        nativeAppearance=v.container.effectiveAppearance;
        if(v.defaultText)native=v.defaultText;
        else if(v.editor&&v.editor.defaultColor)native=v.editor.defaultColor;
        else if(v.control)native=NSColor.controlTextColor;
      }
      NSAppearance* preferredAppearance=host?host.effectiveAppearance:NSAppearance.currentAppearance;
      const bool preferred=[[preferredAppearance bestMatchFromAppearancesWithNames:@[NSAppearanceNameAqua,NSAppearanceNameDarkAqua]] isEqualToString:NSAppearanceNameDarkAqua];
      const bool used=appearance.colorScheme?appearance.colorScheme->usedDark(preferred).value_or(preferred):preferred;
      nativeAppearance=[NSAppearance appearanceNamed:(used?NSAppearanceNameDarkAqua:NSAppearanceNameAqua)];
      __block NSColor* rgb=nil;
      if(@available(macOS 11.0,*)) {
        if(nativeAppearance)[nativeAppearance performAsCurrentDrawingAppearance:^{rgb=[native colorUsingColorSpace:NSColorSpace.sRGBColorSpace];}];
        else rgb=[native colorUsingColorSpace:NSColorSpace.sRGBColorSpace];
      } else rgb=[native colorUsingColorSpace:NSColorSpace.sRGBColorSpace];
      if(!rgb)return {};
      auto byte=[](CGFloat v){return std::uint8_t(std::round(std::clamp(double(v),0.,1.)*255));};
      return Color{byte(rgb.redComponent),byte(rgb.greenComponent),byte(rgb.blueComponent),byte(rgb.alphaComponent)};
    });
    next->setPreferredDarkLookup([] {
      NSAppearance* appearance=host?host.effectiveAppearance:NSAppearance.currentAppearance;
      return [[appearance bestMatchFromAppearancesWithNames:@[NSAppearanceNameAqua,NSAppearanceNameDarkAqua]] isEqualToString:NSAppearanceNameDarkAqua];
    });
    next->setReducedMotionLookup([]()->std::optional<bool> {
      if(@available(macOS 10.12,*))return bool(NSWorkspace.sharedWorkspace.accessibilityDisplayShouldReduceMotion);
      return {};
    });
    nativeInputCapabilities=readMacInputCapabilities();
    next->setInputCapabilitiesLookup([] {return nativeInputCapabilities;});
    nativeAccessibilityPreferences=readAppleAccessibilityPreferences();
    next->setAccessibilityPreferencesLookup([] {return nativeAccessibilityPreferences;});
    next->setReducedDataLookup([]()->std::optional<bool> {
      auto* window=host?host.window:nil;
      if(!window||!window.isVisible||window.isMiniaturized)return {};
      return nativeDataObservation.preference();
    });
    next->setOutputCapabilitiesLookup([] {
      NSWindow* window=host?host.window:nil;
      return readMacScreenOutput(window,macScreenIdentity(window));
    });
    // Native controls may have system-owned paint, but authored CSS colors
    // are mapped to the shared SDR sRGB byte representation.
    next->setRendererColorLookup([]{return detail::nativeCssColorCapabilities();});
    // The bridge owns a native widget document, not a script interpreter.
    next->setScriptingLookup([]{return detail::nativeDocumentScripting();});
    // Native widget views use arbitrary spatial positions and font sizes.
    // Do not conflate this with a physical scan claim.
    next->setDisplayCharacteristicsLookup([]{return detail::nativeBitmapDisplayCharacteristics();});
    next->setDisplayModeLookup([] {
      return readMacDisplayMode(host?host.window:nil);
    });
    next->setOverflowCapabilitiesLookup([]()->css::MediaOverflowCapabilities {
      if(!NSThread.isMainThread)return {};
      // The exact bound root scroller and width-constrained document
      // are the UA policy. Never derive this from hasVerticalScroller,
      // the clip/document sizes or an authored overflow declaration.
      NSWindow* window=host?host.window:nil;
      const bool associated=window&&window.contentView==host&&
        rootScroll&&rootScroll.superview==host&&document&&rootScroll.documentView==document;
      return appleRootOverflowCapabilities(AppleRootOverflowModel::WidthConstrainedScroll,associated);
    });
    next->setMediaResolutionLookup([]()->std::optional<double> {
      NSWindow* window=host?host.window:nil;
      if(!window)return {};
      const auto scale=window.backingScaleFactor;
      return scale>0?std::optional<double>{double(scale)}:std::nullopt;
    });
    next->setSystemColorLookup([](int handle,detail::SystemColor role,const BasicCssStyle& appearance)->std::optional<Color> {
      using C=detail::SystemColor;
      NSAppearance* nativeAppearance=host?host.effectiveAppearance:NSAppearance.currentAppearance;
      if(auto found=views.find(handle);found!=views.end())nativeAppearance=found->second->container.effectiveAppearance;
      NSAppearance* preferredAppearance=host?host.effectiveAppearance:NSAppearance.currentAppearance;
      const bool preferred=[[preferredAppearance bestMatchFromAppearancesWithNames:@[NSAppearanceNameAqua,NSAppearanceNameDarkAqua]] isEqualToString:NSAppearanceNameDarkAqua];
      const bool used=appearance.colorScheme?appearance.colorScheme->usedDark(preferred).value_or(preferred):preferred;
      nativeAppearance=[NSAppearance appearanceNamed:(used?NSAppearanceNameDarkAqua:NSAppearanceNameAqua)];
      NSColor* accent=NSColor.selectedControlColor;
      if(@available(macOS 10.14,*))accent=NSColor.controlAccentColor;
      NSColor* native=NSColor.labelColor;
      bool contrast=false;
      switch(role) {
        case C::Canvas:native=NSColor.windowBackgroundColor;break;
        case C::CanvasText:native=NSColor.labelColor;break;
        case C::Field:native=NSColor.textBackgroundColor;break;
        case C::FieldText:native=NSColor.textColor;break;
        case C::ButtonFace:native=NSColor.controlBackgroundColor;break;
        case C::ButtonText:native=NSColor.controlTextColor;break;
        case C::ButtonBorder:native=NSColor.separatorColor;break;
        case C::GrayText:native=NSColor.disabledControlTextColor;break;
        case C::LinkText:case C::ActiveText:case C::VisitedText:native=NSColor.linkColor;break;
        case C::Highlight:native=NSColor.selectedTextBackgroundColor;break;
        case C::HighlightText:native=NSColor.selectedTextColor;break;
        case C::SelectedItem:native=NSColor.selectedControlColor;break;
        case C::SelectedItemText:native=NSColor.selectedControlTextColor;break;
        case C::AccentColor:native=accent;break;
        case C::AccentColorText:native=accent;contrast=true;break;
        case C::Mark:native=NSColor.findHighlightColor;break;
        case C::MarkText:native=NSColor.findHighlightColor;contrast=true;break;
      }
      __block NSColor* rgb=nil;
      if(@available(macOS 11.0,*)) {
        if(nativeAppearance)[nativeAppearance performAsCurrentDrawingAppearance:^{rgb=[native colorUsingColorSpace:NSColorSpace.sRGBColorSpace];}];
        else rgb=[native colorUsingColorSpace:NSColorSpace.sRGBColorSpace];
      } else rgb=[native colorUsingColorSpace:NSColorSpace.sRGBColorSpace];
      if(!rgb)return {};
      auto byte=[](CGFloat v){return std::uint8_t(std::round(std::clamp(double(v),0.,1.)*255));};
      const Color value{byte(rgb.redComponent),byte(rgb.greenComponent),byte(rgb.blueComponent),byte(rgb.alphaComponent)};
      return contrast?detail::contrastingSystemInk(value):value;
    });
    const auto safe=view.safeAreaInsets;
    next->viewport({float(view.bounds.size.width),float(view.bounds.size.height)},Insets{float(safe.left),float(safe.top),float(safe.right),float(safe.bottom)});
    host = view;
    rootScroll = [[NSScrollView alloc] initWithFrame:view.bounds];
    rootScroll.hasVerticalScroller = YES;
    // The root is width-constrained, not a two-dimensional canvas.
    rootScroll.hasHorizontalScroller = NO;
    rootScroll.autohidesScrollers = YES;
    rootScroll.automaticallyAdjustsContentInsets = NO;
    rootScroll.drawsBackground = NO;
    rootScroll.borderType = NSNoBorder;
    document = [[LBMacFlippedView alloc] initWithFrame:view.bounds];
    rootScroll.documentView = document;
    [view addSubview:rootScroll];
    rootScroll.contentView.postsFrameChangedNotifications = YES;
    // Tiling can also happen outside our own pass (e.g. macOS changes the
    // scrollbar preference). Observe clip geometry, not scroll offsets.
    clipFrameObserver = [NSNotificationCenter.defaultCenter
      addObserverForName:NSViewFrameDidChangeNotification object:rootScroll.contentView
      queue:nil usingBlock:^(NSNotification* note) {
        (void)note;
        if (!layingOut) queueLayout();
      }];
    originalHostLayer = view.wantsLayer;
    originalHostBackground =
      view.layer.backgroundColor ? [NSColor colorWithCGColor:view.layer.backgroundColor] : nil;
    assets = paths;
    styles = std::move(next);
    startFocusObservation();
    // NSWorkspace owns this notification center (not the default one).
    auto* workspace=NSWorkspace.sharedWorkspace;
    if(reducedMotionObserver)[workspace.notificationCenter removeObserver:reducedMotionObserver];
    __weak NSView* observedHost=view;
    reducedMotionObserver=[workspace.notificationCenter
      addObserverForName:NSWorkspaceAccessibilityDisplayOptionsDidChangeNotification object:workspace
      queue:NSOperationQueue.mainQueue usingBlock:^(NSNotification*) {
        if(!observedHost||host!=observedHost||!styles)return;
        try {
          nativeAccessibilityPreferences=readAppleAccessibilityPreferences();
          if(styles->refreshMediaEnvironment())refreshStyles();
        }
        catch(const std::exception& e){NSLog(@"Ladybyte media preference: %s",e.what());}
        catch(...){NSLog(@"Ladybyte media preference refresh failed");}
      }];

    for(id token in inputCapabilityObservers)
      [NSNotificationCenter.defaultCenter removeObserver:token];
    const auto inputEpoch=++inputCapabilityEpoch;
    auto refreshInput=^(NSNotification* note) {
      if(inputCapabilityEpoch!=inputEpoch||!observedHost||host!=observedHost||!styles)return;
      const bool windowChange=[note.name isEqualToString:NSWindowDidChangeScreenNotification]||
        [note.name isEqualToString:NSWindowDidChangeBackingPropertiesNotification]||
        [note.name isEqualToString:NSWindowDidEnterFullScreenNotification]||
        [note.name isEqualToString:NSWindowDidExitFullScreenNotification]||
        [note.name isEqualToString:NSWindowDidMiniaturizeNotification]||
        [note.name isEqualToString:NSWindowDidDeminiaturizeNotification]||
        [note.name isEqualToString:NSWindowDidChangeOcclusionStateNotification];
      if(windowChange&&note.object!=observedHost.window)return;
      try {
        if(!windowChange) {
          nativeInputCapabilities=readMacInputCapabilities();
          nativeAccessibilityPreferences=readAppleAccessibilityPreferences();
        }
        if(styles->refreshMediaEnvironment())refreshStyles();
      }
      catch(const std::exception& e){NSLog(@"Ladybyte input capabilities: %s",e.what());}
      catch(...){NSLog(@"Ladybyte input capability refresh failed");}
    };
    NSMutableArray* inputTokens=[NSMutableArray array];
    for(NSNotificationName name in @[NSApplicationDidBecomeActiveNotification,
                                    NSApplicationDidChangeScreenParametersNotification,
                                    NSApplicationDidHideNotification,NSApplicationDidUnhideNotification,
                                    NSWindowDidChangeScreenNotification,
                                    NSWindowDidChangeBackingPropertiesNotification,
                                    NSWindowDidEnterFullScreenNotification,NSWindowDidExitFullScreenNotification,
                                    NSWindowDidMiniaturizeNotification,NSWindowDidDeminiaturizeNotification,
                                    NSWindowDidChangeOcclusionStateNotification])
      [inputTokens addObject:[NSNotificationCenter.defaultCenter addObserverForName:name object:nil
        queue:NSOperationQueue.mainQueue usingBlock:refreshInput]];
    inputCapabilityObservers=inputTokens;
    inputDeviceObservation=std::make_unique<MacInputObservation>();
    // Actual IOKit device connectivity, independent of GameController
    // touch-to-mouse emulation. If notifications are unavailable, the
    // activation/display observers still provide conservative resampling.
    if(!inputDeviceObservation->start([refreshInput]{refreshInput(nil);}))
      inputDeviceObservation.reset();
    refreshInput(nil); // close the registration/sample race
    nativeDataObservation.start([observedHost] {
      if(!observedHost||host!=observedHost||!styles)return;
      if(styles->refreshMediaEnvironment())refreshStyles();
    });
  }

  void releaseHost() noexcept {
    using namespace portable_detail;
    try {
      mainThread();
      if(reducedMotionObserver) {
        [NSWorkspace.sharedWorkspace.notificationCenter removeObserver:reducedMotionObserver];
        reducedMotionObserver=nil;
      }
      nativeDataObservation.stop();
      ++inputCapabilityEpoch;
      inputDeviceObservation.reset();
      for(id token in inputCapabilityObservers)
        [NSNotificationCenter.defaultCenter removeObserver:token];
      inputCapabilityObservers=nil;
      nativeInputCapabilities={};
      nativeAccessibilityPreferences={};
      stopFocusObservation();
      reset();
      if (clipFrameObserver) {
        [NSNotificationCenter.defaultCenter removeObserver:clipFrameObserver];
        clipFrameObserver = nil;
      }
      [rootScroll removeFromSuperview];
      rootScroll = nil;
      document = nil;
      styles.reset();
      assets = nil;
      host = nil;
      originalHostBackground = nil;
    } catch (...) {
    }
  }

  void refreshDisplayMedia() {
    using namespace portable_detail;
    if(styles&&host&&styles->refreshMediaEnvironment())refreshStyles();
  }

  void resizeHost() {
    using namespace portable_detail;
    if(styles&&host) {
      const auto size=host.bounds.size;
      const auto safe=host.safeAreaInsets;
      if(styles->viewport({float(size.width),float(size.height)},Insets{float(safe.left),float(safe.top),float(safe.right),float(safe.bottom)}))refreshStyles();
    }
    layoutHost();
  }

  void showError(const char* message) {
    portable_detail::report(message ? message : "Unknown Ladybyte error");
  }
}  // namespace ladybyte::ui::appkit_detail
