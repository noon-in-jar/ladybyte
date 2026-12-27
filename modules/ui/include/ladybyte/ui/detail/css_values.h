#pragma once
namespace ladybyte::css { struct Node; }
#include <ladybyte/graphics/color.h>
#include <ladybyte/core/rich_text.h>
#include <ladybyte/ui/layout_types.h>
#include <ladybyte/ui/widget_types.h>

#include <array>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace ladybyte::ui {
  using graphics::Color;
  enum class BorderStyle { None, Hidden, Solid, Dashed, Dotted };
  namespace detail {
    struct Line {
        std::optional<float> width;
        std::optional<BorderStyle> style;
        std::optional<Color> color;
        bool currentColor{};
        bool operator==(const Line&) const = default;
    };
    struct Frame {
        // Clockwise from top for sides and top left for corners.
        std::array<Line, 4> sides{};
        std::array<std::optional<float>, 4> corners{};
        Line outline{};
        std::optional<float> offset;
        bool operator==(const Frame&) const = default;
    };

    // Specified properties only. Native drawing and UIKit choose their
    // own defaults and projections; dimensions and colors have one grammar.
    struct BasicCssStyle {
        std::optional<Color> foreground, background, placeholder;
        // Backend token projection, not CSS declarations or inherited text.
        std::optional<Color> themeIndicator, themeOnIndicator, themeTrack;
        std::optional<float> themeMinimumHeight;
        Frame frame;
        std::optional<float> fontSize, width, height, gap;
        std::optional<float> minWidth, maxWidth, minHeight, maxHeight;
        bool widthSet{}, heightSet{};
        std::optional<Insets> padding, margin;
        // Set flags keep longhands independent through the cascade.
        std::array<bool,4> paddingSet{}, marginSet{};
        Insets resolvedPadding(Insets fallback = {}) const;
        Insets resolvedMargin(Insets fallback = {}) const;
        Constraints resolvedConstraints(Constraints fallback = {}) const;
        std::optional<bool> bold, italic, underline, strike;
        std::optional<Direction> direction;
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
    bool applyBasicDeclaration(BasicCssStyle&, const css::Node&);
    bool supportsBasicDeclaration(std::string_view);
    bool logicalDeclaration(std::string_view);
    // Expand against the final computed direction, not declaration order.
    std::vector<css::Node> physicalDeclarations(const css::Node&, Direction,
      std::optional<std::string> computedValue);
    bool cssWideValue(std::string_view);
    void applyLogicalDeclaration(BasicCssStyle&, const BasicCssStyle& inherited,
      const BasicCssStyle& parent, const css::Node&, std::optional<std::string>, Direction);
    // Restore just the longhands affected by an invalid computed declaration.
    void resetBasicDeclaration(BasicCssStyle&, const BasicCssStyle& initial, std::string_view);
    void applyComputedBasicDeclaration(BasicCssStyle&, const BasicCssStyle& inheritedText,
      const BasicCssStyle& parent, const css::Node&, std::optional<std::string> value);

    // CSS specificity is a tuple, never a decimal-weight score. Ten
    // classes do not equal an ID, and a selector list uses only its best
    // matching arm (not a more-specific arm that did not match).
    using Specificity = std::array<unsigned,3>;
    struct CompoundSelector {
        std::string typeName;
        std::optional<Type> type;
        bool inlineType{};
        std::vector<std::string> ids, classes, pseudos;
        Specificity rank{};
        bool matchesInline(core::InlineTag, std::string_view id, const std::vector<std::string>& classes) const;
        bool matches(Type, std::string_view id, const std::vector<std::string>& classes,
          bool root, State state={}) const;
    };
    struct CssSelector {
        std::vector<CompoundSelector> arms;
        std::optional<Specificity> matchingRank(Type, std::string_view id,
          const std::vector<std::string>& classes,bool root,State state={}) const;
        std::optional<Specificity> matchingInlineRank(core::InlineTag,std::string_view id,
          const std::vector<std::string>& classes) const;
        bool matches(Type kind,std::string_view id,const std::vector<std::string>& classes,
          bool root,State state={}) const { return matchingRank(kind,id,classes,root,state).has_value(); }
        bool matchesInline(core::InlineTag tag,std::string_view id,const std::vector<std::string>& classes) const {
          return matchingInlineRank(tag,id,classes).has_value();
        }
        bool hasStatePseudo() const;
    };
    CssSelector parseSelector(std::string_view);
  }
}
