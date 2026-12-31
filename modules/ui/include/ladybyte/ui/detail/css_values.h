#pragma once
namespace ladybyte::css { struct Node; namespace detail { struct LengthExpression; struct ColorExpression; enum class SystemColor; } }
#include <ladybyte/graphics/color.h>
#include <ladybyte/css/detail/color_value.h>
#include <ladybyte/css/property.h>
#include <ladybyte/css/supports.h>
#include <ladybyte/core/rich_text.h>
#include <ladybyte/ui/layout_types.h>
#include <ladybyte/ui/widget_types.h>
#include <ladybyte/ui/detail/font_metrics.h>

#include <array>
#include <limits>
#include <functional>
#include <cstdint>
#include <optional>
#include <memory>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace ladybyte::ui {
  using graphics::Color;
  enum class BorderStyle { None, Hidden, Solid, Dashed, Dotted };
  namespace detail {
    using SystemColor=css::detail::SystemColor;
    using SystemColorResolver=std::function<std::optional<Color>(SystemColor)>;
    using ComputedColor=css::detail::FunctionalColor;
    inline std::optional<ComputedColor> computedSrgb(std::optional<Color> value) {
      if(!value)return {};
      return css::detail::srgbColorValue(value->red,value->green,value->blue,value->alpha);
    }

    struct RetainedColor {
        std::shared_ptr<const css::detail::ColorExpression> expression;
        explicit operator bool() const { return bool(expression); }
        bool operator==(const RetainedColor&) const;
    };

    struct Line {
        std::optional<float> width;
        std::optional<BorderStyle> style;
        std::optional<Color> color;
        bool currentColor{};
        std::optional<SystemColor> systemColor;
        std::optional<ComputedColor> colorValue;
        RetainedColor colorExpression;
        // Resolved author system role; the pending role remains separate.
        std::optional<SystemColor> computedSystem;
        bool operator==(const Line&) const = default;
    };
    struct RetainedLength {
        std::shared_ptr<const css::detail::LengthExpression> expression;
        explicit operator bool() const { return bool(expression); }
        bool operator==(const RetainedLength&) const;
        std::optional<float> resolve(std::optional<float> reference) const;
    };
    struct RadiusAxes {
        std::optional<float> vertical;
        std::optional<double> horizontalPercent, verticalPercent;
        RetainedLength horizontalMath,verticalMath;
        bool operator==(const RadiusAxes&) const = default;
        bool relativeOrElliptical() const {
          return vertical || horizontalPercent || verticalPercent || horizontalMath || verticalMath;
        }
    };
    struct CornerRadius {
        float x{}, y{};
        bool operator==(const CornerRadius&) const = default;
    };
    using CornerRadii = std::array<CornerRadius, 4>;
    struct Frame {
        // Clockwise from top for sides and top left for corners.
        std::array<Line, 4> sides{};
        std::array<std::optional<float>, 4> corners{};
        Line outline{};
        std::optional<float> offset;
        std::array<RadiusAxes, 4> radiusAxes{};
        bool operator==(const Frame&) const = default;
    };

    // Resolve percentages against the used border box, then proportionally
    // reduce all radii together when neighboring corner arcs overlap.
    CornerRadii normalizeCornerRadii(Size, CornerRadii);
    CornerRadii resolveCornerRadii(const Frame&, Size, float fallback=0);

    // Supported light/dark alternatives in CSS preference order.
    // Unknown custom scheme identifiers are valid but not implemented.
    enum class ForcedColorAdjust { Auto, None, PreserveParentColor };

    struct ColorScheme {
        bool light{},dark{},firstDark{},only{};
        std::optional<bool> usedDark(bool preferredDark) const {
          if(light&&dark)return preferredDark;
          if(light)return false;
          if(dark)return true;
          return {};
        }
        // Native system surfaces with both alternatives stay adaptive.
        std::optional<bool> forcedDark() const {
          return light==dark?std::nullopt:std::optional(dark);
        }
        bool operator==(const ColorScheme&) const = default;
    };
    ColorScheme parseColorScheme(std::string_view);

    enum class PseudoElement { None, Before, After, Placeholder, Marker, Backdrop };
    // Percentage dimensions remain typed through the cascade. Each value
    // stores a fraction (50% = .5), paired with a resolved absolute slot.
    struct PercentageDimensions {
        std::optional<double> width, height, minWidth, maxWidth, minHeight, maxHeight;
        RetainedLength widthMath,heightMath,minWidthMath,maxWidthMath,minHeightMath,maxHeightMath;
        bool any() const { return width||height||minWidth||maxWidth||minHeight||maxHeight||
          widthMath||heightMath||minWidthMath||maxWidthMath||minHeightMath||maxHeightMath; }
        bool operator==(const PercentageDimensions&) const = default;
    };

    using PercentageEdges=std::array<std::optional<double>,4>; // left, top, right, bottom
    using RetainedEdges=std::array<RetainedLength,4>;
    struct PercentageSpacing {
        PercentageEdges padding{},margin{};
        std::optional<double> gap;
        RetainedEdges paddingMath{},marginMath{};
        RetainedLength gapMath;
        bool relativeGap() const {return gap.has_value()||bool(gapMath);}
        bool any() const {
          for(const auto& edge:padding)if(edge)return true;
          for(const auto& edge:margin)if(edge)return true;
          for(const auto& edge:paddingMath)if(edge)return true;
          for(const auto& edge:marginMath)if(edge)return true;
          return relativeGap();
        }
        bool operator==(const PercentageSpacing&) const = default;
    };

    // Presentation-only content attached to an originating authored node.
    // Present is independent of text: an empty CSS string still creates a box.
    struct GeneratedText {
        std::string text;
        std::optional<Color> color, background;
        Insets padding{};
        Constraints limits{};
        float radius{};
        bool present{};
        // Preserve computed lengths independently of the resolved fallback
        // snapshot. Intrinsic reference axes do not become definite on resize.
        std::optional<float> width,height,minWidth,maxWidth,minHeight,maxHeight;
        PercentageDimensions percentages;
        PercentageEdges paddingPercentages;
        RetainedEdges paddingMath;
        std::optional<Frame> cornerShape;
        std::optional<ComputedColor> colorValue,backgroundValue;
        std::optional<SystemColor> colorRole,backgroundRole;
        bool colorInherits{true},backgroundCurrentColor{};
        // Missing adjustment inherits the originating element, including
        // CSS-wide rollback. Explicit initial is Auto, not missing.
        std::optional<ForcedColorAdjust> adjustment;
        bool relativeGeometry() const;
        Constraints resolvedLimits(SizeReference) const;
        Insets resolvedPadding(SizeReference) const;
        bool operator==(const GeneratedText&) const = default;
    };
    using GeneratedTextPair = std::array<GeneratedText,2>;
    // Prefix/suffix runs are shaped with the rich paragraph but have no
    // authored link or inline-node identity. The originating host owns them.
    inline std::vector<core::RichText::Run> decorateRichRuns(
        std::vector<core::RichText::Run> runs,const GeneratedTextPair& generated,
        core::InlineStyle initial={}) {
      auto makeRun=[&](const GeneratedText& text) {
        auto style=initial;style.link=0;
        if(text.color)style.foreground=core::InlineColor{text.color->red,text.color->green,text.color->blue,text.color->alpha};
        return core::RichText::Run{text.text,std::move(style),{}};
      };
      if(!generated[0].text.empty())runs.insert(runs.begin(),makeRun(generated[0]));
      if(!generated[1].text.empty())runs.push_back(makeRun(generated[1]));
      return runs;
    }
    constexpr bool generatedInlineTextHost(Type type) {
      return type==Type::Label||type==Type::Button||isSemanticText(type);
    }
    constexpr bool generatedContainerHost(Type type) {
      // Ordinary stack containers only, not table/list/disclosure/root models.
      return type==Type::Panel||type==Type::Toolbar||type==Type::Form||
        (type>=Type::Div&&type<=Type::Figcaption&&type!=Type::Span);
    }
    constexpr bool generatedTextHost(Type type) {
      return generatedInlineTextHost(type)||generatedContainerHost(type);
    }
    constexpr bool placeholderHost(Type type) {
      return type==Type::TextInput||type==Type::TextArea;
    }
    constexpr bool presentationHost(PseudoElement pseudo,Type type) {
      if(pseudo==PseudoElement::Placeholder)return placeholderHost(type);
      if(pseudo==PseudoElement::Marker)return type==Type::Li;
      if(pseudo==PseudoElement::Backdrop)return type==Type::Dialog;
      return generatedTextHost(type);
    }
    constexpr std::size_t presentationIndex(PseudoElement pseudo) {
      return pseudo==PseudoElement::Before?0:pseudo==PseudoElement::After?1:pseudo==PseudoElement::Placeholder?2:pseudo==PseudoElement::Marker?3:4;
    }
    // A matched color declaration with no literal color means computed
    // inheritance from the originating editor, including currentColor.
    struct PseudoColor {
      bool specified{};
      std::optional<Color> color;
      std::optional<ComputedColor> colorValue;
      std::optional<SystemColor> role;
      bool inherits{true};
      // Backdrop background may depend on its own separately cascaded ink.
      bool currentColor{};
      std::optional<Color> foreground;
      std::optional<SystemColor> foregroundRole;
      bool foregroundInherits{true};
      std::optional<ForcedColorAdjust> adjustment;
      bool operator==(const PseudoColor&) const = default;
    };
    struct RankedCssNode;
    void validateColorPseudoDeclarations(const css::Node&);
    // Context for font-relative lengths. A missing reference is not zero.
    // Font-size uses parent/root; other lengths use the final element/root.
    struct FontLengthReferences {
        std::optional<float> parent, root, element;
        ViewportUnitReferences viewport;
        FontMetricProvider parentMetrics,rootMetrics,elementMetrics;
        LineMetricProvider parentLine,rootLine,elementLine;
        bool validation{};
        bool darkScheme{}; // final used scheme for contextual color evaluation
    };
    // Grammar validation only: never cache or project these dummy lengths.
    inline const FontMetricProvider validationMetrics=[] {return FontMetricReferences{1,1,1,1,1};};
    inline const LineMetricProvider validationLine=[] {return std::optional(1.f);};
    inline const FontLengthReferences validationFontLengths{1.f,1.f,1.f,{{1.f,1.f},{1.f,1.f},{1.f,1.f}},validationMetrics,validationMetrics,validationMetrics,validationLine,validationLine,validationLine,true};
    bool hasContextualLength(std::string_view);
    bool hasContextualColor(std::string_view);
    inline bool hasContextualValue(std::string_view v){return hasContextualLength(v)||hasContextualColor(v);}

    PseudoColor resolvePseudoColor(const std::vector<RankedCssNode>&,
      const std::map<std::string,std::optional<std::string>,std::less<>>& inherited,
      const ViewportUnitReferences& = {}, std::optional<Color> initialForeground = {}, const SystemColorResolver& = {},const FontLengthReferences& = {},
      const std::optional<ComputedColor>& inheritedForeground = {}, const css::RegisteredProperties& registry = {});
    struct BasicCssStyle;
    void validateBackdropDeclarations(const css::Node&);
    PseudoColor resolveBackdropColor(const std::vector<RankedCssNode>&,
      const std::map<std::string,std::optional<std::string>,std::less<>>& inherited,
      const BasicCssStyle& origin,const ViewportUnitReferences& = {},std::optional<Color> initialForeground = {}, const SystemColorResolver& = {},const FontLengthReferences& = {},const css::RegisteredProperties& registry = {});
    void validateGeneratedDeclarations(const css::Node&,bool boxStyles=false);
    struct BasicCssStyle;
    GeneratedText resolveGeneratedText(const std::vector<RankedCssNode>&,
      const std::map<std::string,std::optional<std::string>,std::less<>>& inherited,
      const BasicCssStyle& origin, const FontLengthReferences& = {}, std::optional<Color> initialForeground = {}, const SystemColorResolver& = {},const css::RegisteredProperties& registry = {});

    float resolvePercentageSpacing(float absolute, std::optional<double> fraction,
      std::optional<float> reference,const RetainedLength& math={});
    float resolvePanelGap(float absolute, std::optional<double> fraction, SizeReference content,
      Orientation orientation,const RetainedLength& math={});

    // Specified properties only. Native drawing and UIKit choose their
    // own defaults and projections; dimensions and colors have one grammar.
    struct BasicCssStyle {
        std::optional<Color> foreground, background, placeholder;
        // Exact ordinary CSS colors accompany the byte paint projection.
        // System colors are captured at their origin; currentColor remains
        // symbolic until the effective foreground is known.
        std::optional<ComputedColor> foregroundValue, backgroundValue, placeholderValue;
        RetainedColor foregroundExpression,backgroundExpression,placeholderExpression;
        // A contextual color is a specified value, not an absent override.
        // Keep it through the cascade so declaration order and inheritance
        // cannot prematurely resolve it against an earlier foreground.
        bool foregroundCurrentColor{}, backgroundCurrentColor{};
        std::optional<SystemColor> foregroundSystem,backgroundSystem,placeholderSystem;
        std::optional<SystemColor> foregroundComputedSystem,backgroundComputedSystem,placeholderComputedSystem;
        // An inherited color is distinct from a native default or an
        // explicitly authored color with coincident RGB channels.
        bool foregroundInherits{};
        // System colors are computed at the originating element, before inheritance.
        void resolveSystemColors(const SystemColorResolver&);
        void resolveForegroundExpression(const std::optional<ComputedColor>& inherited);
        bool needsContextColors() const;
        // Retain symbolic currentColor for resets/inheritance and paint,
        // but attach the exact final foreground at this computed element.
        void resolveContextColors(const std::optional<ComputedColor>& foreground);
        bool placeholderFromText{};
        std::optional<Color> markerColor, backdropColor;
        std::optional<ComputedColor> markerColorValue,backdropColorValue;
        // Presentation metadata survives portable computation; native Apple
        // used-color enforcement is a separate renderer stage.
        PseudoColor placeholderPresentation,markerPresentation,backdropPresentation;
        GeneratedTextPair generatedText;
        // Backend token projection, not CSS declarations or inherited text.
        std::optional<Color> themeIndicator, themeOnIndicator, themeTrack;
        std::optional<float> themeMinimumHeight;
        Frame frame;
        std::optional<float> fontSize, width, height, gap;
        std::optional<text::LineHeight> lineHeight;
        std::optional<float> minWidth, maxWidth, minHeight, maxHeight;
        bool widthSet{}, heightSet{};
        PercentageDimensions percentages;
        PercentageSpacing spacingPercentages;
        std::optional<Insets> padding, margin;
        // Set flags keep longhands independent through the cascade.
        std::array<bool,4> paddingSet{}, marginSet{};
        Insets resolvedPadding(Insets fallback = {}, SizeReference containingBlock = {}) const;
        Insets resolvedMargin(Insets fallback = {}, SizeReference containingBlock = {}) const;
        float resolvedGap(float fallback, SizeReference content, Orientation orientation) const;
        Constraints resolvedConstraints(Constraints fallback = {}, SizeReference containingBlock = {}) const;
        std::optional<bool> bold, italic, underline, strike;
        std::optional<Direction> direction;
        std::optional<ColorScheme> colorScheme;
        // Inherited computed opt-out; actual palette enforcement is separate.
        std::optional<ForcedColorAdjust> forcedColorAdjust;
        std::optional<ListStyle> listStyleType;
        std::optional<Align> alignSelf;
        bool alignSelfSet{};
        // Resolved only by the portable Apple projection, not a CSS declaration.
        std::optional<Direction> textDirection;
        std::optional<std::string> family;
        void merge(const BasicCssStyle&);
        void inheritText(const BasicCssStyle&);
        bool operator==(const BasicCssStyle&) const = default;
    };
    void mergeFrame(Frame& destination, const Frame& source);
    // Return false for a declaration outside this common value subset.
    // Malformed supported values throw, preserving transactional callers.
    bool applyBasicDeclaration(BasicCssStyle&, const css::Node&, const FontLengthReferences& = {});
    bool supportsBasicDeclaration(std::string_view);
    // Specified grammar, independent of current layout or resolved variables.
    // Basic/Apple capability excludes SDL-only paint and overflow extensions.
    bool supportsBasicValue(std::string_view property,std::string_view value);
    css::SupportsEnvironment basicSupportsEnvironment();
    // Defined in the SDL style engine; not used by portable Apple builds.
    css::SupportsEnvironment sdlSupportsEnvironment();
    bool logicalDeclaration(std::string_view);
    // Expand against the final computed direction, not declaration order.
    std::vector<css::Node> physicalDeclarations(const css::Node&, Direction,
      std::optional<std::string> computedValue);
    bool cssWideValue(std::string_view);
    void applyLogicalDeclaration(BasicCssStyle&, const BasicCssStyle& inherited,
      const BasicCssStyle& parent, const css::Node&, std::optional<std::string>, Direction,
      const BasicCssStyle* authorBase = nullptr, const FontLengthReferences& = {});
    // Restore just the longhands affected by an invalid computed declaration.
    void resetBasicDeclaration(BasicCssStyle&, const BasicCssStyle& initial, std::string_view);
    void applyComputedBasicDeclaration(BasicCssStyle&, const BasicCssStyle& inheritedText,
      const BasicCssStyle& parent, const css::Node&, std::optional<std::string> value,
      const BasicCssStyle* authorBase = nullptr, const FontLengthReferences& = {});

    // CSS specificity is a tuple, never a decimal-weight score. Ten
    // classes do not equal an ID, and a selector list uses only its best
    // matching arm (not a more-specific arm that did not match).
    using Specificity = std::array<unsigned,3>;
    struct NthPattern {
        std::int32_t a{}, b{};
        bool matches(size_t index) const;
    };
    enum class StructuralKind { Empty, First, Last, Only, FirstOfType, LastOfType, OnlyOfType,
      Nth, NthLast, NthOfType, NthLastOfType };
    struct CssSelector;
    struct StructuralTest {
        StructuralKind kind;
        NthPattern pattern{};
        std::shared_ptr<const CssSelector> filter;
    };
    // These are one-based positions among authored element siblings.
    // Zero denotes an implementation-owned node outside the logical tree.
    struct StructuralPosition {
        size_t first{}, last{}, firstOfType{}, lastOfType{};
        bool empty{};
    };
    template<class Range,class IsTarget,class SameType>
    StructuralPosition siblingPosition(const Range& siblings,IsTarget target,SameType sameType) {
      StructuralPosition pos;
      bool found=false;
      for(const auto& item:siblings) {
        if(target(item)) {
          found=true;++pos.first;++pos.firstOfType;++pos.last;++pos.lastOfType;
        } else if(!found) {
          ++pos.first;if(sameType(item))++pos.firstOfType;
        } else {
          ++pos.last;if(sameType(item))++pos.lastOfType;
        }
      }
      return found?pos:StructuralPosition{};
    }
    // Values, placeholder text, generated picker/stepper chrome and
    // picture sources are not authored text children.
    constexpr bool structuralText(Type type) {
      return type==Type::Element||type==Type::Panel||type==Type::Toolbar||
        type==Type::Label||type==Type::Button||type==Type::CheckBox||
        type==Type::RadioButton||type==Type::Switch||type==Type::Summary||
        isSemanticText(type)||(isSemanticContainer(type)&&type!=Type::Window&&type!=Type::Body)||
        type==Type::Portal||type==Type::Popup||type==Type::Dialog;
    }
    using SelectorAttributes = std::vector<std::pair<std::string,std::string>>;
    SelectorAttributes widgetSelectorAttributes(Type,std::string_view id,
      const std::vector<std::string>& classes,std::string_view formName,
      std::optional<Direction>,bool enabled,bool visible,bool checked,bool open,const DataAttributes&,
      const std::optional<std::string>& language = {});
    enum class AttributeOperator { Exists, Equal, Word, Dash, Prefix, Suffix, Substring };
    enum class AttributeCase { Default, Sensitive, Insensitive };
    struct AttributeTest {
        std::string name, value;
        AttributeOperator operation=AttributeOperator::Exists;
        AttributeCase casing=AttributeCase::Default;
        bool matches(const SelectorAttributes&) const;
    };
    enum class FunctionalKind { Is, Where, Not, Has };
    struct FunctionalTest {
        FunctionalKind kind;
        std::shared_ptr<const CssSelector> selector;
    };
    // First strong Unicode scalar (L, R or AL), independent of visual shaping.
    std::optional<Direction> firstStrongDirection(std::string_view);
    constexpr bool autoTextDirection(Type type) {
      return type==Type::Label||type==Type::TextInput||type==Type::TextArea||isSemanticText(type);
    }
    struct CompoundSelector {
        std::string typeName;
        std::optional<Type> type;
        bool inlineType{};
        std::vector<std::string> ids, classes, pseudos;
        std::vector<StructuralTest> structural;
        std::vector<AttributeTest> attributes;
        std::vector<FunctionalTest> functions;
        // Each :lang() is a list of alternative language ranges.
        std::vector<std::vector<std::string>> languages;
        std::vector<std::string> directions;
        bool matchesAttributes(const SelectorAttributes&) const;
        bool matchesStructure(const StructuralPosition&) const;
        Specificity rank{};
        bool matchesInline(core::InlineTag, std::string_view id, const std::vector<std::string>& classes,
          const SelectorAttributes& attributes = {}, State state = {}, bool scope=false) const;
        bool matches(Type, std::string_view id, const std::vector<std::string>& classes,
          bool root, State state={}, bool scope=false) const;
    };
    enum class Combinator { Descendant, Child, AdjacentSibling, SubsequentSibling };
    struct ComplexSelector {
        // Source order: combinators[i] joins compounds[i] to compounds[i+1].
        std::vector<CompoundSelector> compounds;
        std::vector<Combinator> combinators;
        Specificity rank{};
        Combinator leading=Combinator::Descendant; // relative selector initial relation
        PseudoElement pseudo=PseudoElement::None;
    };
    // Opaque keys are borrowed for a single matching operation; the
    // renderer supplies links in its retained logical tree, not paint order.
    using SelectorKey = const void*;
    struct SelectorNode {
        Type type{};
        std::optional<core::InlineTag> inlineTag;
        std::string_view id;
        std::vector<std::string> classes;
        SelectorKey parent{}, previousSibling{};
        bool root{};
        State state{};
        StructuralPosition structure;
        SelectorAttributes attributes;
        std::vector<SelectorKey> children;
        std::string defaultLanguage;
        Direction defaultDirection=Direction::LeftToRight;
        std::optional<Direction> autoDirection;
        ButtonRole buttonRole=ButtonRole::Action;
        std::string radioGroup;
    };
    using SelectorLookup = std::function<SelectorNode(SelectorKey)>;
    struct CssSelector {
        std::vector<ComplexSelector> arms;
        // Transfer one originating-element selector subset into a separate
        // pseudo-element cascade; specificity retains the pseudo type weight.
        CssSelector forPseudo(PseudoElement) const;
        // A non-null scope is the inclusive limit of the selector walk.
        std::optional<Specificity> matchingTreeRank(SelectorKey, const SelectorLookup&,
          SelectorKey scope = nullptr) const;
        // A standard CSS @scope root anchors :scope without cutting off
        // ancestor matching to its left. Preserve the independent
        // component boundary, where one exists. Subject membership and
        // proximity are checked by the scoped-rule matcher.
        std::optional<Specificity> matchingScopedTreeRank(SelectorKey, const SelectorLookup&,
          SelectorKey scopingRoot, SelectorKey componentBoundary = nullptr) const;
        std::optional<Specificity> matchingRank(Type, std::string_view id,
          const std::vector<std::string>& classes,bool root,State state={},
          std::optional<bool> scope={}) const;
        std::optional<Specificity> matchingInlineRank(core::InlineTag,std::string_view id,
          const std::vector<std::string>& classes) const;
        bool matches(Type kind,std::string_view id,const std::vector<std::string>& classes,
          bool root,State state={}) const { return matchingRank(kind,id,classes,root,state).has_value(); }
        bool matchesInline(core::InlineTag tag,std::string_view id,const std::vector<std::string>& classes) const {
          return matchingInlineRank(tag,id,classes).has_value();
        }
        bool hasStatePseudo() const;
        bool hasControlStatePseudo() const;
        bool hasValidationStatePseudo() const;
        bool hasFocusStatePseudo() const;
        bool hasPointerStatePseudo() const;
        bool hasCombinators() const;
        bool hasStructuralTests() const;
        bool hasAttributeTests() const;
        bool hasDirectionTests() const;
        bool hasFunctionalTests() const;
        bool requiresTree() const { return hasCombinators() || hasStructuralTests() || hasAttributeTests(); }
        bool hasSiblingCombinators() const;
    };
    CssSelector parseSelector(std::string_view);
    // For selector() all arms must be supported, including forgiving lists.
    bool supportsSelector(std::string_view);
    struct ScopeMatchRank {
      Specificity specificity{};
      std::size_t distance=std::numeric_limits<std::size_t>::max();
      auto operator<=>(const ScopeMatchRank& other) const {
        if(auto order=specificity<=>other.specificity;order!=0)return order;
        return other.distance<=>distance;
      }
      bool operator==(const ScopeMatchRank&) const = default;
    };
    struct CompiledScope {
      std::optional<CssSelector> start,limit;
    };
    using ScopePath=std::vector<CompiledScope>;
    ScopePath compileScopePath(const std::vector<const css::Node*>&);
    CssSelector parseScopedSelector(std::string_view,bool scoped);
    std::optional<ScopeMatchRank> matchScopedRule(const CssSelector&,const ScopePath&,
      SelectorKey,const SelectorLookup&,SelectorKey componentBoundary=nullptr);

  }
}
