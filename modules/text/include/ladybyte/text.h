#pragma once
#include <ladybyte/core/geometry.h>
#include <ladybyte/core/rich_text.h>
#include <ladybyte/core/math/types.h>
#include <ladybyte/text/editor.h>
#include <ladybyte/text/export.h>

#include <cstdint>
#include <memory>
#include <optional>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

/// Main-thread UTF-8 shaping and positioned glyph storage.
namespace ladybyte::text {
  /// Computed line-height: a unitless factor inherits as a factor,
  /// while a length inherits as an absolute logical measurement.
  struct LineHeight {
      enum class Kind { Normal, Factor, Length };
      Kind kind{Kind::Normal};
      float value{};
      bool operator==(const LineHeight&) const = default;
  };

  /// Requested family, logical size and independent bold and italic flags.
  struct FontDescriptor {
      std::string family = "Sans";
      float size = 14;
      bool bold{}, italic{};
      /// Explicit paragraph base direction; nullopt keeps Pango content detection.
      std::optional<bool> rightToLeft;
      /// Base direction when content has no strong direction.
      bool fallbackRightToLeft{};
      std::optional<LineHeight> lineHeight;
      bool operator==(const FontDescriptor&) const = default;
  };
  /// Unshaped measurements in logical UI units, using the selected font
  /// face and the same fallback font map as text layout. A missing metric
  /// remains absent; consumers decide which specification fallback applies.
  struct FontMetrics {
      std::optional<float> xHeight, capHeight, zeroAdvance, ideographicAdvance;
      std::optional<float> ascent, descent, naturalLineHeight;
      bool operator==(const FontMetrics&) const = default;
  };

  /// Opaque process-local resolved face retained by glyph runs.
  struct FontFace;

  /// Font-specific glyph and positioning with an absolute UTF-8 byte cluster.
  struct PositionedGlyph {
      std::uint32_t id;
      math::Vec2 offset{}, advance{};
      std::uint32_t cluster;  // Absolute UTF-8 byte offset, in visual glyph order.
  };

  /// Visual run retaining the exact resolved face and baseline origin.
  struct GlyphRun {
      std::shared_ptr<const FontFace> font;
      float fontSize;
      math::Vec2 origin{};  // Baseline relative to layout top left.
      std::vector<PositionedGlyph> glyphs;
      bool rightToLeft;
      bool underline{}, strike{}, highlight{};
      core::Rect<float> logicalBounds{};
      std::optional<core::InlineColor> foreground, background;
  };

  /// Logical dimensions and owned visual runs in drawing order.
  struct LB_TEXT_API TextLayout {
      core::Size<float> size{};
      std::vector<GlyphRun> runs;
      /// Reproject shaped paragraphs in a content box using the same Pango
      /// positions for drawing, caret, hit testing and selection.
      TextLayout aligned(float width) const;
      /// Strong caret in layout coordinates at a UTF-8 boundary.
      core::Rect<float> cursor(std::size_t offset) const;
      /// Closest insertion point in UTF-8 bytes.
      std::size_t hitTest(math::Vec2 point) const;
      /// Move to the adjacent strong caret in visual order.
      std::size_t visual(std::size_t offset, bool right) const;
      /// Visual rectangles for a logical byte range, including disjoint bidi runs.
      std::vector<core::Rect<float>> selection(std::size_t start, std::size_t end) const;
      /// Row-local shaped rectangles for a Ruby object, positioned within
      /// this layout. Caret/selection still treat the complete group atomically.
      std::vector<core::Rect<float>> rubyRowSelection(std::size_t objectStart, bool annotation,
        std::size_t start, std::size_t end) const;
      /// Opaque shared layout retained for position queries.
      struct Positions;
      std::shared_ptr<const Positions> positions{};
  };

  /// Pango layout service with a shared font map.
  class LB_TEXT_API TextLayoutEngine {
    public:
      TextLayoutEngine();
      /// Copies share the font map; its serial changes when available fonts change.
      bool operator==(const TextLayoutEngine&) const = default;
      unsigned fontMapSerial() const;
      /// Measure actual font metrics without shaping text. The zero and
      /// water-ideograph advances use the face that can render that glyph.
      /// Cache is bounded and invalidated by font-map serial changes.
      FontMetrics fontMetrics(const FontDescriptor& font = {}) const;
      /// Register a retained native font on the layout thread. Requires Pango 1.56.
      void registerFont(std::shared_ptr<const std::filesystem::path> file);
      /// Shape text and resolve fallback fonts.
      /// @param utf8 Borrowed UTF-8 without embedded NULs.
      /// @param font Requested face with positive finite size.
      /// @param maxWidth Logical wrapping width. Negative means unconstrained.
      /// @return Owned layout and retained font handles.
      /// @throws std::invalid_argument for invalid text or size.
      /// @throws std::runtime_error if a font cannot be resolved.
      TextLayout
      layout(std::string_view utf8, const FontDescriptor& font = {}, float maxWidth = -1) const;
      /// Shape all inline styles in one wrapping, bidi-aware paragraph layout.
      TextLayout layout(const core::RichText&, const FontDescriptor& font = {}, float maxWidth = -1) const;
      TextLayout layout(const std::vector<core::RichText::Run>&, const FontDescriptor& font = {}, float maxWidth = -1) const;

    private:
      TextLayout layoutImpl(std::string_view, const FontDescriptor&, float,
        const std::vector<core::RichText::Run>* runs) const;
      struct Fonts;
      std::shared_ptr<Fonts> fonts_;
  };
}  // namespace ladybyte::text
