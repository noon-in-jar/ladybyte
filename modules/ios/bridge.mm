#import "uikit_host.h"
#import <CoreFoundation/CoreFoundation.h>
#import <QuartzCore/QuartzCore.h>
#import "uikit_editor.h"
#import "uikit_numeric.h"
#import "uikit_dropdown.h"
#import "uikit_style.h"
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
#include "../ui/portable/apple_picker.h"
#include "../ui/portable/apple_file_grant.h"
#include <ladybyte/ui/detail/list_marker.h>
#include <ladybyte/ui/detail/system_colors.h>
#include <ladybyte/ui/detail/zero_text_projection.h>
#include <ladybyte/ui/detail/overlay_projection.h>
#include "../ui/portable/apple_inline_links.h"
#include <ladybyte/ui/declarative.h>
#include <ladybyte/ui/image_model.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <map>
#include <memory>
#include <stdexcept>
#include <string_view>

@implementation LBRubyLabel {
  CGFloat _lastRubyWidth;
  BOOL _plainZeroText;
  CGFloat _plainZeroHeight;
}
- (void)setPlainZeroText:(BOOL)active height:(CGFloat)height {
  if(_plainZeroText==active&&_plainZeroHeight==height)return;
  _plainZeroText=active;_plainZeroHeight=height;
  [self invalidateIntrinsicContentSize];
  [self setNeedsDisplay];
  [self setNeedsLayout];
}
- (CGSize)sizeThatFits:(CGSize)size {
  if(_plainZeroText)return CGSizeMake(0,_plainZeroHeight);
  if (!ladybyte::ui::portable_detail::needsRichCoreText(self.attributedText))
    return [super sizeThatFits:size];
  return ladybyte::ui::portable_detail::rubyTextSize(self.attributedText, size.width);
}
- (CGSize)intrinsicContentSize {
  if(_plainZeroText)return CGSizeMake(0,_plainZeroHeight);
  if (!ladybyte::ui::portable_detail::needsRichCoreText(self.attributedText))
    return [super intrinsicContentSize];
  const auto width = self.preferredMaxLayoutWidth > 0 ? self.preferredMaxLayoutWidth : self.bounds.size.width;
  return ladybyte::ui::portable_detail::rubyTextSize(self.attributedText, width);
}
- (void)layoutSubviews {
  [super layoutSubviews];
  if (ladybyte::ui::portable_detail::needsRichCoreText(self.attributedText) &&
      self.preferredMaxLayoutWidth <= 0 && _lastRubyWidth != self.bounds.size.width) {
    _lastRubyWidth = self.bounds.size.width;
    [self invalidateIntrinsicContentSize];
  }
}
- (void)drawTextInRect:(CGRect)rect {
  if(_plainZeroText)return;
  if (!ladybyte::ui::portable_detail::needsRichCoreText(self.attributedText)) {
    [super drawTextInRect:rect];
    return;
  }
  ladybyte::ui::portable_detail::drawRubyText(self.attributedText, UIGraphicsGetCurrentContext(), self.bounds, true);
}
@end

@interface LBPortalSurface : UIView
@property(nonatomic,copy) void (^escapeAction)(void);
@end
@implementation LBPortalSurface
- (BOOL)canBecomeFirstResponder { return YES; }
- (NSArray<UIKeyCommand*>*)keyCommands {
  return self.escapeAction ? @[[UIKeyCommand keyCommandWithInput:UIKeyInputEscape modifierFlags:0 action:@selector(escape:)]] : @[];
}
- (void)escape:(id)sender { (void)sender;if(self.escapeAction)self.escapeAction(); }
@end

@interface LBFilePickerDelegate : NSObject<UIDocumentPickerDelegate>
@property(nonatomic,copy) void (^completion)(NSArray<NSURL*>*);
@end
@implementation LBFilePickerDelegate
- (void)documentPicker:(UIDocumentPickerViewController*)controller didPickDocumentsAtURLs:(NSArray<NSURL*>*)urls {
  (void)controller; auto callback=self.completion; if(callback)callback(urls);
}
- (void)documentPickerWasCancelled:(UIDocumentPickerViewController*)controller {
  (void)controller; auto callback=self.completion; if(callback)callback(nil);
}
@end

// Observes pointer hover only; native controls retain all their normal
// touch/scroll/accessibility recognizers and target actions.
@interface LBPointerHover : NSObject
@property(nonatomic,copy) void (^changed)(UIHoverGestureRecognizer*);
- (void)hover:(UIHoverGestureRecognizer*)gesture;
@end
@implementation LBPointerHover
- (void)hover:(UIHoverGestureRecognizer*)gesture { if(self.changed)self.changed(gesture); }
@end

namespace ladybyte::ui::portable_detail {
  namespace {
    struct RelativeLayout {
        Constraints limits;
        Insets margin,padding;
        float gap{};
        bool operator==(const RelativeLayout&) const = default;
    };

    struct View {
        UIView* container;
        UIView* surface;
        UIView* content;
        ios_detail::BasicCssStyle style;
        ios_detail::UsedStyle presentation;
        ios_detail::UniformBorder border;
        UIView* forcedFocusView=nil;
        bool forcedPickerTint{};
        std::vector<ios_detail::StyleTarget> appearance;
        float spacing{};
        UIControl* control = nil;
        LBUIKitEditor* editor = nil;
        LBUIKitNumber* numeric = nil;
        LBUIKitDropdown* dropdown = nil;
        UILabel* switchLabel = nil;
        UILabel* listMarker = nil;
        UIView* generatedOuter[2]{};
        UIStackView* generatedBox[2]{};
        UILabel* generatedLabel[2]{};
        NSLayoutConstraint* generatedMinWidth[2]{};
        NSLayoutConstraint* generatedMinHeight[2]{};
        NSArray<NSLayoutConstraint*>* generatedConstraints[2]{};
        std::optional<SizeReference> lastGeneratedReference;
        std::size_t markerOrdinal{}, markerCount{};
        NSArray<NSLayoutConstraint*>* constraints;
        NSArray<NSLayoutConstraint*>* rootConstraints;
        Type type;
        FileSelectionOptions fileOptions;
        FileSelectionResult fileResult=std::optional<SelectedFiles>{};
        std::uint64_t fileGeneration{};
        core::RichTextReceiver richReceiver;
        std::optional<core::RichText> rich;
        int parent{}, styleHandle{};
        std::vector<int> children;
        detail::OverlayProjection overlay;
        UIView* overlaySlot=nil;
        UIButton* overlayBackdrop=nil;
        __weak UIResponder* previousFocus=nil;
        bool overlayShown=false;
        unsigned long long overlayOrder{};

        int columnSpan=1;
        NSArray<NSLayoutConstraint*>* tableConstraints;
        UIView* tableSpacer = nil;
        bool enabled = true, visible = true, checked = false, indeterminate=false, disclosureOpen=false;
        Box box;
        float referenceMarkerGutter{};
        std::optional<RelativeLayout> lastRelativeLayout;
        Orientation orientation = Orientation::Vertical;
        std::string source, alt, accessible, text, placeholder;
    };

    // The existing application is a single-scene host. UIKit does not own
    // the C++ widget tree; it owns only the native projections of its handles.
    __weak UIView* host;
    UIColor* hostBackground;
    View* sceneRoot = nullptr; // Borrows the currently mounted root from views.
    NSDictionary* assets;
    UILabel* errorView;
    std::map<int, std::unique_ptr<View>> views;
    std::unique_ptr<ios_detail::StyleTree> styles;
    int serial = 0;
    LBFilePickerDelegate* activeFilePicker=nil;
    unsigned long long overlaySerial=0;
    bool overlayQueued=false;
    CFRunLoopObserverRef focusObserver=nullptr;
    NSArray* focusNotifications=nil;
    id reducedMotionObserver=nil;
    NSArray* inputCapabilityObservers=nil;
    std::uint64_t inputCapabilityEpoch=0;
    css::MediaInputCapabilities nativeInputCapabilities;
    css::MediaAccessibilityPreferences nativeAccessibilityPreferences;
    AppleReducedDataObservation nativeDataObservation;
    __weak UIResponder* rememberedResponder=nil;
    bool rescanResponder=true;
    LBPointerHover* hoverTarget=nil;
    UIHoverGestureRecognizer* hoverGesture=nil;
    __weak UITouch* primaryTouch=nil;
    int primaryPointerOwner{},pointerHoverOwner{};
    std::size_t primaryPointerLink{},pointerHoverLink{},primaryPointerInline{},pointerHoverInline{};
    CGPoint hoverPoint{};
    bool hoverPresent=false,pointerDirty=true,pointerStyleLayout=false,pointerStyleOverlay=false;
    void queueOverlayLayout();

    void mainThread() {
      if (![NSThread isMainThread]) throw std::logic_error("UIKit UI requires the main thread");
    }

    NSString* stringValue(std::string_view value) {
      if (value.contains('\0')) throw std::invalid_argument("Invalid UIKit string");
      NSString* result = [[NSString alloc] initWithBytes:value.data()
        length:value.size() encoding:NSUTF8StringEncoding];
      if (!result) throw std::invalid_argument("Invalid UIKit UTF-8");
      return result;
    }

    View& record(int id) {
      auto found = views.find(id);
      if (found == views.end()) throw std::logic_error("Unknown UIKit widget handle");
      return *found->second;
    }

    bool isPanel(Type type) {
      return isPanelType(type);
    }

    bool isToggleButton(Type type) {
      return type == Type::CheckBox || type == Type::RadioButton;
    }

    UIView* accessibilityView(View& v) {
      if (v.editor) return v.editor.controlView;
      if (v.numeric) return v.numeric.controlView;
      if (v.dropdown) return v.dropdown.view;
      return v.control ? v.control : v.content;
    }

    void refreshHostBackground(bool restoreNative=false) {
      // A root background covers the scene, including outside the safe area.
      // An absent CSS background restores the original dynamic UIKit color.
      if (UIView* view = host) {
        auto color=restoreNative?std::nullopt:
          sceneRoot?ios_detail::usedBackgroundPaint(sceneRoot->presentation,true,sceneRoot->visible).scene:
          styles?styles->forcedSceneCanvas():std::nullopt;
        view.backgroundColor = color ? ios_detail::uiColor(*color) : hostBackground;
      }
    }

    void detach(View& v) {
      if (sceneRoot == &v) {
        sceneRoot = nullptr;
        refreshHostBackground();
      }
      [v.dropdown close];
      if(v.overlaySlot){if([v.overlaySlot.superview isKindOfClass:UIStackView.class]) [(UIStackView*)v.overlaySlot.superview removeArrangedSubview:v.overlaySlot];[v.overlaySlot removeFromSuperview];}
      if(v.overlayBackdrop){[v.overlayBackdrop removeFromSuperview];v.overlayBackdrop=nil;}
      v.overlayShown=false;
      if (v.parent) {
        auto parent = views.find(v.parent);
        if (parent != views.end()) {
          auto& p=*parent->second;
          if (p.tableConstraints) {
            [NSLayoutConstraint deactivateConstraints:p.tableConstraints];
            p.tableConstraints=nil;
          }
          std::erase(p.children,v.styleHandle);
        }
      }
      if (v.tableConstraints) {
        [NSLayoutConstraint deactivateConstraints:v.tableConstraints];
        v.tableConstraints=nil;
      }
      if (v.rootConstraints) {
        [NSLayoutConstraint deactivateConstraints:v.rootConstraints];
        v.rootConstraints = nil;
      }
      if ([v.container.superview isKindOfClass:UIStackView.class])
        [(UIStackView*)v.container.superview removeArrangedSubview:v.container];
      [v.container removeFromSuperview];
      v.parent = 0;
    }

    void reset() {
      rememberedResponder=nil;rescanResponder=true;
      primaryTouch=nil;primaryPointerOwner=pointerHoverOwner=0;primaryPointerLink=pointerHoverLink=primaryPointerInline=pointerHoverInline=0;
      hoverPresent=false;pointerDirty=true;pointerStyleLayout=false;pointerStyleOverlay=false;
      for (auto& [id, v] : views) {
        [v->editor disconnect];
        [v->numeric disconnect];
        [v->dropdown disconnect];
        detach(*v);
      }
      views.clear();
      sceneRoot = nullptr;
      refreshHostBackground(true);
      if (styles) styles->reset();
      [errorView removeFromSuperview];
      errorView = nil;
    }

    bool enabled(const View& v) {
      if (!v.enabled || (isOverlayType(v.type)&&!v.overlay.interactive)) return false;
      auto parent = v.parent;
      while (parent) {
        const auto& p = record(parent);
        if (!p.enabled || (isOverlayType(p.type)&&!p.overlay.interactive)) return false;
        parent = p.parent;
      }
      return true;
    }

    bool localVisible(const View& v) {
      return v.visible && (!v.parent || record(v.parent).type!=Type::Details ||
        record(v.parent).disclosureOpen || v.type==Type::Summary);
    }
    bool visible(const View& v) {
      for(auto* child=&v;child;child=child->parent?&record(child->parent):nullptr)
        if(!localVisible(*child)) return false;
      return true;
    }
    void projectDisclosure(View& v) {
      if(v.type!=Type::Details) return;
      UIView* header=nil;
      bool ended=false;
      for(int childId:v.children) {
        auto& child=record(childId);
        if(child.type==Type::Summary) {
          auto* button=(UIButton*)child.control;
          auto* config=button.configuration;
          config.image=[UIImage systemImageNamed:v.disclosureOpen?@"chevron.down":@"chevron.forward"];
          config.imagePadding=8;
          button.configuration=config;
          button.accessibilityValue=v.disclosureOpen?@"Expanded":@"Collapsed";
          header=button;
        } else if(!v.disclosureOpen) ended=[child.container endEditing:YES] || ended;
        child.container.hidden=!localVisible(child)||isTableMetadata(child.type);
      }
      if(ended && header) UIAccessibilityPostNotification(UIAccessibilityLayoutChangedNotification,header);
    }

    void refreshStyle(int handle, View& v);

    bool insideModal(const View& v) {
      const View* modal=nullptr;
      for(auto& [id,e]:views)if(isOverlayType(e->type)&&e->overlay.modal&&visible(*e)&&e->overlayShown)
        if(!modal||e->overlayOrder>modal->overlayOrder)modal=e.get();
      if(!modal)return true;
      for(auto* cur=&v;cur;cur=cur->parent? &record(cur->parent):nullptr)if(cur==modal)return true;
      return false;
    }
    void updateEnabled() {
      for (auto& [id, v] : views) {
        const bool active = enabled(*v) && visible(*v) && insideModal(*v);
        v->container.userInteractionEnabled = active && (!isOverlayType(v->type) || v->overlay.interactive) && !isRuleType(v->type) && v->type != Type::ProgressBar && v->type != Type::Meter;
        if (v->control) v->control.enabled = active;
        if ((v->type == Type::Label || isTextBlock(v->type)))
          [(LBLinkLabel*)v->content setLinksEnabled:active && visible(*v)];
        if (v->editor) [v->editor setEnabled:active && visible(*v)];
        if (v->numeric) {
          [v->numeric setEnabled:active && visible(*v)];
          [v->numeric setPresented:visible(*v)];
        }
        if (v->dropdown) [v->dropdown setEnabled:active && visible(*v)];
        if (styles) refreshStyle(id, *v);
      }
    }

    void updateAccessibility(View& v) {
      const auto& fallback = v.editor ? v.placeholder : (v.type == Type::Switch || v.type == Type::Button || v.numeric || v.dropdown ? v.text : v.alt);
      const auto& name = v.accessible.empty() ? fallback : v.accessible;
      accessibilityView(v).accessibilityLabel = name.empty()
        ? (v.type == Type::SpinBox ? @"Value" : (v.dropdown ? @"Select" : nil)) : stringValue(name);
      if ((v.type == Type::Image || v.type == Type::Picture))
        v.content.isAccessibilityElement = !name.empty();
    }

    void updateToggle(View& v) {
      if (v.type == Type::Switch) {
        // UIKit's programmatic setter does not send valueChanged.
        [(UISwitch*)v.control setOn:v.checked animated:NO];
      } else {
        UIButton* button = (UIButton*)v.control;
        NSString* symbol = v.type == Type::CheckBox
          ? (v.indeterminate ? @"minus.square.fill" : v.checked ? @"checkmark.square.fill" : @"square")
          : (v.checked ? @"largecircle.fill.circle" : @"circle");
        UIButtonConfiguration* configuration = button.configuration;
        UIImage* image = [UIImage systemImageNamed:symbol];
        const auto indicator=v.presentation.control?std::optional(v.presentation.control->indicator):v.style.themeIndicator;
        if (indicator)
          image = [image imageWithTintColor:ios_detail::uiColor(*indicator)
            renderingMode:UIImageRenderingModeAlwaysOriginal];
        configuration.image = image;
        button.configuration = configuration;
        auto traits = button.accessibilityTraits;
        if (v.checked&&!v.indeterminate) traits |= UIAccessibilityTraitSelected;
        else traits &= ~UIAccessibilityTraitSelected;
        button.accessibilityTraits = traits;
        if(v.type==Type::CheckBox)button.accessibilityValue=v.indeterminate?NSLocalizedString(@"Mixed",nil):nil;
      }
    }

    void activateSwitch(int handle) {
      auto found = views.find(handle);
      if (found == views.end()) return;
      auto& v = *found->second;
      UISwitch* control = (UISwitch*)v.control;
      // The C++ model owns the value. Only a genuine changed native
      // value activates it; stale or blocked actions restore its projection.
      if (enabled(v) && visible(v) && bool(control.on) != v.checked) {
        handleEvent(handle, 0, 0);
        declarative::update();
      }
      // A callback may replace the root, so do not retain a View reference.
      found = views.find(handle);
      if (found != views.end()) updateToggle(*found->second);
    }

    SizeReference sceneReference() {
      if(!host)return {};
      const auto bounds=host.bounds.size;
      const auto safe=host.safeAreaInsets;
      return {float(std::max<CGFloat>(0,bounds.width-safe.left-safe.right)),
              float(std::max<CGFloat>(0,bounds.height-safe.top-safe.bottom))};
    }

    SizeReference containingReference(const View& v);
    // Resolve only declaratively definite axes. UIKit's fitted frame is
    // deliberately not an input: intrinsic height cannot become definite
    // merely because a previous layout produced a numerical height.
    SizeReference contentReference(const View& v) {
      auto reference=containingReference(v);
      auto margins=v.style.resolvedMargin(v.box.margin,reference);
      if(&v==sceneRoot) {
        margins.left+=24;margins.right+=24;
        margins.top+=24;margins.bottom+=24;
      }
      const auto available=detail::insetReference(reference,margins);
      SizeReference assigned;
      const auto alignment=v.style.alignSelf.value_or(v.box.align);
      if(alignment==Align::Stretch&&!isOverlayType(v.type)) {
        if(&v==sceneRoot|| (v.parent&&record(v.parent).orientation==Orientation::Vertical))
          assigned.width=available.width;
        else if(v.parent)assigned.height=available.height;
      }
      auto edges=v.style.resolvedPadding({},reference);
      const float border=v.border.width;
      edges.left+=border;edges.right+=border;edges.top+=border;edges.bottom+=border;
      if(v.style.direction==Direction::RightToLeft)edges.right+=v.referenceMarkerGutter;
      else edges.left+=v.referenceMarkerGutter;
      const Constraints limits=v.style.resolvedConstraints(v.box.limits,reference);
      return detail::definiteContentReference(limits,
        {{},{available.width.value_or(unbounded),available.height.value_or(unbounded)}},edges,assigned);
    }
    SizeReference containingReference(const View& v) {
      // Fixed-position overlays use the scene rather than their logical
      // owner. Unmounted widgets have no definite containing block.
      if(&v==sceneRoot||isOverlayType(v.type))return sceneReference();
      if(v.parent&&views.contains(v.parent))return contentReference(record(v.parent));
      return {};
    }

    bool hasRelativeLayout(const View& v) {
      return v.style.percentages.any()||v.style.spacingPercentages.any();
    }
    float panelGap(const View& v) {
      if(v.type==Type::Tr)return 0;
      return v.style.resolvedGap(v.spacing,
        v.style.spacingPercentages.relativeGap()?contentReference(v):SizeReference{},v.orientation);
    }
    RelativeLayout relativeLayout(const View& v) {
      const auto reference=containingReference(v);
      return {v.style.resolvedConstraints(v.box.limits,reference),
        v.style.resolvedMargin(v.box.margin,reference),v.style.resolvedPadding({},reference),panelGap(v)};
    }

    // One wrapper per widget lets a stack arrange margins independently of
    // the widget's content. Cross-axis alignment stays local to the child.
    void layout(View& v) {
      if (v.constraints) [NSLayoutConstraint deactivateConstraints:v.constraints];
      NSMutableArray<NSLayoutConstraint*>* c = [NSMutableArray array];
      UIView* wrapper = v.container;
      UIView* content = v.surface;
      const auto reference=hasRelativeLayout(v)?containingReference(v):SizeReference{};
      const auto m = v.style.resolvedMargin(v.box.margin,reference);
      const auto align=v.style.alignSelf.value_or(v.box.align);
      const bool vertical = !v.parent || record(v.parent).orientation == Orientation::Vertical;
      const bool rtl = (v.parent ? styles->resolve(v.parent).direction : v.style.direction)
        == Direction::RightToLeft;
      auto add = [&](NSLayoutConstraint* constraint, UILayoutPriority priority = UILayoutPriorityRequired) {
        constraint.priority = priority;
        [c addObject:constraint];
      };
      // The stack can honor visibility by collapsing the wrapper. Keep
      // containment and size bounds below required to avoid conflicts with
      // the stack's hidden-view zero-size constraints.
      constexpr UILayoutPriority preferred = 999;
      if (vertical) {
        add([content.topAnchor constraintEqualToAnchor:wrapper.topAnchor constant:m.top], preferred);
        add([content.bottomAnchor constraintEqualToAnchor:wrapper.bottomAnchor constant:-m.bottom], preferred);
        add([content.leftAnchor constraintGreaterThanOrEqualToAnchor:wrapper.leftAnchor constant:m.left], preferred);
        add([content.rightAnchor constraintLessThanOrEqualToAnchor:wrapper.rightAnchor constant:-m.right], preferred);
        if (align == Align::Center)
          add([content.centerXAnchor constraintEqualToAnchor:wrapper.centerXAnchor constant:(m.left-m.right)/2]);
        else if ((align == Align::End && !rtl) || (align == Align::Start && rtl))
          add([content.rightAnchor constraintEqualToAnchor:wrapper.rightAnchor constant:-m.right], preferred);
        else {
          add([content.leftAnchor constraintEqualToAnchor:wrapper.leftAnchor constant:m.left], preferred);
          if (align == Align::Stretch)
            add([content.rightAnchor constraintEqualToAnchor:wrapper.rightAnchor constant:-m.right], UILayoutPriorityDefaultHigh);
        }
      } else {
        add([content.leftAnchor constraintEqualToAnchor:wrapper.leftAnchor constant:m.left], preferred);
        add([content.rightAnchor constraintEqualToAnchor:wrapper.rightAnchor constant:-m.right], preferred);
        add([content.topAnchor constraintGreaterThanOrEqualToAnchor:wrapper.topAnchor constant:m.top], preferred);
        add([content.bottomAnchor constraintLessThanOrEqualToAnchor:wrapper.bottomAnchor constant:-m.bottom], preferred);
        if (align == Align::Center)
          add([content.centerYAnchor constraintEqualToAnchor:wrapper.centerYAnchor constant:(m.top-m.bottom)/2]);
        else if (align == Align::End)
          add([content.bottomAnchor constraintEqualToAnchor:wrapper.bottomAnchor constant:-m.bottom], preferred);
        else {
          add([content.topAnchor constraintEqualToAnchor:wrapper.topAnchor constant:m.top], preferred);
          if (align == Align::Stretch)
            add([content.bottomAnchor constraintEqualToAnchor:wrapper.bottomAnchor constant:-m.bottom], UILayoutPriorityDefaultHigh);
        }
      }
      // CSS dimensions are border-box sizes; the additional surface
      // separates margin from the padded widget content.
      const auto padding = v.style.resolvedPadding({},reference);
      const float border = v.border.width;
      const bool markerRtl = v.style.direction == Direction::RightToLeft;
      const float em = v.style.fontSize.value_or(float([UIFont preferredFontForTextStyle:UIFontTextStyleBody].pointSize));
      float gutter = v.type == Type::Dd ? 1.5f * em : 0.f;
      if (v.listMarker) {
        const auto parentType = v.parent ? record(v.parent).type : Type::Element;
        auto marker = detail::listMarker(parentType, v.style.listStyleType, v.markerOrdinal);
        v.listMarker.text = stringValue(marker);
        const auto& paint=v.presentation.style;
        const auto ink=paint.markerColor?paint.markerColor:paint.foreground;
        v.listMarker.textColor=ink?ios_detail::uiColor(*ink):UIColor.labelColor;
        v.listMarker.hidden = marker.empty();
        if (!marker.empty()) {
          gutter = std::max(float(v.listMarker.intrinsicContentSize.width) + em * .4f,
            detail::listMarkerEms(parentType, v.style.listStyleType, v.markerCount) * em);
          v.listMarker.textAlignment = markerRtl ? NSTextAlignmentLeft : NSTextAlignmentRight;
          const float markerWidth = std::max(0.f, gutter - em * .3f);
          add([v.listMarker.widthAnchor constraintEqualToConstant:markerWidth], preferred);
          add([v.listMarker.topAnchor constraintEqualToAnchor:content.topAnchor constant:padding.top + border], preferred);
          add([v.listMarker.bottomAnchor constraintLessThanOrEqualToAnchor:content.bottomAnchor constant:-padding.bottom - border], preferred);
          if (markerRtl)
            add([v.listMarker.rightAnchor constraintEqualToAnchor:content.rightAnchor constant:-padding.right - border], preferred);
          else
            add([v.listMarker.leftAnchor constraintEqualToAnchor:content.leftAnchor constant:padding.left + border], preferred);
        }
      }
      v.referenceMarkerGutter=gutter;
      add([v.content.leftAnchor constraintEqualToAnchor:content.leftAnchor constant:padding.left + border + (markerRtl ? 0 : gutter)], preferred);
      add([v.content.rightAnchor constraintEqualToAnchor:content.rightAnchor constant:-padding.right - border - (markerRtl ? gutter : 0)], preferred);
      add([v.content.topAnchor constraintEqualToAnchor:content.topAnchor constant:padding.top + border], preferred);
      add([v.content.bottomAnchor constraintEqualToAnchor:content.bottomAnchor constant:-padding.bottom - border], preferred);
      auto sizes = [&](NSLayoutDimension* dimension, float min, float max) {
        if (std::isfinite(min) && min > 0) add([dimension constraintGreaterThanOrEqualToConstant:min], preferred);
        if (std::isfinite(max)) add([dimension constraintLessThanOrEqualToConstant:max], preferred);
      };
      if (v.type == Type::Element) {
        add([content.widthAnchor constraintEqualToConstant:0], 1);
        add([content.heightAnchor constraintEqualToConstant:0], 1);
      }
      if (v.type == Type::TextInput || v.type == Type::TextArea)
        add([content.widthAnchor constraintGreaterThanOrEqualToConstant:120], UILayoutPriorityDefaultLow);
      if (v.type == Type::TextArea)
        add([content.heightAnchor constraintGreaterThanOrEqualToConstant:96], UILayoutPriorityDefaultLow);
      if (v.type == Type::Slider || v.type == Type::ProgressBar || v.type == Type::Meter || v.type == Type::SpinBox || v.dropdown)
        add([content.widthAnchor constraintGreaterThanOrEqualToConstant:100], UILayoutPriorityDefaultLow);
      if (isRuleType(v.type)) {
        auto* thickness = v.orientation == Orientation::Horizontal ? content.heightAnchor : content.widthAnchor;
        add([thickness constraintEqualToConstant:1], UILayoutPriorityDefaultHigh);
      }
      const auto limits=v.style.resolvedConstraints(v.box.limits,reference);
      const float gap=panelGap(v);
      v.lastRelativeLayout=hasRelativeLayout(v)?std::optional(RelativeLayout{limits,m,padding,gap}):std::nullopt;
      if(isPanel(v.type))((UIStackView*)v.content).spacing=gap;
      sizes(content.widthAnchor,limits.min.width,limits.max.width);
      sizes(content.heightAnchor,limits.min.height,limits.max.height);
      const auto axis = vertical ? UILayoutConstraintAxisVertical : UILayoutConstraintAxisHorizontal;
      [v.content setContentHuggingPriority:v.box.expand ? UILayoutPriorityDefaultLow - 1 : UILayoutPriorityDefaultHigh
        forAxis:axis];
      v.constraints = c;
      [NSLayoutConstraint activateConstraints:c];
      if (v.rootConstraints)
        v.rootConstraints.lastObject.priority = v.box.expand ? UILayoutPriorityDefaultHigh : 1;
    }

    // Rotations, safe areas and parent constraints can change without
    // changing the authored CSS. Reinstall only changed relative limits,
    // avoiding a layout callback that perpetually dirties itself.
    void updateGeneratedBoxes(View& v);
    void refreshPercentageLayouts() {
      if(!host)return;
      for(auto& [id,v]:views) {
        if(hasRelativeLayout(*v)) {
          const auto next=relativeLayout(*v);
          if(v->lastRelativeLayout!=next)layout(*v);
        }
        if(detail::generatedContainerHost(v->type)&&
           std::ranges::any_of(v->style.generatedText,[](const auto& spec){return spec.present&&spec.relativeGeometry();})&&
           v->lastGeneratedReference!=contentReference(*v))updateGeneratedBoxes(*v);
      }
    }

    // Width constraints are relative to the row's actual native stack, so
    // rotations/resizes have no retained pixel offsets. A trailing spacer
    // represents unoccupied tracks in a short row.
    void updateTableRow(View& row, std::size_t count) {
      auto* stack=(UIStackView*)row.content;
      if (row.tableConstraints) [NSLayoutConstraint deactivateConstraints:row.tableConstraints];
      if (row.tableSpacer) {
        [stack removeArrangedSubview:row.tableSpacer];
        [row.tableSpacer removeFromSuperview];
        row.tableSpacer=nil;
      }
      NSMutableArray<NSLayoutConstraint*>* constraints=[NSMutableArray array];
      stack.axis=UILayoutConstraintAxisHorizontal;
      stack.spacing=0;
      std::size_t used=0;
      auto addWidth=[&](UIView* view,std::size_t span) {
        auto* width=[view.widthAnchor constraintEqualToAnchor:stack.widthAnchor multiplier:CGFloat(span)/CGFloat(count)];
        width.priority=999;
        [constraints addObject:width];
      };
      for (int id:row.children) {
        auto& cell=record(id);
        if (!cell.visible) continue;
        used+=cell.columnSpan;
        addWidth(cell.container,cell.columnSpan);
      }
      if (used<count) {
        row.tableSpacer=[[UIView alloc] init];
        row.tableSpacer.isAccessibilityElement=NO;
        row.tableSpacer.translatesAutoresizingMaskIntoConstraints=NO;
        [stack addArrangedSubview:row.tableSpacer];
        addWidth(row.tableSpacer,count-used);
      }
      row.tableConstraints=constraints;
      [NSLayoutConstraint activateConstraints:constraints];
    }
    void updateTable(int id) {
      auto it=views.find(id);
      if (it==views.end()) return;
      auto* table=it->second.get();
      while (table && table->type!=Type::Table)
        table=table->parent ? &record(table->parent) : nullptr;
      if (!table) return;
      const auto count=detail::tableColumns(table->styleHandle,
        [](int n){return record(n).type;},[](int n){return record(n).children;},
        [](int n){return record(n).visible;},[](int n){return std::size_t(record(n).columnSpan);});
      for (int n:table->children) {
        auto& node=record(n);
        if (node.type==Type::Tr && node.visible) updateTableRow(node,count);
        else if (isTableSection(node.type) && node.visible)
          for (int r:node.children) if (record(r).visible) updateTableRow(record(r),count);
      }
    }

    // Number visible direct children once after placement or visibility changes.
    void updateListNumbers(int parent) {
      auto found = views.find(parent);
      if (found == views.end() || !isList(found->second->type)) return;
      UIStackView* stack = (UIStackView*)found->second->content;
      std::size_t count = 0, ordinal = 0;
      for (UIView* child in stack.arrangedSubviews) if (!child.hidden) ++count;
      for (UIView* child in stack.arrangedSubviews) {
        auto it = views.find(int(child.tag));
        if (it == views.end()) continue;
        auto& row = *it->second;
        auto number = child.hidden ? 0 : ++ordinal;
        if (row.markerOrdinal == number && row.markerCount == count) continue;
        row.markerOrdinal = number;
        row.markerCount = count;
        layout(row);
      }
    }

    void applyLabelDirection(View& v) {
      auto* label = (LBLinkLabel*)v.content;
      const auto direction = v.style.textDirection;
      const auto& before=v.presentation.style.generatedText[0];
      const auto& after=v.presentation.style.generatedText[1];
      auto zero=detail::plainZeroTextSize(v.style.fontSize,v.style.lineHeight,bool(v.rich),v.text,before.text,after.text);
      if (!direction && !v.rich && before.text.empty() && after.text.empty()&&!hasExplicitLineHeight(v.style.lineHeight)) {
        label.attributedText = nil;
        label.text = stringValue(v.text);
        label.textAlignment = NSTextAlignmentNatural;
      } else {
        const bool rtl = direction && *direction == Direction::RightToLeft;
        NSMutableParagraphStyle* paragraph = [[NSMutableParagraphStyle alloc] init];
        paragraph.baseWritingDirection = !direction ? NSWritingDirectionNatural
          : rtl ? NSWritingDirectionRightToLeft : NSWritingDirectionLeftToRight;
        paragraph.alignment = !direction ? NSTextAlignmentNatural
          : rtl ? NSTextAlignmentRight : NSTextAlignmentLeft;
        label.textAlignment = paragraph.alignment;
        paragraphLineHeight(paragraph,v.style.lineHeight,v.style.fontSize.value_or(float(label.font.pointSize)),bool(v.rich));
        if(v.rich)label.attributedText=attributedRichText(*v.rich,label.font,label.textColor,paragraph,
          styles->richUsedResolver(v.styleHandle,richFontBase(label.font),*v.rich),styles->richUsedInitial(v.styleHandle),styles->requiresPointerRefresh(),v.presentation.style.generatedText,v.style.fontSize,v.style.lineHeight,&zero,styles->richInitial(v.styleHandle));
        else {
          auto* attributed=[[NSMutableAttributedString alloc] init];
          auto append=[&](const std::string& text,std::optional<graphics::Color> color={},bool nativeFallback=false) {
            if(text.empty())return;
            [attributed appendAttributedString:[[NSAttributedString alloc] initWithString:stringValue(text)
              attributes:@{NSParagraphStyleAttributeName:paragraph,NSFontAttributeName:label.font,
                NSForegroundColorAttributeName:color?ios_detail::uiColor(*color):nativeFallback?(v.appearance.empty()?UIColor.labelColor:(v.appearance.front().textColor?:UIColor.labelColor)):label.textColor}]];
          };
          append(before.text,before.color,v.presentation.generatedNativeInk[0]);append(v.text);append(after.text,after.color,v.presentation.generatedNativeInk[1]);
          label.attributedText=attributed;
        }
      }
      [label setPlainZeroText:bool(zero) height:(zero?zero->height:0)];
    }

    // Keep the native button, configuration, target and authored label.
    // Decorations are caption runs, not independent interactive views.
    void projectButtonTitle(View& v) {
      auto* button=(UIButton*)v.control;
      auto* configuration=button.configuration;
      const auto& before=v.presentation.style.generatedText[0];
      const auto& after=v.presentation.style.generatedText[1];
      if(v.style.fontSize==0.f) {
        // Only the visual title is empty. The native button still owns
        // its action, configuration, image, insets and accessibility name.
        configuration.attributedTitle=nil;
        configuration.title=nil;
      } else if(before.text.empty()&&after.text.empty()) {
        configuration.attributedTitle=nil;
        configuration.title=stringValue(v.text);
      } else {
        auto* title=[[NSMutableAttributedString alloc] init];
        auto append=[&](const std::string& text,std::optional<graphics::Color> color={},bool nativeFallback=false) {
          if(text.empty())return;
          NSDictionary* attributes=color?@{NSForegroundColorAttributeName:ios_detail::uiColor(*color)}:
            nativeFallback?@{NSForegroundColorAttributeName:
              (v.appearance.empty()?button.tintColor:(v.appearance.front().button.baseForegroundColor?:button.tintColor))?:UIColor.labelColor}:@{};
          [title appendAttributedString:[[NSAttributedString alloc] initWithString:stringValue(text) attributes:attributes]];
        };
        append(before.text,before.color,v.presentation.generatedNativeInk[0]);append(v.text);append(after.text,after.color,v.presentation.generatedNativeInk[1]);
        configuration.title=nil;
        configuration.attributedTitle=title;
      }
      button.configuration=configuration;
      updateAccessibility(v);
    }

    // Generated boxes are presentation-only arranged subviews. Authored
    // child handles and semantic/focus ownership remain unchanged.
    NSUInteger generatedLeading(const View& v) {
      return v.generatedOuter[0]&&v.generatedOuter[0].superview==v.content?1:0;
    }

    void updateGeneratedBoxes(View& v) {
      if(!detail::generatedContainerHost(v.type))return;
      auto* stack=(UIStackView*)v.content;
      const auto reference=contentReference(v);
      v.lastGeneratedReference=reference;
      for(std::size_t i=0;i<2;++i) {
        const auto& spec=v.presentation.style.generatedText[i];
        if(!spec.present) {
          if(v.generatedBox[i]) {
            [NSLayoutConstraint deactivateConstraints:v.generatedConstraints[i]];
            [stack removeArrangedSubview:v.generatedOuter[i]];
            [v.generatedOuter[i] removeFromSuperview];
            v.generatedOuter[i]=nil;v.generatedBox[i]=nil;v.generatedLabel[i]=nil;
            v.generatedMinWidth[i]=nil;v.generatedMinHeight[i]=nil;v.generatedConstraints[i]=nil;
          }
          continue;
        }
        if(!v.generatedBox[i]) {
          UILabel* label=[[UILabel alloc] init];
          label.numberOfLines=0;label.userInteractionEnabled=NO;
          label.isAccessibilityElement=NO;
          UIStackView* box=ios_detail::makeCssGeneratedStack(label);
          box.axis=UILayoutConstraintAxisHorizontal;
          box.alignment=UIStackViewAlignmentCenter;
          box.distribution=UIStackViewDistributionFill;
          box.layoutMarginsRelativeArrangement=YES;
          box.insetsLayoutMarginsFromSafeArea=NO;
          box.preservesSuperviewLayoutMargins=NO;
          box.userInteractionEnabled=NO;
          box.accessibilityElementsHidden=YES;
          box.clipsToBounds=YES;
          box.semanticContentAttribute=UISemanticContentAttributeForceLeftToRight;
          UIView* outer=[[UIView alloc] init];
          outer.userInteractionEnabled=NO;outer.accessibilityElementsHidden=YES;
          outer.clipsToBounds=YES;box.translatesAutoresizingMaskIntoConstraints=NO;
          [outer addSubview:box];
          v.generatedOuter[i]=outer;v.generatedBox[i]=box;v.generatedLabel[i]=label;
          [stack insertArrangedSubview:outer atIndex:i==0?0:stack.arrangedSubviews.count];
          v.generatedMinWidth[i]=[box.widthAnchor constraintGreaterThanOrEqualToConstant:0];
          v.generatedMinHeight[i]=[box.heightAnchor constraintGreaterThanOrEqualToConstant:0];
          v.generatedMinWidth[i].priority=UILayoutPriorityDefaultHigh;
          v.generatedMinHeight[i].priority=UILayoutPriorityDefaultHigh;
          [NSLayoutConstraint activateConstraints:@[v.generatedMinWidth[i],v.generatedMinHeight[i]]];
        }
        auto* box=v.generatedBox[i];auto* label=v.generatedLabel[i];
        label.font=[UIFont preferredFontForTextStyle:UIFontTextStyleBody];
        label.textColor=UIColor.labelColor;
        label.adjustsFontForContentSizeCategory=YES;
        ios_detail::BasicCssStyle textStyle;
        textStyle.inheritText(v.style);
        if(spec.color)textStyle.foreground=spec.color;
        else if(v.presentation.generatedNativeInk[i])textStyle.foreground.reset();
        ios_detail::StyleTarget(label).apply(textStyle,false,true,*styles);
        label.semanticContentAttribute=v.style.direction==Direction::RightToLeft
          ?UISemanticContentAttributeForceRightToLeft:UISemanticContentAttributeForceLeftToRight;
        label.textAlignment=NSTextAlignmentNatural;
        label.text=stringValue(spec.text);
        // Keep a present empty string as a zero-intrinsic-size box with its
        // physical padding, rather than adding a spurious text line.
        label.hidden=spec.text.empty();
        const auto padding=spec.resolvedPadding(reference);
        const auto limits=spec.resolvedLimits(reference);
        box.layoutMargins=UIEdgeInsetsMake(padding.top,padding.left,padding.bottom,padding.right);
        // An empty string is still a box; do not let an all-hidden stack
        // discard its authored padding.
        v.generatedMinWidth[i].constant=padding.left+padding.right;
        v.generatedMinHeight[i].constant=padding.top+padding.bottom;
        ios_detail::paintGeneratedSurface(box,spec);
        // The outer stack item fills the cross axis; its inner painted box
        // follows the same preferred fixed/min/max dimensions as other UI.
        // Anchor physically to the logical start edge and use a stretch constraint
        // just below the size bounds so a specified cross size can reduce the box.
        [NSLayoutConstraint deactivateConstraints:v.generatedConstraints[i]?:@[]];
        auto* outer=v.generatedOuter[i];
        NSMutableArray<NSLayoutConstraint*>* constraints=[NSMutableArray array];
        auto add=[&](NSLayoutConstraint* c,UILayoutPriority priority=UILayoutPriorityRequired) {
          c.priority=priority;[constraints addObject:c];
        };
        if(v.orientation==Orientation::Vertical) {
          add([box.topAnchor constraintEqualToAnchor:outer.topAnchor]);
          add([box.bottomAnchor constraintEqualToAnchor:outer.bottomAnchor]);
          if(v.style.direction==Direction::RightToLeft) {
            add([box.rightAnchor constraintEqualToAnchor:outer.rightAnchor]);
            add([box.leftAnchor constraintGreaterThanOrEqualToAnchor:outer.leftAnchor]);
            add([box.leftAnchor constraintEqualToAnchor:outer.leftAnchor],998);
          } else {
            add([box.leftAnchor constraintEqualToAnchor:outer.leftAnchor]);
            add([box.rightAnchor constraintLessThanOrEqualToAnchor:outer.rightAnchor]);
            add([box.rightAnchor constraintEqualToAnchor:outer.rightAnchor],998);
          }
        } else {
          add([box.leftAnchor constraintEqualToAnchor:outer.leftAnchor]);
          add([box.rightAnchor constraintEqualToAnchor:outer.rightAnchor]);
          add([box.topAnchor constraintEqualToAnchor:outer.topAnchor]);
          add([box.bottomAnchor constraintLessThanOrEqualToAnchor:outer.bottomAnchor]);
          add([box.bottomAnchor constraintEqualToAnchor:outer.bottomAnchor],998);
        }
        auto sizes=[&](NSLayoutDimension* dimension,float min,float max) {
          if(min>0)add([dimension constraintGreaterThanOrEqualToConstant:min],999);
          if(std::isfinite(max))add([dimension constraintLessThanOrEqualToConstant:max],999);
        };
        sizes(box.widthAnchor,limits.min.width,limits.max.width);
        sizes(box.heightAnchor,limits.min.height,limits.max.height);
        const auto axis=v.orientation==Orientation::Vertical?UILayoutConstraintAxisVertical:UILayoutConstraintAxisHorizontal;
        [box setContentHuggingPriority:UILayoutPriorityDefaultHigh forAxis:axis];
        [label setContentHuggingPriority:UILayoutPriorityDefaultHigh forAxis:axis];
        v.generatedConstraints[i]=constraints;
        [NSLayoutConstraint activateConstraints:constraints];
      }
    }

    UIColor* modalBackdropColor(const View& v) {
      if(!v.overlay.modal)return UIColor.clearColor;
      auto paint=v.presentation.style.backdropColor;
      if(!paint)paint=v.presentation.defaultModalBackdrop;
      return paint?ios_detail::uiColor(*paint):[UIColor colorWithWhite:0 alpha:.4];
    }

    void refreshForcedFocus(View& v) {
      if(!v.presentation.focusRing) {
        [v.forcedFocusView removeFromSuperview];v.forcedFocusView=nil;return;
      }
      if(!v.forcedFocusView) {
        auto* cue=[[UIView alloc] initWithFrame:v.container.bounds];
        cue.autoresizingMask=UIViewAutoresizingFlexibleWidth|UIViewAutoresizingFlexibleHeight;
        cue.userInteractionEnabled=NO;cue.isAccessibilityElement=NO;
        cue.backgroundColor=UIColor.clearColor;
        v.forcedFocusView=cue;[v.container addSubview:cue];
      }
      v.forcedFocusView.layer.borderWidth=2;
      v.forcedFocusView.layer.borderColor=ios_detail::uiColor(*v.presentation.focusRing).CGColor;
      v.forcedFocusView.layer.cornerRadius=v.border.radius;
    }

    void applyAppearance(View& v) {
      const auto& style = v.style;
      const auto& paintStyle=v.presentation.style;
      if(v.overlayBackdrop)v.overlayBackdrop.backgroundColor=modalBackdropColor(v);
      const auto semantic = style.direction == Direction::RightToLeft
        ? UISemanticContentAttributeForceRightToLeft : UISemanticContentAttributeForceLeftToRight;
      v.container.semanticContentAttribute = v.surface.semanticContentAttribute =
        v.content.semanticContentAttribute = semantic;
      auto forced=style.colorScheme?style.colorScheme->forcedDark():std::nullopt;
      v.container.overrideUserInterfaceStyle=forced
        ? (*forced?UIUserInterfaceStyleDark:UIUserInterfaceStyleLight):UIUserInterfaceStyleUnspecified;
      const bool customFrame = !v.border.mixedSides && std::ranges::any_of(style.frame.sides, [](const auto& line) {
        return line.width || line.style || line.color || line.currentColor;
      });
      const bool customRadius = std::ranges::any_of(style.frame.corners, [](const auto& radius) {
        return radius.has_value();
      });
      // Paint the root background only once on the host (important for alpha).
      const auto paint = ios_detail::usedBackgroundPaint(v.presentation, sceneRoot == &v, v.visible);
      ios_detail::paintSurface(v.surface, paint.surface, ios_detail::presentationBorder(v.border,v.presentation));
      refreshForcedFocus(v);
      if (sceneRoot == &v) refreshHostBackground();
      // Keep native font and author fallback for rich content; its
      // attributed runs use the separate rich used-paint resolver.
      // Ordinary text uses the already projected style copy.
      const auto& nativePaint=v.rich?style:paintStyle;
      std::optional<ios_detail::BasicCssStyle> nativeStyle;
      if(style.fontSize==0.f&&(v.type==Type::Label||isTextBlock(v.type)||v.type==Type::Button)) {
        nativeStyle=nativePaint;nativeStyle->fontSize.reset();
      }
      for (auto& target : v.appearance)
        target.apply(nativeStyle?*nativeStyle:nativePaint, customFrame || customRadius, paint.suppressNative, *styles,
          v.presentation.control?&*v.presentation.control:nullptr);
      if(v.type==Type::ProgressBar&&v.numeric) {
        const auto& control=v.presentation.control;
        [v.numeric setForcedProgressTint:control?ios_detail::uiColor(control->active):nil
                                   track:control?ios_detail::uiColor(control->track):nil];
      }
      if(v.type==Type::SpinBox&&v.numeric)[v.numeric setForcedPickerPaint:v.presentation.picker];
      if(v.type==Type::DatePicker||v.type==Type::ColorPicker) {
        if(auto& picker=v.presentation.picker;picker) {
          v.control.tintColor=ios_detail::uiColor(picker->accent());
          v.forcedPickerTint=true;
        } else if(v.forcedPickerTint) {
          // Restore inherited native tint; never assign selectedColor or
          // reach into UIKit's private calendar/color-picker subviews.
          v.control.tintColor=nil;v.forcedPickerTint=false;
        }
      }
      if ((v.type == Type::Label || isTextBlock(v.type))) applyLabelDirection(v);
      if(v.type==Type::Button)projectButtonTitle(v);
      if (v.editor) {
        [v.editor setTextDirection:style.textDirection ?
          (*style.textDirection == Direction::RightToLeft ? 1 : 0) : -1];
        [v.editor setForcedCaretTint:v.presentation.editor?ios_detail::uiColor(v.presentation.editor->caret):nil];
        [v.editor setForcedSuggestionPaint:v.presentation.choice];
      }
      if(v.dropdown)[v.dropdown setForcedChoicePaint:v.presentation.choice];
      if (isRuleType(v.type))
        v.content.backgroundColor = paintStyle.foreground ? ios_detail::uiColor(*paintStyle.foreground) : UIColor.separatorColor;
      if (isToggleButton(v.type)) updateToggle(v);
      if (isPanel(v.type)) ((UIStackView*)v.content).spacing = panelGap(v);
      updateGeneratedBoxes(v);
    }

    void refreshStyle(int handle, View& v) {
      State state{.disabled = !enabled(v), .checked = v.checked};
      auto next = styles->resolve(handle,state);
      auto presentation=styles->resolveUsed(handle,state,next);
      if (next == v.style && presentation==v.presentation && !v.rich) { layout(v); return; }
      v.style = std::move(next);v.presentation=std::move(presentation);
      v.border = ios_detail::uniformBorder(v.style);
      if (v.border.mixedSides) styles->warn("UIKit CSS skips mixed-side or non-solid borders");
      if (v.border.outline) styles->warn("UIKit CSS skips outlines");
      applyAppearance(v);
      layout(v);
    }

    void refreshStyles(int subtree = 0) {
      if (!styles) return;
      if(styles->requiresFunctionalRefresh())subtree=0;
      for (auto& [handle, v] : views) {
        if (subtree) {
          int parent = handle;
          while(parent && parent!=subtree) {
            auto found=views.find(parent);
            parent=found==views.end()?0:found->second->parent;
          }
          if (!parent) continue;
        }
        refreshStyle(handle, *v);
      }
      if(!sceneRoot)refreshHostBackground();
    }

    // A child's insertion or removal can change its parent's :empty
    // state, and rules may address that parent's following siblings.
    int structuralRefreshRoot(int parent) {
      if(!styles->requiresStructuralRefresh())return parent;
      auto found=views.find(parent);
      return found!=views.end()&&found->second->parent?found->second->parent:parent;
    }

    UIResponder* firstResponder(UIView* view) {
      if(view.isFirstResponder)return view;
      for(UIView* child in view.subviews)if(auto* responder=firstResponder(child))return responder;
      return nil;
    }
    int authoredFocusOwner(UIView* view,std::size_t& link) {
      link=0;
      for(auto* candidate=view;candidate;candidate=candidate.superview) {
        if([candidate isKindOfClass:LBInlineLinkButton.class])link=std::size_t(candidate.tag)+1;
        const auto found=views.find(static_cast<int>(candidate.tag));
        if(found!=views.end()&&found->second->container==candidate)
          return interactive(found->first)?found->first:0;
        if(candidate==host)break;
      }
      return 0;
    }

    bool pointerPresented(const View& v) {
      if(!visible(v)||!insideModal(v)||!v.container.window)return false;
      for(auto* p=&v;p;p=p->parent? &record(p->parent):nullptr)
        if(isOverlayType(p->type)&&(!p->overlayShown||!p->overlay.interactive))return false;
      return true;
    }

    // Walk painted UIKit view boxes in front-to-back order, including disabled
    // and noninteractive native controls. Do not enable them or synthesize
    // input. The UIWindow's hit test guards system-owned presentations.
    UIView* pointerBox(UIView* v,CGPoint windowPoint) {
      if(!v||v.hidden||v.alpha<=0.01||!CGRectContainsPoint(v.bounds,[v convertPoint:windowPoint fromView:nil]))return nil;
      if([v isKindOfClass:LBInlineLinkButton.class]) {
        const auto local=[v convertPoint:windowPoint fromView:nil];
        bool hit=false;
        for(NSValue* fragment in ((LBInlineLinkButton*)v).fragments)
          if(CGRectContainsPoint(fragment.CGRectValue,local)){hit=true;break;}
        if(!hit)return nil;
      }
      auto found=views.find(static_cast<int>(v.tag));
      if(found!=views.end()&&found->second->container==v&&isOverlayType(found->second->type)&&
         !found->second->overlay.interactive)return nil;
      for(UIView* child in v.subviews.reverseObjectEnumerator) {
        if(found!=views.end()&&found->second->container==v&&child==found->second->forcedFocusView)continue;
        if(auto* hit=pointerBox(child,windowPoint))return hit;
      }
      return v;
    }

    int pointerOwnerAt(CGPoint windowPoint,std::size_t& link,std::size_t& inlineNode,UIEvent* event=nil) {
      link=inlineNode=0;
      UIView* root=host;
      UIWindow* window=root.window;
      if(!window)return 0;
      UIView* hit=[window hitTest:windowPoint withEvent:event];
      if(!hit||(hit!=root&&![hit isDescendantOfView:root]))return 0;
      for(auto* candidate=pointerBox(root,windowPoint);candidate;candidate=candidate.superview) {
        if([candidate isKindOfClass:LBLinkLabel.class])
          inlineNode=[(LBLinkLabel*)candidate inlineNodeAt:[candidate convertPoint:windowPoint fromView:nil]];
        if([candidate isKindOfClass:LBInlineLinkButton.class])
          link=std::size_t(candidate.tag)+1;
        const auto found=views.find(static_cast<int>(candidate.tag));
        if(found!=views.end()&&found->second->container==candidate)
          return pointerPresented(*found->second)?found->first:0;
        if(candidate==root)break;
      }
      return 0;
    }

    void observeNativePointer(UIEvent* event) {
      UIView* root=host;
      if(!root.window||!styles||!styles->requiresPointerRefresh()||event.type!=UIEventTypeTouches)return;
      // Track one primary contact from the actual application event stream.
      // This runs before dispatch and only records state; UI changes run at
      // the native event-loop boundary after UIKit has handled the event.
      UITouch* tracked=primaryTouch;
      for(UITouch* touch in event.allTouches) {
        if(touch==tracked&&(touch.phase==UITouchPhaseEnded||touch.phase==UITouchPhaseCancelled)) {
          primaryTouch=nil;primaryPointerOwner=0;tracked=nil;
        }
      }
      if(tracked)return;
      for(UITouch* touch in event.allTouches) {
        if(touch.window!=root.window||touch.phase!=UITouchPhaseBegan)continue;
        if((touch.type==UITouchTypeIndirectPointer||event.buttonMask!=0)&&
          !(event.buttonMask&UIEventButtonMaskPrimary))continue;
        if(touch.type!=UITouchTypeIndirectPointer) {hoverPresent=false;pointerDirty=true;}
        const int owner=pointerOwnerAt([touch locationInView:root.window],primaryPointerLink,primaryPointerInline,event);
        if(owner) {primaryTouch=touch;primaryPointerOwner=owner;break;}
      }
    }

    void updateNativePointer() {
      UIView* root=host;
      if(!root||!styles||!styles->requiresPointerRefresh())return;
      if(!root.window.isKeyWindow) {
        primaryTouch=nil;primaryPointerOwner=0;hoverPresent=false;pointerDirty=true;
      }
      UITouch* tracked=primaryTouch;
      if(!tracked||tracked.phase==UITouchPhaseEnded||tracked.phase==UITouchPhaseCancelled) {
        primaryTouch=nil;primaryPointerOwner=0;
      }
      if(primaryPointerOwner) {
        const auto found=views.find(primaryPointerOwner);
        if(found==views.end()||!pointerPresented(*found->second)) {primaryTouch=nil;primaryPointerOwner=0;}
      }
      if(pointerDirty) {
        pointerDirty=false;
        pointerHoverOwner=hoverPresent?pointerOwnerAt(hoverPoint,pointerHoverLink,pointerHoverInline):0;
      }
      auto found=views.find(pointerHoverOwner);
      if(!hoverPresent||found==views.end()||!pointerPresented(*found->second))pointerHoverOwner=0;
      if(!pointerHoverOwner)pointerHoverLink=pointerHoverInline=0;
      if(!primaryPointerOwner)primaryPointerLink=primaryPointerInline=0;
      if(styles->pointerState(pointerHoverOwner,primaryPointerOwner,pointerHoverLink,primaryPointerLink,pointerHoverInline,primaryPointerInline)) {
        pointerStyleLayout=true;
        try {refreshStyles();[root layoutIfNeeded];}
        catch(...) {pointerStyleLayout=false;throw;}
        pointerStyleLayout=false;
        pointerStyleOverlay|=overlayQueued;
      }
    }

    void updateNativeFocus() {
      UIView* root=host;
      if(!root||!styles||!styles->requiresFocusRefresh()){rescanResponder=true;return;}
      if(!root.window.isKeyWindow) {
        if(styles->focus(0,false))refreshStyles();
        rescanResponder=true;return;
      }
      UIResponder* responder=rememberedResponder;
      if(rescanResponder||(responder&&!responder.isFirstResponder)) {
        responder=firstResponder(root);
        rememberedResponder=responder;
        rescanResponder=false;
      }
      id item=[UIFocusSystem focusSystemForEnvironment:root].focusedItem;
      UIView* engineView=[item isKindOfClass:UIView.class]?(UIView*)item:nil;
      UIView* responderView=[responder isKindOfClass:UIView.class]?(UIView*)responder:nil;
      std::size_t engineLink=0,responderLink=0;
      const int engineOwner=authoredFocusOwner(engineView,engineLink);
      const int responderOwner=authoredFocusOwner(responderView,responderLink);
      const int owner=responderOwner?responderOwner:engineOwner;
      bool visible=owner&&engineOwner==owner;
      if(responderOwner) {
        const auto type=record(responderOwner).type;
        visible|=type==Type::TextInput||type==Type::TextArea||type==Type::SpinBox;
      }
      if(styles->focus(owner,visible,responderOwner?responderLink:engineLink))refreshStyles();
    }

    void stopFocusObservation() {
      if(focusObserver){CFRunLoopObserverInvalidate(focusObserver);CFRelease(focusObserver);focusObserver=nullptr;}
      for(id token in focusNotifications)[NSNotificationCenter.defaultCenter removeObserver:token];
      focusNotifications=nil;rememberedResponder=nil;rescanResponder=true;
      if(hoverGesture)[host removeGestureRecognizer:hoverGesture];
      hoverGesture=nil;hoverTarget=nil;primaryTouch=nil;primaryPointerOwner=pointerHoverOwner=0;primaryPointerLink=pointerHoverLink=primaryPointerInline=pointerHoverInline=0;
      hoverPresent=false;pointerDirty=true;pointerStyleLayout=false;pointerStyleOverlay=false;
    }

    void startFocusObservation() {
      stopFocusObservation();
      // Observe text responder transitions, then sample the actual native
      // focus engine after the event. No timer or input-event simulation.
      NSMutableArray* tokens=[NSMutableArray array];
      for(NSString* name in @[UITextFieldTextDidBeginEditingNotification,UITextFieldTextDidEndEditingNotification,
                              UITextViewTextDidBeginEditingNotification,UITextViewTextDidEndEditingNotification]) {
        [tokens addObject:[NSNotificationCenter.defaultCenter addObserverForName:name object:nil queue:nil
          usingBlock:^(NSNotification*){rescanResponder=true;}]];
      }
      focusNotifications=tokens;
      hoverTarget=[[LBPointerHover alloc] init];
      hoverTarget.changed=^(UIHoverGestureRecognizer* recognizer) {
        UIView* root=host;
        if(!root.window||!styles||!styles->requiresPointerRefresh())return;
        hoverPresent=recognizer.state==UIGestureRecognizerStateBegan||recognizer.state==UIGestureRecognizerStateChanged;
        hoverPoint=[recognizer locationInView:root.window];pointerDirty=true;
      };
      hoverGesture=[[UIHoverGestureRecognizer alloc] initWithTarget:hoverTarget action:@selector(hover:)];
      hoverGesture.cancelsTouchesInView=NO;hoverGesture.delaysTouchesBegan=NO;hoverGesture.delaysTouchesEnded=NO;
      [host addGestureRecognizer:hoverGesture];
      focusObserver=CFRunLoopObserverCreateWithHandler(kCFAllocatorDefault,kCFRunLoopBeforeWaiting,true,0,
        ^(CFRunLoopObserverRef,CFRunLoopActivity){
          try {updateNativeFocus();updateNativePointer();}
          catch(const std::exception& e){NSLog(@"Ladybyte input style: %s",e.what());}
        });
      if(focusObserver)CFRunLoopAddObserver(CFRunLoopGetMain(),focusObserver,kCFRunLoopCommonModes);
    }

    void queueOverlayLayout() {
      if(overlayQueued||!host)return;
      overlayQueued=true;
      __weak UIView* expected=host;
      dispatch_async(dispatch_get_main_queue(), ^{
        overlayQueued=false;
        UIView* root=expected;if(!root||root!=host)return;
        [root layoutIfNeeded];
        std::vector<View*> ordered;
        for(auto& [id,v]:views)if(isOverlayType(v->type)&&v->container.superview==root)ordered.push_back(v.get());
        for(auto* v:ordered) {
          const bool show=visible(*v);
          v->container.hidden=!show;
          if(!show){
            if(v->overlayBackdrop){[v->overlayBackdrop removeFromSuperview];v->overlayBackdrop=nil;}
            if(v->overlayShown) {
              rescanResponder=true;
              if(v->overlay.restore&&[v->previousFocus canBecomeFirstResponder])[v->previousFocus becomeFirstResponder];
            }
            v->overlayShown=false;
          }else if(!v->overlayShown){
            v->previousFocus=firstResponder(root);v->overlayOrder=++overlaySerial;v->overlayShown=true;
            if(v->overlay.interactive&&(v->overlay.focus||v->overlay.modal)){
              [root endEditing:YES];[v->container becomeFirstResponder];
              rescanResponder=true;
              UIAccessibilityPostNotification(UIAccessibilityScreenChangedNotification,v->content);
            }
          }
        }
        std::ranges::sort(ordered,[](View* a,View* b){if(a->overlay.modal!=b->overlay.modal)return !a->overlay.modal;return a->overlayOrder<b->overlayOrder;});
        const auto bounds=root.bounds;const auto safe=root.safeAreaInsets;
        const Size viewport{float(std::max<CGFloat>(0,bounds.size.width-safe.left-safe.right)),float(std::max<CGFloat>(0,bounds.size.height-safe.top-safe.bottom))};
        for(auto* v:ordered)if(v->overlayShown){
          const auto& o=v->overlay;
          const bool shield=o.modal||(o.outside&&!o.forward&&!o.passThrough);
          if(shield&&!v->overlayBackdrop){
            const int id=v->styleHandle;UIButton* backdrop=[UIButton buttonWithType:UIButtonTypeCustom];
            [backdrop addAction:[UIAction actionWithHandler:^(UIAction*) {
              auto it=views.find(id);if(it!=views.end()&&it->second->overlay.outside){handleEvent(id,18,int(DismissReason::OutsidePress));declarative::update();}
            }] forControlEvents:UIControlEventTouchDown];
            backdrop.isAccessibilityElement=NO;v->overlayBackdrop=backdrop;[root addSubview:backdrop];
          }else if(!shield&&v->overlayBackdrop){[v->overlayBackdrop removeFromSuperview];v->overlayBackdrop=nil;}
          if(v->overlayBackdrop){v->overlayBackdrop.frame=bounds;v->overlayBackdrop.backgroundColor=modalBackdropColor(*v);[root bringSubviewToFront:v->overlayBackdrop];}
          v->container.accessibilityViewIsModal=o.modal;
          const int handle=v->styleHandle;
          if(o.escape)((LBPortalSurface*)v->container).escapeAction=^{handleEvent(handle,18,int(DismissReason::Escape));declarative::update();};
          else ((LBPortalSurface*)v->container).escapeAction=nil;
          Rect anchor=o.fixed;
          if(o.anchor){auto it=views.find(o.anchor);if(it!=views.end()){auto a=[it->second->container convertRect:it->second->container.bounds toView:root];anchor={float(a.origin.x-safe.left),float(a.origin.y-safe.top),float(a.size.width),float(a.size.height)};}}
          const auto size=[v->container systemLayoutSizeFittingSize:UILayoutFittingCompressedSize];
          auto frame=detail::overlayFrame(o,viewport,{float(std::max<CGFloat>(1,size.width)),float(std::max<CGFloat>(1,size.height))},anchor,v->style.direction==Direction::RightToLeft);
          v->container.frame=CGRectMake(frame.x+safe.left,frame.y+safe.top,frame.width,frame.height);
          [root bringSubviewToFront:v->container];
        }
        // Native control actions and accessibility follow the active modal.
        updateEnabled();
        if(!std::exchange(pointerStyleOverlay,false))pointerDirty=true;
      });
    }

    void place(View& v, int parent, NSUInteger index) {
      UIView* root = host;
      if (!root) throw std::logic_error("UIKit scene is not connected");
      const auto oldParent = v.parent;
      if(isOverlayType(v.type)) {
        if(parent) {
          auto& p=record(parent);
          if(!isPanel(p.type))throw std::logic_error("Expected a UIKit panel parent");
          if(v.overlaySlot.superview){
            [(UIStackView*)v.overlaySlot.superview removeArrangedSubview:v.overlaySlot];[v.overlaySlot removeFromSuperview];
          }
          if(oldParent)std::erase(record(oldParent).children,v.styleHandle);
          if(index>p.children.size())throw std::logic_error("Invalid UIKit overlay index");
          p.children.insert(p.children.begin()+index,v.styleHandle);
          [(UIStackView*)p.content insertArrangedSubview:v.overlaySlot atIndex:index+generatedLeading(p)];
          v.parent=parent;
        }else v.parent=0;
        if(v.container.superview!=root)[root addSubview:v.container];
        v.container.translatesAutoresizingMaskIntoConstraints=YES;
        queueOverlayLayout();return;
      }
      if (parent) {
        auto& p = record(parent);
        if (!isPanel(p.type)) throw std::logic_error("Expected a UIKit panel parent");
        UIStackView* stack = (UIStackView*)p.content;
        if (v.parent == parent) {
          const NSUInteger current = [stack.arrangedSubviews indexOfObjectIdenticalTo:v.container];
          if (current == index+generatedLeading(p)) return;
          if (p.tableConstraints) {
            [NSLayoutConstraint deactivateConstraints:p.tableConstraints];
            p.tableConstraints=nil;
          }
          [stack removeArrangedSubview:v.container];
          std::erase(p.children,v.styleHandle);
        } else detach(v);
        if (index > p.children.size()) throw std::logic_error("Invalid UIKit child index");
        [stack insertArrangedSubview:v.container atIndex:index+generatedLeading(p)];
        p.children.insert(p.children.begin()+index,v.styleHandle);
        v.parent = parent;
      } else {
        if (v.container.superview == root && v.parent == 0) return;
        detach(v);
        [root addSubview:v.container];
        sceneRoot = &v;
        UILayoutGuide* area = root.safeAreaLayoutGuide;
        auto* bottom = [v.container.bottomAnchor constraintLessThanOrEqualToAnchor:area.bottomAnchor constant:-24];
        bottom.priority = UILayoutPriorityDefaultLow;
        auto* fillBottom = [v.container.bottomAnchor constraintEqualToAnchor:area.bottomAnchor constant:-24];
        fillBottom.priority = v.box.expand ? UILayoutPriorityDefaultHigh : 1;
        v.rootConstraints = @[
          [v.container.topAnchor constraintEqualToAnchor:area.topAnchor constant:24],
          [v.container.leadingAnchor constraintEqualToAnchor:area.leadingAnchor constant:24],
          [v.container.trailingAnchor constraintEqualToAnchor:area.trailingAnchor constant:-24], bottom, fillBottom
        ];
        [NSLayoutConstraint activateConstraints:v.rootConstraints];
      }
      updateListNumbers(oldParent);
      if (parent != oldParent) updateListNumbers(parent);
      updateTable(oldParent);
      updateTable(parent);
      if(oldParent && views.contains(oldParent)) projectDisclosure(record(oldParent));
      if(parent && views.contains(parent)) projectDisclosure(record(parent));
      if (v.type==Type::Table) updateTable(v.styleHandle);
      layout(v);
      updateEnabled();
    }

    void report(std::string_view message) {
      reset();
      UIView* root = host;
      if (!root) return;
      errorView = [[UILabel alloc] init];
      errorView.numberOfLines = 0;
      errorView.text = stringValue(message);
      errorView.translatesAutoresizingMaskIntoConstraints = NO;
      [root addSubview:errorView];
      auto* area = root.safeAreaLayoutGuide;
      [NSLayoutConstraint activateConstraints:@[
        [errorView.leadingAnchor constraintEqualToAnchor:area.leadingAnchor constant:24],
        [errorView.trailingAnchor constraintEqualToAnchor:area.trailingAnchor constant:-24],
        [errorView.topAnchor constraintEqualToAnchor:area.topAnchor constant:24]
      ]];
      NSLog(@"Ladybyte: %@", errorView.text);
    }

    NSString* imagePath(const std::string& uri) {
      NSString* relative = assets[stringValue(uri)];
      return relative ? [NSBundle.mainBundle.resourcePath stringByAppendingPathComponent:relative] : nil;
    }

    float dimension(double v) {
      if (v < 0 || !std::isfinite(v) || v > std::numeric_limits<float>::max())
        throw std::invalid_argument("Invalid UIKit layout dimension");
      return static_cast<float>(v);
    }

    float maximum(double v) {
      return v == unbounded ? unbounded : dimension(v);
    }

    float margin(double v) {
      if (!std::isfinite(v) || std::abs(v) > std::numeric_limits<float>::max())
        throw std::invalid_argument("Invalid UIKit margin");
      return static_cast<float>(v);
    }
  }  // namespace

  int createWidget(Type type) {
    mainThread();
    if (!host) throw std::logic_error("UIKit scene is not connected");
    if (serial == std::numeric_limits<int>::max()) throw std::overflow_error("UIKit handles exhausted");
    const int id = ++serial;
    auto v = std::make_unique<View>();
    v->type = type;
    v->styleHandle = id;
    if (isPanel(type)) {
      UIStackView* stack = [[UIStackView alloc] init];
      v->orientation = (type == Type::Toolbar || type==Type::Tr) ? Orientation::Horizontal : Orientation::Vertical;
      stack.axis = v->orientation == Orientation::Horizontal ? UILayoutConstraintAxisHorizontal : UILayoutConstraintAxisVertical;
      stack.alignment = UIStackViewAlignmentFill;
      stack.distribution = UIStackViewDistributionFill;
      if (type == Type::Toolbar) stack.backgroundColor = UIColor.secondarySystemBackgroundColor;
      v->content = stack;
    } else if ((type == Type::Label || isTextBlock(type))) {
      LBLinkLabel* label = [[LBLinkLabel alloc] init];
      label.linksEnabled = YES;
      label.linkAction = ^(NSInteger index){ handleEvent(id,10,index); };
      label.numberOfLines = 0;
      label.font = [UIFont preferredFontForTextStyle:UIFontTextStyleBody];
      if (isHeading(type)) {
        label.font = [UIFont boldSystemFontOfSize:label.font.pointSize * headingScale(type)];
        label.accessibilityTraits |= UIAccessibilityTraitHeader;
      }
      if (type == Type::Pre)
        label.font = [UIFont monospacedSystemFontOfSize:label.font.pointSize weight:UIFontWeightRegular];
      if (type == Type::Br) label.isAccessibilityElement = NO;
      label.adjustsFontForContentSizeCategory = YES;
      v->content = label;
    } else if (type == Type::Button || type == Type::FileInput || type==Type::Summary || isToggleButton(type)) {
      UIButton* button = [UIButton buttonWithType:UIButtonTypeSystem];
      UIButtonConfiguration* configuration = type == Type::Button || type == Type::FileInput
        ? [UIButtonConfiguration filledButtonConfiguration]
        : [UIButtonConfiguration plainButtonConfiguration];
      if (type == Type::Button || type == Type::FileInput) {
        // Use independent semantic colors rather than deriving the fill
        // from the title color. Both adapt to UIKit appearance changes.
        configuration.baseBackgroundColor = UIColor.secondarySystemFillColor;
        configuration.baseForegroundColor = UIColor.labelColor;
      }
      if (isToggleButton(type) || type==Type::Summary) {
        configuration.imagePadding = 8;
        button.contentHorizontalAlignment = UIControlContentHorizontalAlignmentLeading;
      }
      button.configuration = configuration;
      [button addAction:[UIAction actionWithHandler:^(UIAction*) {
        handleEvent(id, type==Type::Summary?17:0, 0);
        declarative::update();
      }] forControlEvents:UIControlEventPrimaryActionTriggered];
      v->content = button;
      v->control = button;
    } else if (type == Type::Switch) {
      UIStackView* stack = [[UIStackView alloc] init];
      stack.axis = UILayoutConstraintAxisHorizontal;
      stack.alignment = UIStackViewAlignmentCenter;
      stack.spacing = 8;
      UILabel* caption = [[UILabel alloc] init];
      caption.numberOfLines = 0;
      caption.font = [UIFont preferredFontForTextStyle:UIFontTextStyleBody];
      caption.adjustsFontForContentSizeCategory = YES;
      caption.isAccessibilityElement = NO; // VoiceOver reads the switch's label.
      caption.hidden = YES;
      UISwitch* control = [[UISwitch alloc] init];
      [control addAction:[UIAction actionWithHandler:^(UIAction*) {
        activateSwitch(id);
      }] forControlEvents:UIControlEventValueChanged];
      [stack addArrangedSubview:caption];
      [stack addArrangedSubview:control];
      v->content = stack;
      v->control = control;
      v->switchLabel = caption;
    } else if (type == Type::ColorPicker) {
      UIColorWell* picker = [[UIColorWell alloc] init];
      picker.supportsAlpha = YES;
      [picker addAction:[UIAction actionWithHandler:^(UIAction*) {
        if (!interactive(id)) return;
        UIColor* chosen = ((UIColorWell*)record(id).control).selectedColor;
        CGFloat r=0, g=0, b=0, a=1;
        if (chosen && [chosen getRed:&r green:&g blue:&b alpha:&a]) {
          handleEvent(id, 13, detail::colorNumber({channelByte(r), channelByte(g), channelByte(b), channelByte(a)}));
          declarative::update();
        }
      }] forControlEvents:UIControlEventValueChanged];
      v->content = v->control = picker;
    } else if (type == Type::DatePicker) {
      UIDatePicker* picker = [[UIDatePicker alloc] init];
      picker.datePickerMode = UIDatePickerModeDate;
      picker.preferredDatePickerStyle = UIDatePickerStyleCompact;
      picker.calendar = civilCalendar();
      picker.timeZone = picker.calendar.timeZone;
      picker.minimumDate = civilDate(10101);
      picker.maximumDate = civilDate(99991231);
      [picker addAction:[UIAction actionWithHandler:^(UIAction*) {
        if (!interactive(id)) return;
        handleEvent(id, 12, civilNumber(((UIDatePicker*)record(id).control).date));
        declarative::update();
      }] forControlEvents:UIControlEventValueChanged];
      v->content = v->control = picker;
    } else if (type == Type::TextInput || type == Type::TextArea) {
      v->editor = [[LBUIKitEditor alloc] initWithMultiline:type == Type::TextArea action:^(int event) {
        handleEvent(id, event, 0);
        declarative::update();
      }];
      [v->editor setSuggestionHost:host action:^(int index) {
        handleEvent(id, 11, index);
        declarative::update();
      }];
      [v->editor setDisplayedEmptyAction:^(BOOL empty) {
        if(!styles||!views.contains(id))return;
        if(styles->editorState(id,"displayedEmpty",{},empty)&&styles->requiresControlStateRefresh())
          dispatch_async(dispatch_get_main_queue(),^{if(styles)refreshStyles();});
      }];
      v->content = v->editor.view;
    } else if (type == Type::Slider || type == Type::ProgressBar || type == Type::Meter || type == Type::SpinBox) {
      v->numeric = [[LBUIKitNumber alloc] initWithType:type action:^(int event, double value) {
        handleEvent(id, event, value);
        declarative::update();
      }];
      if(type==Type::SpinBox)[v->numeric setRangeStateAction:^(RangeConstraintState state) {
        if(!styles||!views.contains(id))return;
        if(styles->rangeState(id,state)&&styles->requiresControlStateRefresh())
          dispatch_async(dispatch_get_main_queue(),^{if(styles)refreshStyles();});
      }];
      v->content = v->numeric.view;
    } else if (type == Type::ComboBox || type == Type::Select) {
      v->dropdown = [[LBUIKitDropdown alloc] initWithHost:host action:^(int index) {
        handleEvent(id, 6, index);
        declarative::update();
      }];
      [v->dropdown setOpenAction:^(BOOL open) {
        if(!styles||!views.contains(id))return;
        if(styles->attributeFlag(id,"pickerOpen",open)&&styles->requiresControlStateRefresh())
          dispatch_async(dispatch_get_main_queue(),^{if(styles)refreshStyles();});
      }];
      v->content = v->dropdown.view;
    } else if (isRuleType(type)) {
      v->content = [[UIView alloc] init];
      v->content.backgroundColor = UIColor.separatorColor;
      v->content.userInteractionEnabled = NO;
      v->content.isAccessibilityElement = NO;
      v->orientation = Orientation::Horizontal;
    } else if (type == Type::Canvas) {
      LBCanvasView* canvas = [[LBCanvasView alloc] init];
      canvas.canvasId = id;
      canvas.contentMode=UIViewContentModeRedraw;canvas.opaque=NO;canvas.clipsToBounds=YES;
      v->content=canvas;
    } else if ((type == Type::Image || type == Type::Picture)) {
      UIImageView* image = [[UIImageView alloc] init];
      image.clipsToBounds = YES;
      image.contentMode = UIViewContentModeScaleAspectFit;
      v->content = image;
    } else if (type == Type::Element) {
      v->content = [[UIView alloc] init];
    } else {
      throw std::invalid_argument("This widget is not implemented by the UIKit backend yet");
    }
    v->container = isOverlayType(type) ? [[LBPortalSurface alloc] init] : [[UIView alloc] init];
    if(isOverlayType(type)){v->overlaySlot=[[UIView alloc]init];v->overlaySlot.hidden=YES;v->container.hidden=YES;}
    if (isTableMetadata(type)) v->container.hidden=YES;
    v->container.tag = id;
    v->container.translatesAutoresizingMaskIntoConstraints = NO;
    v->surface = ios_detail::makeCssSurface();
    v->surface.translatesAutoresizingMaskIntoConstraints = NO;
    v->content.translatesAutoresizingMaskIntoConstraints = NO;
    [v->container addSubview:v->surface];
    [v->surface addSubview:v->content];
    v->appearance.emplace_back(v->content, true);
    if (type == Type::Li) {
      UILabel* marker = [[UILabel alloc] init];
      marker.translatesAutoresizingMaskIntoConstraints = NO;
      marker.font = [UIFont preferredFontForTextStyle:UIFontTextStyleBody];
      marker.semanticContentAttribute = UISemanticContentAttributeForceLeftToRight;
      marker.isAccessibilityElement = NO;
      marker.hidden = YES;
      v->listMarker = marker;
      [v->surface addSubview:marker];
      v->appearance.emplace_back(marker);
    }
    if (isList(type) || type == Type::Dl)
      v->content.accessibilityContainerType = UIAccessibilityContainerTypeList;
    if (v->switchLabel) {
      v->appearance.emplace_back(v->switchLabel);
      v->appearance.emplace_back(v->control);
    }
    if (v->editor && v->editor.controlView != v->content) {
      v->appearance.emplace_back(v->editor.controlView, true);
      if (auto* placeholder = v->editor.placeholderView) v->appearance.emplace_back(placeholder, false, true);
    }
    if (type == Type::SpinBox)
      for (UIView* child in ((UIStackView*)v->content).arrangedSubviews) v->appearance.emplace_back(child);
    auto& result = *v;
    views.emplace(id, std::move(v));
    std::optional<float> nativeFontSize;
    for(const auto& appearance:result.appearance) {
      if(appearance.font&&!appearance.placeholder) {
        nativeFontSize=float(appearance.font.pointSize);
        break;
      }
    }
    styles->add(id,type,nativeFontSize);
    layout(result);
    refreshStyle(id, result);
    return id;
  }

  void removeWidget(int id) noexcept {
    try {
      mainThread();
      auto found = views.find(id);
      if (found != views.end()) {
        [found->second->editor disconnect];
        [found->second->numeric disconnect];
        [found->second->dropdown disconnect];
        auto parent = found->second->parent;
        detach(*found->second);
        views.erase(found);
        if(styles) {
          styles->remove(id);
          if(parent&&styles->requiresSiblingRefresh())refreshStyles(structuralRefreshRoot(parent));
        }
        updateListNumbers(parent);
        updateTable(parent);
      }
    } catch (...) {}
  }

  bool interactive(int id) {
    mainThread();
    auto found = views.find(id);
    return found != views.end() && enabled(*found->second) && visible(*found->second) && insideModal(*found->second);
  }
  bool captureCanvasPointer(int id) {
    auto found=views.find(id);
    if(found==views.end() || found->second->type!=Type::Canvas || !interactive(id)) return false;
    auto* canvas=(LBCanvasView*)found->second->content;
    if(!(canvas.activeTouch!=nil))return false;
    [canvas lbCapture];return true;
  }


  bool hasImage(const std::string& uri) {
    mainThread();
    NSString* path = imagePath(uri);
    return path && [NSFileManager.defaultManager fileExistsAtPath:path];
  }

  bool selectOpen(int id) {
    mainThread();
    auto& v = record(id);
    if (!v.dropdown) throw std::logic_error("Expected a UIKit dropdown");
    return v.dropdown.isOpen;
  }
  FileSelectionResult takeFiles(int id) {
    mainThread();
    auto& v=record(id);
    return std::exchange(v.fileResult,std::optional<SelectedFiles>{});
  }

  std::string readText(int id) {
    mainThread();
    auto& v = record(id);
    if (!v.editor) throw std::logic_error("Expected a UIKit editor");
    return [v.editor readText];
  }

  std::size_t countGraphemes(std::string_view value) {
    mainThread();
    NSString* string = stringValue(value);
    __block std::size_t result = 0;
    [string enumerateSubstringsInRange:NSMakeRange(0, string.length)
      options:NSStringEnumerationByComposedCharacterSequences | NSStringEnumerationSubstringNotRequired
      usingBlock:^(NSString*, NSRange, NSRange, BOOL*) { ++result; }];
    return result;
  }

  bool systemDark() {
    mainThread();
    return host.traitCollection.userInterfaceStyle == UIUserInterfaceStyleDark;
  }

  void applyTheme(std::optional<ThemeTokens> tokens,std::optional<ThemeTokens> light,std::optional<ThemeTokens> dark) {
    mainThread();
    if (!styles || !host) throw std::logic_error("Theme host not connected");
    styles->setThemeTokens(std::move(tokens),std::move(light),std::move(dark));
    refreshStyles();
  }

  void apply(int id, const char* operation, const std::string& data, double number) {
    mainThread();
    const std::string_view op(operation);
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
      if (styles) styles->validateInline(data);
      else { ios_detail::StyleTree validation({}, {}, {}); validation.validateInline(data); }
      return;
    }
    if (id == 0) {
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

      if (op == "overlayRefresh") { queueOverlayLayout();return; }
      if (op == "reset") { reset(); return; }
      if (op == "start") {
        if (!host) throw std::logic_error("UIKit scene is not connected");
        return;
      }
      if (op == "error") { report(data); return; }
      throw std::logic_error("Unknown UIKit root operation");
    }
    auto& v = record(id);
    if(v.type==Type::Canvas) {
      auto* canvas=(LBCanvasView*)v.content;
      if(op=="canvasInvalidate"){[canvas lbInvalidate];return;}
      if(op=="canvasLayout"){[canvas lbLayout];return;}
      if(op=="canvasCapture"){[canvas lbCapture];return;}
      if(op=="canvasRelease"){[canvas lbRelease];return;}
    }
    if(v.type==Type::FileInput){
      if(op=="fileAccept"){v.fileOptions.accept=data;return;}
      if(op=="fileMultiple"){v.fileOptions.multiple=number!=0;return;}
      if(op=="fileClear"){++v.fileGeneration;v.fileResult=std::optional<SelectedFiles>{};return;}
      if(op=="fileChoose"){
        auto failed=[&]{v.fileResult=std::unexpected("Document picker is unavailable");handleEvent(id,19,0);};
        UIViewController* presenter=host.window.rootViewController;
        while(presenter.presentedViewController)presenter=presenter.presentedViewController;
        if(!presenter||activeFilePicker){failed();return;}
        const auto generation=++v.fileGeneration;
        UIDocumentPickerViewController* picker=[[UIDocumentPickerViewController alloc]
          initForOpeningContentTypes:fileContentTypes(v.fileOptions.accept) asCopy:NO];
        picker.allowsMultipleSelection=v.fileOptions.multiple;
        LBFilePickerDelegate* delegate=[[LBFilePickerDelegate alloc] init];
        delegate.completion=^(NSArray<NSURL*>* urls){
          activeFilePicker=nil;
          auto found=views.find(id);
          if(found==views.end()||found->second->fileGeneration!=generation)return;
          found->second->fileResult=urls?acquireFileURLs(urls):FileSelectionResult(std::optional<SelectedFiles>{});
          handleEvent(id,19,0);declarative::update();
        };
        activeFilePicker=delegate;
        picker.delegate=delegate;
        [presenter presentViewController:picker animated:YES completion:nil];
        return;
      }
    }
    if (op == "place") {
      if (!std::isfinite(number) || number < 0 || std::trunc(number) != number)
        throw std::invalid_argument("Invalid UIKit placement index");
      const int parent = std::stoi(data);
      const bool wasRoot = sceneRoot == &v;
      const int oldParent=v.parent;
      place(v,parent,static_cast<NSUInteger>(number));
      if(styles->place(id,parent,static_cast<size_t>(number))) {
        const bool siblings=styles->requiresSiblingRefresh();
        if(siblings&&oldParent&&oldParent!=parent)refreshStyles(structuralRefreshRoot(oldParent));
        refreshStyles(siblings&&parent?structuralRefreshRoot(parent):id);
      }
      // Root placement can change without changing the computed CSS (a
      // newly created node is initially parentless). Sync the paint target.
      if (wasRoot != (sceneRoot == &v)) applyAppearance(v);
      queueOverlayLayout();
      return;
    }
    if (op == "css") { if (styles->inlineStyle(id, data)) refreshStyles(id); }
    else if (op == "classes") { if (styles->classes(id, data)) refreshStyles(styles->requiresSiblingRefresh()&&v.parent?v.parent:id); }
    else if (op == "boundary") { if (styles->boundary(id, number != 0)) refreshStyles(id); }
    else if (op == "scope") { if (styles->scoped(id, data)) refreshStyles(id); }
    else if (op == "scopeInline") { if (styles->scopedInline(id, data)) refreshStyles(id); }
    else if (op == "finishScope") {}
    else if (op == "global") { if (styles->global(data)) refreshStyles(); }
    else if (op == "id") {
      accessibilityView(v).accessibilityIdentifier = stringValue(data);
      if (styles->identity(id, data)) refreshStyles(styles->requiresSiblingRefresh()&&v.parent?v.parent:id);
    }
    else if(op=="dataAttributes") {
      if(styles->dataAttributes(id,detail::decodeDataAttributes(data))&&styles->requiresAttributeRefresh())
        refreshStyles(styles->requiresSiblingRefresh()&&v.parent?v.parent:id);
    }
    else if(op=="formName") {
      if(styles->formName(id,data)&&styles->requiresAttributeRefresh())
        refreshStyles(styles->requiresSiblingRefresh()&&v.parent?v.parent:id);
    }
    else if(op=="buttonRole") {
      if(styles->buttonRole(id,static_cast<ButtonRole>(int(number)))&&styles->requiresControlStateRefresh())refreshStyles();
    }
    else if(op=="radioGroup") {
      if(styles->radioGroup(id,data)&&styles->requiresControlStateRefresh())refreshStyles();
    }
    else if (op == "formFocus") {
      auto* target = accessibilityView(v);
      [target becomeFirstResponder];
      rescanResponder=true;
      UIAccessibilityPostNotification(UIAccessibilityLayoutChangedNotification, target);
    }
    else if (op == "labelFor" && v.type == Type::Label) {
      LBLinkLabel* label = (LBLinkLabel*)v.content;
      if (data.empty()) label.associationAction = nil;
      else label.associationAction = ^{ handleEvent(id,14,0); declarative::update(); };
      [label setNeedsLayout];
    }
    else if (op == "name") { v.accessible = data; updateAccessibility(v); }
    else if (op.starts_with("rich")) {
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
        if(richChanged)refreshStyle(id,v);
        applyLabelDirection(v);
        updateAccessibility(v);
        layout(v);
      }
    }
    else if (op == "text") {
      const bool richChanged=styles->richText(id,nullptr);
      if(richChanged) {
        if(primaryPointerOwner==id)primaryPointerLink=primaryPointerInline=0;
        if(pointerHoverOwner==id){pointerHoverLink=pointerHoverInline=0;pointerDirty=true;}
      }
      v.rich.reset();
      if ((v.type == Type::Label || isTextBlock(v.type))) {
        v.text=data;
        if(richChanged)refreshStyle(id,v);
        applyLabelDirection(v);
      }
      else if (v.numeric || v.dropdown) { v.text = data; updateAccessibility(v); }
      else if (v.type == Type::Switch) {
        v.text = data;
        v.switchLabel.text = stringValue(data);
        v.switchLabel.hidden = data.empty();
        updateAccessibility(v);
      } else if(v.type==Type::Button) {
        v.text=data;
        projectButtonTitle(v);
        layout(v);
      } else if (v.type == Type::FileInput || v.type==Type::Summary || isToggleButton(v.type)) {
        UIButton* button = (UIButton*)v.control;
        UIButtonConfiguration* configuration = button.configuration;
        configuration.title = stringValue(data);
        button.configuration = configuration;
      }
      const bool textChanged=styles->authoredText(id,!data.empty());
      const bool directionChanged=styles->directionText(id,data);
      if((richChanged||directionChanged)&&styles->requiresDirectionRefresh())refreshStyles();
      else if((richChanged&&styles->requiresFunctionalRefresh())||(textChanged&&styles->requiresStructuralRefresh()))
        refreshStyles(v.parent?v.parent:id);
    } else if (op == "checked" && (isToggleButton(v.type) || v.type == Type::Switch)) {
      v.checked = number != 0;
      const bool changed=styles->attributeFlag(id,"checked",v.checked);
      if(changed&&styles->requiresControlStateRefresh())refreshStyles();
      else if(changed&&styles->requiresAttributeRefresh()&&styles->requiresSiblingRefresh())
        refreshStyles(v.parent?v.parent:id);
      else refreshStyle(id,v);
      updateToggle(v);
    } else if(op=="defaultChecked"&&(v.type==Type::CheckBox||v.type==Type::RadioButton)) {
      if(styles->attributeFlag(id,"defaultChecked",number!=0)&&styles->requiresControlStateRefresh())refreshStyles();
    } else if(op=="indeterminate"&&v.type==Type::CheckBox) {
      v.indeterminate=number!=0;
      const bool changed=styles->attributeFlag(id,"indeterminate",v.indeterminate);
      if(changed&&styles->requiresControlStateRefresh())refreshStyles();
      else refreshStyle(id,v);
      updateToggle(v);
    } else if(op=="indeterminate"&&v.type==Type::ProgressBar) {
      v.indeterminate=number!=0;
      [v.numeric apply:op number:number];
      const bool changed=styles->attributeFlag(id,"indeterminate",v.indeterminate);
      if(changed&&styles->requiresControlStateRefresh())refreshStyles();
    } else if (op == "columnSpan") {
      detail::validateTableSpan(static_cast<int>(number));
      v.columnSpan=static_cast<int>(number);
      updateTable(id);
    } else if (op == "headerScope") {
      // Preserve semantic header identity; native assistive table traversal is a later adapter.
    } else if (op=="disclosureOpen") {
      if(v.type!=Type::Details) throw std::invalid_argument("Expected Details");
      v.disclosureOpen=number!=0;
      styles->attributeFlag(id,"open",v.disclosureOpen);
      projectDisclosure(v);
      updateEnabled();
      queueOverlayLayout();
    } else if(op=="overlayOptions") {
      v.overlay=detail::decodeOverlay(data);
      if(styles->attributeFlag(id,"modal",v.overlay.modal)&&styles->requiresControlStateRefresh())refreshStyles();
      queueOverlayLayout();
    } else if(op=="overlayRaise") {v.overlayOrder=++overlaySerial;queueOverlayLayout();
    } else if (op == "visible") {
      if (v.visible != (number != 0)) {
        v.visible = number != 0;
        styles->attributeFlag(id,"visible",v.visible);
        v.container.hidden = !localVisible(v) || isTableMetadata(v.type);
        updateListNumbers(v.parent);
        updateTable(v.parent);
        if (sceneRoot == &v) refreshHostBackground();
        updateEnabled();
        queueOverlayLayout();
      }
    } else if (op == "enabled") {
      if (v.enabled != (number != 0)) { v.enabled = number != 0; styles->attributeFlag(id,"enabled",v.enabled); updateEnabled(); }
    }
    else if (op == "source" && (v.type == Type::Image || v.type == Type::Picture)) {
      if (data == v.source) return;
      UIImage* image = data.empty() ? nullptr : [UIImage imageWithContentsOfFile:imagePath(data)];
      if (!data.empty() && !image) throw std::invalid_argument("Unable to decode image " + data);
      ((UIImageView*)v.content).image = image;
      v.source = data;
    } else if (op == "alt" && (v.type == Type::Image || v.type == Type::Picture)) {
      v.alt = data; updateAccessibility(v);
    } else if (op == "imageFit" && (v.type == Type::Image || v.type == Type::Picture)) {
      UIViewContentMode mode;
      switch (static_cast<ImageFit>(static_cast<int>(number))) {
        case ImageFit::Natural: mode = UIViewContentModeCenter; break;
        case ImageFit::Stretch: mode = UIViewContentModeScaleToFill; break;
        case ImageFit::Contain: mode = UIViewContentModeScaleAspectFit; break;
        case ImageFit::Cover: mode = UIViewContentModeScaleAspectFill; break;
        default: throw std::invalid_argument("Invalid image fit");
      }
      v.content.contentMode = mode;
    } else if (op == "orientation" && isPanel(v.type)) {
      auto orientation = v.type==Type::Tr ? Orientation::Horizontal : static_cast<Orientation>(static_cast<int>(number));
      if (orientation == v.orientation) return;
      v.orientation = orientation;
      ((UIStackView*)v.content).axis = v.orientation == Orientation::Vertical
        ? UILayoutConstraintAxisVertical : UILayoutConstraintAxisHorizontal;
      for (auto& [childId, child] : views) if (child->parent == id) layout(*child);
      updateGeneratedBoxes(v);
    } else if (op == "spacing" && isPanel(v.type)) {
      v.spacing = dimension(number);
      ((UIStackView*)v.content).spacing = panelGap(v);
    }
    else if (op == "separatorAxis" && isRuleType(v.type)) {
      const auto orientation = static_cast<Orientation>(static_cast<int>(number));
      if (orientation != Orientation::Horizontal && orientation != Orientation::Vertical)
        throw std::invalid_argument("Invalid separator orientation");
      if (v.orientation != orientation) { v.orientation = orientation; layout(v); }
    } else if (op == "pickerValue" && v.type == Type::ColorPicker) {
      ((UIColorWell*)v.control).selectedColor = ios_detail::uiColor(detail::colorFromNumber(static_cast<std::uint32_t>(number)));
    } else if (op == "pickerValue" && v.type == Type::DatePicker) {
      [(UIDatePicker*)v.control setDate:civilDate(static_cast<int>(number)) animated:NO];
    } else if (v.numeric && (op == "min" || op == "max" || op == "step" || op == "value" || op == "spinRestore"))
      [v.numeric apply:op number:number];
    else if (v.dropdown && (op == "optionsBegin" || op == "option" || op == "optionValue" || op == "optionsGroup" || op == "optionsGroupEnd" || op == "optionsCommit" || op == "selectedIndex"))
      [v.dropdown apply:op data:data number:number];
    else if ((op == "validationState" || op == "validationInteracted") && v.editor) {
      if(styles->editorState(id,op,data,number)&&styles->requiresControlStateRefresh())refreshStyles();
    }
    else if (v.editor && (op == "suggestionsBegin" || op == "suggestion" || op == "suggestionLabel" || op == "suggestionsCommit" || op == "textValue" || op == "syncTextValue" || op == "restoreTextValue"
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
        updateAccessibility(v);
        if (v.presentation.style.placeholder||v.presentation.style.placeholderFromText) applyAppearance(v);
      }
    } else {
      const auto before = v.box;
      if (op == "expand") v.box.expand = number != 0;
      else if (op == "align") v.box.align = static_cast<Align>(static_cast<int>(number));
      else if (op == "minWidth") v.box.limits.min.width = dimension(number);
      else if (op == "minHeight") v.box.limits.min.height = dimension(number);
      else if (op == "maxWidth") v.box.limits.max.width = maximum(number);
      else if (op == "maxHeight") v.box.limits.max.height = maximum(number);
      else if (op == "marginTop") v.box.margin.top = margin(number);
      else if (op == "marginRight") v.box.margin.right = margin(number);
      else if (op == "marginBottom") v.box.margin.bottom = margin(number);
      else if (op == "marginLeft") v.box.margin.left = margin(number);
      else throw std::logic_error(std::string("Unsupported UIKit operation: ") + operation);
      if (v.box != before) {layout(v);refreshPercentageLayouts();}
    }
  }
}

namespace ladybyte::ui::ios_detail {
  void refreshDisplayMedia() {
    using namespace portable_detail;
    if(styles&&host&&styles->refreshMediaEnvironment())refreshStyles();
  }
  void observePointerEvent(UIEvent* event) noexcept {
    try {portable_detail::observeNativePointer(event);}
    catch(const std::exception& e){NSLog(@"Ladybyte pointer: %s",e.what());}
    catch(...){NSLog(@"Ladybyte pointer observation failed");}
  }
  void pointerLayoutChanged() noexcept {
    if(!portable_detail::pointerStyleLayout)portable_detail::pointerDirty=true;
    try {
      using namespace portable_detail;
      if(styles&&host) {
        const auto size=host.bounds.size;
        const auto safe=host.safeAreaInsets;
        if(styles->viewport({float(size.width),float(size.height)},Insets{float(safe.left),float(safe.top),float(safe.right),float(safe.bottom)}))refreshStyles();
      }
      refreshPercentageLayouts();
    }
    catch(const std::exception& e){NSLog(@"Ladybyte percentage layout: %s",e.what());}
    catch(...){NSLog(@"Ladybyte percentage layout failed");}
  }
  void cancelPointer() noexcept {
    portable_detail::primaryTouch=nil;
    portable_detail::primaryPointerOwner=0;
    portable_detail::hoverPresent=false;
    portable_detail::pointerDirty=true;
  }
  void bindHost(UIView* view, NSDictionary* paths, NSArray<NSString*>* globals) {
    portable_detail::mainThread();
    if (portable_detail::host && portable_detail::host != view)
      throw std::logic_error("The UIKit backend supports one active scene");
    portable_detail::nativeDataObservation.stop();
    std::vector<std::string> uris;
    for (NSString* uri in globals) {
      NSData* bytes = [uri dataUsingEncoding:NSUTF8StringEncoding allowLossyConversion:NO];
      if (!bytes || !bytes.length) throw std::invalid_argument("Invalid global stylesheet URI");
      uris.emplace_back(static_cast<const char*>(bytes.bytes), bytes.length);
    }
    auto next = std::make_unique<StyleTree>([paths](const std::string& uri) {
      NSString* relative = paths[portable_detail::stringValue(uri)];
      if (![relative hasSuffix:@".css"]) throw std::invalid_argument("Unknown stylesheet " + uri);
      NSString* path = [NSBundle.mainBundle.resourcePath stringByAppendingPathComponent:relative];
      NSData* bytes = [NSData dataWithContentsOfFile:path];
      if (!bytes) throw std::invalid_argument("Unable to read stylesheet " + uri);
      if (!bytes.length) return std::string{};
      return std::string(static_cast<const char*>(bytes.bytes), bytes.length);
    }, [](const std::string& warning) { NSLog(@"Ladybyte: %@", portable_detail::stringValue(warning)); }, uris, float([UIFont preferredFontForTextStyle:UIFontTextStyleBody].pointSize));
    auto* tree=next.get();
    next->setFontMetricLookup([tree](int handle,const BasicCssStyle& appearance,float size) {
      UIFont* original=nil;
      if(auto found=portable_detail::views.find(handle);found!=portable_detail::views.end())
        for(const auto& target:found->second->appearance)if(target.font&&!target.placeholder){original=target.font;break;}
      auto face=appearance;face.fontSize=size;
      UIFont* font=fontFor(original,face,*tree);
      auto measured=portable_detail::appleFontMetrics((__bridge CFStringRef)font.fontName,font.pointSize);
      if(font.xHeight>0)measured.xHeight=float(font.xHeight);
      if(font.capHeight>0)measured.capHeight=float(font.capHeight);
      return detail::cssFontMetrics(measured,size);
    });
    next->setForegroundLookup([](int handle,const BasicCssStyle& appearance)->std::optional<Color> {
      UIColor* native=UIColor.labelColor;
      UITraitCollection* traits=UITraitCollection.currentTraitCollection;
      if(auto found=portable_detail::views.find(handle);found!=portable_detail::views.end()) {
        traits=found->second->container.traitCollection;
        for(const auto& target:found->second->appearance) {
          if(target.placeholder)continue;
          UIColor* ink=target.button?target.button.baseForegroundColor:target.textColor;
          if(ink){native=ink;break;}
        }
      }
      const bool preferred=portable_detail::host?
        portable_detail::host.traitCollection.userInterfaceStyle==UIUserInterfaceStyleDark:
        UITraitCollection.currentTraitCollection.userInterfaceStyle==UIUserInterfaceStyleDark;
      const bool used=appearance.colorScheme?appearance.colorScheme->usedDark(preferred).value_or(preferred):preferred;
      traits=[UITraitCollection traitCollectionWithTraitsFromCollections:@[traits,
        [UITraitCollection traitCollectionWithUserInterfaceStyle:(used?UIUserInterfaceStyleDark:UIUserInterfaceStyleLight)]]];
      native=[native resolvedColorWithTraitCollection:traits];
      CGFloat r=0,g=0,b=0,a=0;
      if(![native getRed:&r green:&g blue:&b alpha:&a]) {
        if(![native getWhite:&r alpha:&a])return {};
        g=b=r;
      }
      auto byte=[](CGFloat v){return std::uint8_t(std::round(std::clamp(double(v),0.,1.)*255));};
      return Color{byte(r),byte(g),byte(b),byte(a)};
    });
    next->setPreferredDarkLookup([] {
      UIView* surface=portable_detail::host;
      UITraitCollection* traits=surface?surface.traitCollection:UITraitCollection.currentTraitCollection;
      return traits.userInterfaceStyle==UIUserInterfaceStyleDark;
    });
    next->setReducedMotionLookup([]()->std::optional<bool> {
      return bool(UIAccessibilityIsReduceMotionEnabled());
    });
    // Resolve from one coherent host snapshot, not an OS device read per
    // widget or rich-text style resolution.
    portable_detail::nativeInputCapabilities=portable_detail::readUIKitInputCapabilities();
    next->setInputCapabilitiesLookup([] {return portable_detail::nativeInputCapabilities;});
    portable_detail::nativeAccessibilityPreferences=portable_detail::readAppleAccessibilityPreferences();
    next->setAccessibilityPreferencesLookup([] {return portable_detail::nativeAccessibilityPreferences;});
    next->setReducedDataLookup([]()->std::optional<bool> {
      auto* window=portable_detail::host?portable_detail::host.window:nil;
      if(!window||window.hidden||!window.windowScene||
          window.windowScene.activationState!=UISceneActivationStateForegroundActive)return {};
      return portable_detail::nativeDataObservation.preference();
    });
    // Only the actual UIWindowScene's screen supplies display gamut.
    // Component depth and palette capacity remain independently unknown.
    next->setOutputCapabilitiesLookup([] {
      UIWindow* window=portable_detail::host?portable_detail::host.window:nil;
      return portable_detail::readUIKitScreenOutput(window,portable_detail::uiKitScreenIdentity(window));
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
      return portable_detail::readUIKitDisplayMode(portable_detail::host?portable_detail::host.window:nil);
    });
    next->setInvertedColorsLookup([] {
      return portable_detail::readUIKitInvertedColors(portable_detail::host?portable_detail::host.window:nil);
    });
    next->setOverflowCapabilitiesLookup([]()->css::MediaOverflowCapabilities {
      if(!NSThread.isMainThread)return {};
      using namespace portable_detail;
      // The app host is either the controller view or its direct startup
      // sibling container. Neither is a scroll view. Nested text/list
      // controls and arbitrary external embedding are not root scrolling.
      UIView* surface=host;
      UIWindow* window=surface?surface.window:nil;
      UIWindowScene* scene=window.windowScene;
      UIView* controllerView=window.rootViewController.viewIfLoaded;
      const bool associated=surface&&window&&scene&&
        [scene.windows containsObject:window]&&controllerView&&
        controllerView.window==window&&(surface==controllerView||surface.superview==controllerView)&&
        ![surface isKindOfClass:UIScrollView.class]&&![controllerView isKindOfClass:UIScrollView.class];
      return appleRootOverflowCapabilities(AppleRootOverflowModel::FixedSafeArea,associated);
    });
    next->setMediaResolutionLookup([]()->std::optional<double> {
      UIView* surface=portable_detail::host;
      if(!surface)return {};
      const auto scale=surface.traitCollection.displayScale;
      return scale>0?std::optional<double>{double(scale)}:std::nullopt;
    });
    next->setSystemColorLookup([](int handle,detail::SystemColor role,const BasicCssStyle& appearance)->std::optional<Color> {
      using C=detail::SystemColor;
      UIView* surface=portable_detail::host;
      if(auto found=portable_detail::views.find(handle);found!=portable_detail::views.end())surface=found->second->container;
      UITraitCollection* traits=surface?surface.traitCollection:UITraitCollection.currentTraitCollection;
      const bool preferred=portable_detail::host?
        portable_detail::host.traitCollection.userInterfaceStyle==UIUserInterfaceStyleDark:
        UITraitCollection.currentTraitCollection.userInterfaceStyle==UIUserInterfaceStyleDark;
      const bool used=appearance.colorScheme?appearance.colorScheme->usedDark(preferred).value_or(preferred):preferred;
      traits=[UITraitCollection traitCollectionWithTraitsFromCollections:@[traits,
        [UITraitCollection traitCollectionWithUserInterfaceStyle:(used?UIUserInterfaceStyleDark:UIUserInterfaceStyleLight)]]];
      UIColor* accent=surface.tintColor ?: UIColor.systemBlueColor;
      UIColor* native=UIColor.labelColor;
      bool contrast=false;
      switch(role) {
        case C::Canvas:case C::Field:native=UIColor.systemBackgroundColor;break;
        case C::CanvasText:case C::FieldText:case C::ButtonText:native=UIColor.labelColor;break;
        case C::ButtonFace:native=UIColor.secondarySystemBackgroundColor;break;
        case C::ButtonBorder:native=UIColor.separatorColor;break;
        case C::GrayText:native=UIColor.secondaryLabelColor;break;
        case C::LinkText:case C::VisitedText:case C::ActiveText:native=UIColor.linkColor;break;
        case C::AccentColor:case C::SelectedItem:case C::Highlight:native=accent;break;
        case C::AccentColorText:case C::SelectedItemText:case C::HighlightText:native=accent;contrast=true;break;
        case C::Mark:native=UIColor.systemYellowColor;break;
        case C::MarkText:native=UIColor.systemYellowColor;contrast=true;break;
      }
      native=[native resolvedColorWithTraitCollection:traits];
      CGFloat r=0,g=0,b=0,a=0;
      if(![native getRed:&r green:&g blue:&b alpha:&a]) {
        if(![native getWhite:&r alpha:&a])return {};
        g=b=r;
      }
      auto byte=[](CGFloat v){return std::uint8_t(std::round(std::clamp(double(v),0.,1.)*255));};
      const Color value{byte(r),byte(g),byte(b),byte(a)};
      return contrast?detail::contrastingSystemInk(value):value;
    });
    if (!portable_detail::host) portable_detail::hostBackground = view.backgroundColor;
    portable_detail::host = view;
    portable_detail::assets = paths;
    const auto safe=view.safeAreaInsets;
    next->viewport({float(view.bounds.size.width),float(view.bounds.size.height)},Insets{float(safe.left),float(safe.top),float(safe.right),float(safe.bottom)});
    portable_detail::styles = std::move(next);
    portable_detail::startFocusObservation();
    // Read the preference on the main queue; no viewport change is needed.
    // The observer belongs to this bound host and is removed on release.
    if(portable_detail::reducedMotionObserver)
      [NSNotificationCenter.defaultCenter removeObserver:portable_detail::reducedMotionObserver];
    __weak UIView* observedHost=view;
    portable_detail::reducedMotionObserver=[NSNotificationCenter.defaultCenter
      addObserverForName:UIAccessibilityReduceMotionStatusDidChangeNotification object:nil
      queue:NSOperationQueue.mainQueue usingBlock:^(NSNotification*) {
        using namespace portable_detail;
        if(!observedHost||host!=observedHost||!styles)return;
        try {if(styles->refreshMediaEnvironment())refreshStyles();}
        catch(const std::exception& e){NSLog(@"Ladybyte media preference: %s",e.what());}
        catch(...){NSLog(@"Ladybyte media preference refresh failed");}
      }];

    for(id token in portable_detail::inputCapabilityObservers)
      [NSNotificationCenter.defaultCenter removeObserver:token];
    const auto inputEpoch=++portable_detail::inputCapabilityEpoch;
    NSMutableArray* inputTokens=[NSMutableArray array];
    // GameController notifications report real connection changes, not
    // the most recently used input. Reactivation also resamples devices
    // that connected while the app/scene was suspended.
    NSMutableArray<NSNotificationName>* inputNames=[NSMutableArray arrayWithArray:
      @[UIApplicationDidBecomeActiveNotification,UISceneDidActivateNotification,
        UISceneWillDeactivateNotification,UISceneWillEnterForegroundNotification,
        UISceneDidEnterBackgroundNotification,UISceneDidDisconnectNotification,
        UIWindowDidBecomeVisibleNotification,UIWindowDidBecomeHiddenNotification,
        UIAccessibilityDarkerSystemColorsStatusDidChangeNotification,
        UIAccessibilityReduceTransparencyStatusDidChangeNotification,
        UIAccessibilityInvertColorsStatusDidChangeNotification,
        UIScreenDidConnectNotification,UIScreenDidDisconnectNotification,UIScreenModeDidChangeNotification]];
    if(@available(iOS 14.0,*)) {
      [inputNames addObject:GCMouseDidConnectNotification];
      [inputNames addObject:GCMouseDidDisconnectNotification];
    }
    auto refreshInput=^(NSNotification* note) {
      using namespace portable_detail;
      if(inputCapabilityEpoch!=inputEpoch||!observedHost||host!=observedHost||!styles)return;
      const bool windowChange=[note.name isEqualToString:UIWindowDidBecomeVisibleNotification]||
        [note.name isEqualToString:UIWindowDidBecomeHiddenNotification];
      const bool sceneChange=[note.name isEqualToString:UISceneDidActivateNotification]||
        [note.name isEqualToString:UISceneWillDeactivateNotification]||
        [note.name isEqualToString:UISceneWillEnterForegroundNotification]||
        [note.name isEqualToString:UISceneDidEnterBackgroundNotification]||
        [note.name isEqualToString:UISceneDidDisconnectNotification];
      // Read only the current bound window. If it has just detached,
      // allow the lifecycle notification to clear the old snapshot.
      UIWindow* currentWindow=observedHost.window;
      UIWindowScene* currentScene=currentWindow.windowScene;
      if(windowChange&&currentWindow&&note.object!=currentWindow)return;
      if(sceneChange&&currentScene&&note.object!=currentScene)return;
      try {
        if(!windowChange&&(!sceneChange||[note.name isEqualToString:UISceneDidActivateNotification])) {
          nativeInputCapabilities=readUIKitInputCapabilities();
          nativeAccessibilityPreferences=readAppleAccessibilityPreferences();
        }
        if(styles->refreshMediaEnvironment())refreshStyles();
      }
      catch(const std::exception& e){NSLog(@"Ladybyte input capabilities: %s",e.what());}
      catch(...){NSLog(@"Ladybyte input capability refresh failed");}
    };
    for(NSNotificationName name in inputNames)
      [inputTokens addObject:[NSNotificationCenter.defaultCenter addObserverForName:name object:nil
        queue:NSOperationQueue.mainQueue usingBlock:refreshInput]];
    portable_detail::inputCapabilityObservers=inputTokens;
    // Close the registration/sample race; an unchanged snapshot is cheap.
    refreshInput(nil);
    portable_detail::nativeDataObservation.start([observedHost] {
      using namespace portable_detail;
      if(!observedHost||host!=observedHost||!styles)return;
      if(styles->refreshMediaEnvironment())refreshStyles();
    });
  }

  void releaseHost() noexcept {
    try {
      portable_detail::mainThread();
      if(portable_detail::reducedMotionObserver) {
        [NSNotificationCenter.defaultCenter removeObserver:portable_detail::reducedMotionObserver];
        portable_detail::reducedMotionObserver=nil;
      }
      portable_detail::nativeDataObservation.stop();
      ++portable_detail::inputCapabilityEpoch;
      for(id token in portable_detail::inputCapabilityObservers)
        [NSNotificationCenter.defaultCenter removeObserver:token];
      portable_detail::inputCapabilityObservers=nil;
      portable_detail::nativeInputCapabilities={};
      portable_detail::nativeAccessibilityPreferences={};
      portable_detail::stopFocusObservation();
      portable_detail::reset();
      portable_detail::styles.reset();
      portable_detail::assets = nil;
      portable_detail::host = nil;
      portable_detail::hostBackground = nil;
    } catch (...) {}
  }

  void showError(const char* message) {
    portable_detail::report(message ? message : "Unknown Ladybyte error");
  }
}
