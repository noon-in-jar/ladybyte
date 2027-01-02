#pragma once
#include "choice_paint.h"
#include <ladybyte/ui/detail/css_values.h>
#include <ladybyte/ui/detail/rich_css.h>
#include <ladybyte/ui/document.h>
#include <ladybyte/css/ast.h>
#include <ladybyte/css/media.h>
#include <ladybyte/ui/theme_tokens.h>

#include <functional>
#include <map>
#include <memory>
#include <set>
#include <utility>

namespace ladybyte::ui::ios_detail {
  using detail::BasicCssStyle;

  struct UniformBorder {
      float width{}, radius{};
      std::optional<Color> color;
      bool mixedSides{}, mixedCorners{}, outline{};
      std::optional<detail::Frame> cornerShape;
      bool operator==(const UniformBorder&) const = default;
  };
  UniformBorder uniformBorder(const BasicCssStyle&);

  // An authored root color belongs to the scene, not both the root surface
  // and scene (which would blend translucent colors twice).
  struct BackgroundPaint {
      std::optional<Color> scene, surface;
      bool suppressNative{};
  };
  BackgroundPaint backgroundPaint(const BasicCssStyle&, bool sceneRoot, bool visible);

  // Private portable presentation result: the CSS cascade stays authored,
  // while byte paint and semantic used roles are a separate copy.
  // Native control decoration is independent of ordinary text paint.
  // The host may expose only a subset of these roles through public APIs.
  struct ForcedControlPaint {
    Color active, track, indicator, onIndicator, thumb;
    bool operator==(const ForcedControlPaint&) const = default;
  };
  struct ForcedEditorPaint {
    Color caret,selection,selectedText;
    bool operator==(const ForcedEditorPaint&) const = default;
  };
  // Native stepper/picker sub-control channels. Literal selected colors
  // are application data and never pass through this projection.
  struct ForcedPickerPaint {
    Color field,fieldInk,buttonFace,buttonInk,disabledInk,highlight,highlightInk;
    bool disabled{};
    bool operator==(const ForcedPickerPaint&) const = default;
    struct Button {
      Color background,foreground;
      bool operator==(const Button&) const = default;
    };
    Button button(bool pressed,bool enabled=true) const {
      const bool active=enabled&&!disabled;
      return {active&&pressed?highlight:buttonFace,
        !active?disabledInk:pressed?highlightInk:buttonInk};
    }
    Color accent() const { return disabled?disabledInk:highlight; }
  };
  struct UsedStyle {
    BasicCssStyle style;
    std::optional<detail::ForcedPaintColor> ink,surface;
    // Supplemental native keyboard-focus cue, not CSS outline support.
    std::optional<Color> focusRing;
    std::optional<ForcedControlPaint> control;
    std::optional<ForcedEditorPaint> editor;
    std::optional<ForcedChoicePaint> choice;
    std::optional<ForcedPickerPaint> picker;
    // UIKit already has a default dimming scrim. AppKit only paints an
    // authored backdrop; don't create one merely because a palette exists.
    std::optional<Color> defaultModalBackdrop;
    // Opaque viewport baseline, separate from the authored root brush.
    std::optional<Color> sceneCanvas;
    std::array<bool,2> generatedNativeInk{};
    bool operator==(const UsedStyle&) const = default;
  };
  // Preserve the author box geometry and existing unsupported mixed-side
  // policy; the native surface only receives safely uniform used paint.
  UniformBorder presentationBorder(const UniformBorder& author,const UsedStyle&);
  // Composite a used root brush exactly once over the forced Canvas so
  // a clear/translucent root cannot expose the unforced native host.
  BackgroundPaint usedBackgroundPaint(const UsedStyle&,bool sceneRoot,bool visible);

  /// Renderer-independent projection of the native basic style cascade.
  /// The scene provides only bundled stylesheet bytes; no URL fetching.
  class StyleTree {
    public:
      using Loader = std::function<std::string(const std::string&)>;
      using Warning = std::function<void(const std::string&)>;
      StyleTree(Loader, Warning, const std::vector<std::string>& manifest, float nativeDefaultFontSize = 16.f);
      using FontMetricLookup=std::function<detail::FontMetricReferences(int,const BasicCssStyle&,float)>;
      void setFontMetricLookup(FontMetricLookup lookup) {fontMetricLookup_=std::move(lookup);}
      using ForegroundLookup=std::function<std::optional<Color>(int,const BasicCssStyle&)>;
      void setForegroundLookup(ForegroundLookup lookup){foregroundLookup_=std::move(lookup);}
      using SystemColorLookup=std::function<std::optional<Color>(int,detail::SystemColor,const BasicCssStyle&)>;
      void setSystemColorLookup(SystemColorLookup lookup){systemColorLookup_=std::move(lookup);}
      using PreferredDarkLookup=std::function<bool()>;
      void setPreferredDarkLookup(PreferredDarkLookup lookup){preferredDarkLookup_=std::move(lookup);propertyRegistry_.reset();}
      using MediaResolutionLookup=std::function<std::optional<double>()>;
      void setMediaResolutionLookup(MediaResolutionLookup lookup){mediaResolutionLookup_=std::move(lookup);propertyRegistry_.reset();}
      using ReducedMotionLookup=std::function<std::optional<bool>()>;
      void setReducedMotionLookup(ReducedMotionLookup lookup){reducedMotionLookup_=std::move(lookup);propertyRegistry_.reset();}
      using InputCapabilitiesLookup=std::function<css::MediaInputCapabilities()>;
      void setInputCapabilitiesLookup(InputCapabilitiesLookup lookup){inputCapabilitiesLookup_=std::move(lookup);propertyRegistry_.reset();}
      using AccessibilityPreferencesLookup=std::function<css::MediaAccessibilityPreferences()>;
      void setAccessibilityPreferencesLookup(AccessibilityPreferencesLookup lookup){accessibilityPreferencesLookup_=std::move(lookup);propertyRegistry_.reset();}
      using OutputCapabilitiesLookup=std::function<css::MediaOutputCapabilities()>;
      void setOutputCapabilitiesLookup(OutputCapabilitiesLookup lookup){outputCapabilitiesLookup_=std::move(lookup);propertyRegistry_.reset();}
      using RendererColorLookup=std::function<css::MediaColorCapabilities()>;
      void setRendererColorLookup(RendererColorLookup lookup){rendererColorLookup_=std::move(lookup);propertyRegistry_.reset();}
      using VideoColorLookup=std::function<css::MediaVideoCapabilities()>;
      void setVideoColorLookup(VideoColorLookup lookup){videoColorLookup_=std::move(lookup);propertyRegistry_.reset();}
      using DisplayModeLookup=std::function<std::optional<css::MediaDisplayMode>()>;
      void setDisplayModeLookup(DisplayModeLookup lookup){displayModeLookup_=std::move(lookup);propertyRegistry_.reset();}
      using UpdateCapabilityLookup=std::function<std::optional<css::MediaUpdate>()>;
      void setUpdateCapabilityLookup(UpdateCapabilityLookup lookup){updateCapabilityLookup_=std::move(lookup);propertyRegistry_.reset();}
      using OverflowCapabilitiesLookup=std::function<css::MediaOverflowCapabilities()>;
      void setOverflowCapabilitiesLookup(OverflowCapabilitiesLookup lookup){overflowCapabilitiesLookup_=std::move(lookup);propertyRegistry_.reset();}
      using InvertedColorsLookup=std::function<std::optional<bool>()>;
      void setInvertedColorsLookup(InvertedColorsLookup lookup){invertedColorsLookup_=std::move(lookup);propertyRegistry_.reset();}
      using EnvironmentBlendingLookup=std::function<std::optional<css::MediaEnvironmentBlending>()>;
      void setEnvironmentBlendingLookup(EnvironmentBlendingLookup lookup){environmentBlendingLookup_=std::move(lookup);propertyRegistry_.reset();}
      using NavControlsLookup=std::function<std::optional<css::MediaNavControls>()>;
      void setNavControlsLookup(NavControlsLookup lookup){navControlsLookup_=std::move(lookup);propertyRegistry_.reset();}
      using ScriptingLookup=std::function<std::optional<css::MediaScripting>()>;
      void setScriptingLookup(ScriptingLookup lookup){scriptingLookup_=std::move(lookup);propertyRegistry_.reset();}
      using ViewportSegmentsLookup=std::function<css::MediaViewportSegments()>;
      void setViewportSegmentsLookup(ViewportSegmentsLookup lookup){viewportSegmentsLookup_=std::move(lookup);propertyRegistry_.reset();}
      using DisplayCharacteristicsLookup=std::function<css::MediaDisplayCharacteristics()>;
      void setDisplayCharacteristicsLookup(DisplayCharacteristicsLookup lookup){displayCharacteristicsLookup_=std::move(lookup);propertyRegistry_.reset();}
      using ReducedDataLookup=std::function<std::optional<bool>()>;
      void setReducedDataLookup(ReducedDataLookup lookup){reducedDataLookup_=std::move(lookup);propertyRegistry_.reset();}
      /// Refresh host media preferences even when the viewport is unchanged.
      /// True tells the bridge to reapply the entire retained tree.
      bool refreshMediaEnvironment();
      void reset();
      bool direction(int handle, std::optional<Direction>);
      bool language(int handle,std::optional<std::string>);
      void setThemeTokens(std::optional<ThemeTokens> tokens,std::optional<ThemeTokens> light={},std::optional<ThemeTokens> dark={}) {
        themeTokens_=std::move(tokens);lightTokens_=std::move(light);darkTokens_=std::move(dark);
      }
      void add(int handle, Type, std::optional<float> nativeFontSize = {});
      void remove(int handle);
      bool place(int handle, int parent, std::optional<size_t> index = {});
      bool requiresFunctionalRefresh() const { return functionalRulesSeen_||validationRulesSeen_||focusRulesSeen_||pointerRulesSeen_; }
      bool richText(int handle,const core::RichText*);
      bool requiresSiblingRefresh() const { return siblingRulesSeen_||structuralRulesSeen_||validationRulesSeen_||focusRulesSeen_||pointerRulesSeen_; }
      bool requiresStructuralRefresh() const { return structuralRulesSeen_; }
      bool authoredText(int handle,bool nonempty);
      bool directionText(int handle,std::string_view text);
      bool directionPassword(int handle,bool password);
      // Editor projection tracks displayed value emptiness, never its contents.
      bool editorState(int handle,std::string_view operation,std::string_view data,double number);
      bool rangeState(int handle, RangeConstraintState state);
      // The host supplies the actual authored owner of native focus,
      // not a request to change native focus.
      bool focus(int handle,bool visible,std::size_t link=0);
      bool requiresFocusRefresh() const { return focusRulesSeen_||bool(forcedPalette_); }
      bool pointerState(int hovered,int active,std::size_t hoverLink=0,std::size_t activeLink=0,
        std::size_t hoverInline=0,std::size_t activeInline=0);
      bool requiresPointerRefresh() const { return pointerRulesSeen_; }
      bool requiresDirectionRefresh() const { return directionRulesSeen_; }
      bool dataAttributes(int handle,DataAttributes);
      bool formName(int handle,const std::string&);
      bool buttonRole(int handle,ButtonRole role);
      bool radioGroup(int handle,const std::string& group);
      bool attributeFlag(int handle,std::string_view flag,bool value);
      bool requiresAttributeRefresh() const { return attributeRulesSeen_; }
      bool requiresControlStateRefresh() const { return controlStateRulesSeen_||focusRulesSeen_||pointerRulesSeen_; }
      bool identity(int handle, const std::string&);
      bool classes(int handle, const std::string&);
      void validateInline(std::string_view);
      bool inlineStyle(int handle, std::string_view);
      bool boundary(int handle, bool);
      bool scoped(int handle, const std::string&);
      bool scopedInline(int handle, const std::string&);
      bool global(const std::string&);
      void setDocumentStyles(const std::vector<document::StyleSheet>&);
      bool viewport(SizeReference value,std::optional<Insets> safeArea={}) {
        auto references=ViewportUnitReferences::fixed(value);references.safeArea=safeArea;
        return viewportUnits(references);
      }
      bool viewportUnits(ViewportUnitReferences value);
      BasicCssStyle resolve(int handle, State state = {}) const;
      // Internal renderer test boundary. Never sets the actual media mode;
      // Apple increase-contrast alone is not a forced-color palette.
      bool setForcedPaletteForTesting(std::shared_ptr<const detail::ForcedPalette>);
      std::optional<Color> forcedSceneCanvas() const {
        return forcedPalette_?forcedPalette_->get(detail::SystemColor::Canvas):std::nullopt;
      }
      UsedStyle resolveUsed(int handle, State state = {}) const;
      UsedStyle resolveUsed(int handle, State state,const BasicCssStyle& author) const;
      core::RichText::Resolver richResolver(int handle, detail::RichFontBase base, const core::RichText& rich,
        std::shared_ptr<detail::RichColorStates> colors = {}, bool usedPaint = false) const;
      // The author resolver remains available for computed styles. Native
      // attributed text uses the same cascade with separate used paint.
      core::RichText::Resolver richUsedResolver(int handle, detail::RichFontBase base, const core::RichText& rich,
        std::shared_ptr<detail::RichColorStates> colors = {}) const {
        return richResolver(handle,std::move(base),rich,std::move(colors),true);
      }
      core::InlineStyle richInitial(int handle) const;
      core::InlineStyle richUsedInitial(int handle) const;
      void warn(std::string);
    private:
      struct Declarations {
          std::vector<css::Node> raw;
          BasicCssStyle simple;
          bool dynamic{};
      };
      struct Rule {
          detail::CssSelector selector;
          Declarations declarations;
          detail::PseudoElement pseudo=detail::PseudoElement::None;
          std::size_t layerOrdinal{};
          detail::ScopePath scopes;
      };
      struct Sheet {
        css::Stylesheet syntax;
        std::vector<Rule> rules;
        bool hasLayers{},hasRegistrations{},hasMedia{};
        css::SupportsSelection supports;
      };
      using Sheets = std::vector<std::pair<std::string, std::shared_ptr<const Sheet>>>;
      struct Node {
          Type type;
          std::optional<float> nativeFontSize;
          ButtonRole buttonRole=ButtonRole::Action;
          std::string radioGroup;
          std::optional<Direction> direction;
          std::optional<std::string> language;
          std::optional<Direction> textDirection;
          bool password{},readOnly{},required{},placeholder{},valueEmpty=true;
          ValidationState validation=ValidationState::Valid;
          bool validationInteracted{};
          RangeConstraintState rangeConstraint=RangeConstraintState::InRange;
          int parent{};
          std::vector<int> children;
          std::string id, declarations;
          std::vector<std::string> classes;
          Declarations local;
          bool boundary{},hasAuthoredText{};
          bool enabled=true,visible=true,checked{},defaultChecked{},indeterminate{},open{},pickerOpen{},modal{};
          std::string formName;
          DataAttributes dataAttributes;
          std::optional<core::RichText> rich;
          std::vector<core::RichText::InlineRange> inlineRanges;
          Sheets scopes;
      };
      BasicCssStyle resolveImpl(int handle, State, css::CustomProperties* = nullptr, const Node** scope = nullptr, std::optional<float>* rootFont = nullptr,detail::FontMetricProvider* rootMetric=nullptr,detail::LineMetricProvider* rootLine=nullptr,css::RegisteredProperties* registrations=nullptr) const;
      State selectorState(const Node&) const;
      detail::InlineInteractionState inlineInteraction(const Node&) const;
      void observeSelector(const detail::CssSelector&, std::string_view source);
      detail::SelectorNode selectorNode(const Node&,bool siblings=true,bool structure=true,bool attributes=true,bool functional=true) const;
      Declarations declarations(const css::Node&);
      void appendRules(Sheet&,const css::Node&,detail::CssSelector,std::size_t layerOrdinal,bool warnUnsupportedGenerated=false,const detail::ScopePath& scopes={});
      void compileSheet(Sheet&,bool warnUnsupported=false);
      Declarations parseInline(std::string_view);
      std::shared_ptr<const Sheet> acquire(const std::string&);
      bool append(Sheets&, const std::string&);
      Loader loader_;
      Warning warning_;
      std::set<std::string> warnings_, loading_;
      std::map<std::string, std::shared_ptr<const Sheet>> cache_;
      Sheets manifest_, globals_, documentStyles_;
      mutable std::shared_ptr<const css::PropertyRegistry> propertyRegistry_;
      std::map<int, Node> nodes_;
      Direction direction_ = Direction::LeftToRight;
      std::string language_;
      std::optional<ThemeTokens> themeTokens_,lightTokens_,darkTokens_;
      float nativeDefaultFontSize_;
      FontMetricLookup fontMetricLookup_;
      ForegroundLookup foregroundLookup_;
      SystemColorLookup systemColorLookup_;
      PreferredDarkLookup preferredDarkLookup_;
      MediaResolutionLookup mediaResolutionLookup_;
      ReducedMotionLookup reducedMotionLookup_;
      InputCapabilitiesLookup inputCapabilitiesLookup_;
      AccessibilityPreferencesLookup accessibilityPreferencesLookup_;
      OutputCapabilitiesLookup outputCapabilitiesLookup_;
      RendererColorLookup rendererColorLookup_;
      VideoColorLookup videoColorLookup_;
      DisplayModeLookup displayModeLookup_;
      UpdateCapabilityLookup updateCapabilityLookup_;
      OverflowCapabilitiesLookup overflowCapabilitiesLookup_;
      InvertedColorsLookup invertedColorsLookup_;
      EnvironmentBlendingLookup environmentBlendingLookup_;
      NavControlsLookup navControlsLookup_;
      ScriptingLookup scriptingLookup_;
      ViewportSegmentsLookup viewportSegmentsLookup_;
      DisplayCharacteristicsLookup displayCharacteristicsLookup_;
      ReducedDataLookup reducedDataLookup_;
      mutable std::optional<bool> mediaDark_;
      mutable std::optional<double> mediaDppx_;
      mutable std::optional<bool> mediaReducedMotion_;
      mutable css::MediaInputCapabilities mediaInput_;
      mutable css::MediaAccessibilityPreferences mediaAccessibility_;
      mutable css::MediaOutputCapabilities mediaOutput_;
      mutable css::MediaColorCapabilities mediaRendererColor_;
      mutable css::MediaVideoCapabilities mediaVideoColor_;
      mutable std::optional<css::MediaDisplayMode> mediaDisplayMode_;
      mutable std::optional<css::MediaUpdate> mediaUpdate_;
      mutable css::MediaOverflowCapabilities mediaOverflow_;
      mutable std::optional<bool> mediaInvertedColors_;
      mutable std::optional<css::MediaEnvironmentBlending> mediaEnvironmentBlending_;
      mutable std::optional<css::MediaNavControls> mediaNavControls_;
      mutable std::optional<css::MediaScripting> mediaScripting_;
      mutable css::MediaViewportSegments mediaSegments_;
      mutable css::MediaDisplayCharacteristics mediaDisplayCharacteristics_;
      mutable std::optional<bool> mediaReducedData_;
      // Track the last bridge viewport notification separately: resolving
      // one widget must not consume the full-tree host-change signal.
      std::optional<bool> viewportMediaDark_;
      std::optional<double> viewportMediaDppx_;
      std::optional<bool> viewportMediaReducedMotion_;
      css::MediaInputCapabilities viewportMediaInput_;
      css::MediaAccessibilityPreferences viewportMediaAccessibility_;
      css::MediaOutputCapabilities viewportMediaOutput_;
      css::MediaColorCapabilities viewportMediaRendererColor_;
      css::MediaVideoCapabilities viewportMediaVideoColor_;
      std::optional<css::MediaDisplayMode> viewportMediaDisplayMode_;
      std::optional<css::MediaUpdate> viewportMediaUpdate_;
      css::MediaOverflowCapabilities viewportMediaOverflow_;
      std::optional<bool> viewportMediaInvertedColors_;
      std::optional<css::MediaEnvironmentBlending> viewportMediaEnvironmentBlending_;
      std::optional<css::MediaNavControls> viewportMediaNavControls_;
      std::optional<css::MediaScripting> viewportMediaScripting_;
      css::MediaViewportSegments viewportMediaSegments_;
      css::MediaDisplayCharacteristics viewportMediaDisplayCharacteristics_;
      std::optional<bool> viewportMediaReducedData_;
      css::MediaEnvironment currentMediaEnvironment() const;
      bool preferredDark() const {return themeTokens_?themeTokens_->dark:preferredDarkLookup_?preferredDarkLookup_():false;}
      std::optional<Color> systemColor(int,detail::SystemColor,const BasicCssStyle&) const;
      std::optional<Color> nativeForeground(int,const BasicCssStyle&) const;
      std::shared_ptr<const detail::ForcedPalette> forcedPalette_;
      ViewportUnitReferences viewport_;
      // Conservative, monotonic flag also covers cached/reused stylesheets.
      bool mediaRulesSeen_{},siblingRulesSeen_{},structuralRulesSeen_{},attributeRulesSeen_{},functionalRulesSeen_{},controlStateRulesSeen_{},directionRulesSeen_{},validationRulesSeen_{},focusRulesSeen_{},pointerRulesSeen_{};
      int focusedHandle_{},hoveredHandle_{},activeHandle_{};
      std::size_t focusedLink_{};
      std::size_t hoveredLink_{},activeLink_{},hoveredInline_{},activeInline_{};
      bool focusVisible_{};
  };
}
