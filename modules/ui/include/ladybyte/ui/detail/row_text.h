#pragma once
#include <ladybyte/text.h>
#include <optional>

namespace ladybyte::ui::detail {
  // A copy of the shaping service shares its font map, not a borrowed engine
  // pointer. This also permits painting a measured detached element.
  class RowText {
    public:
      bool matches(const text::TextLayoutEngine& engine, const text::FontDescriptor& font) const {
        return engine_ && *engine_ == engine && font_ == font
          && serial_ == engine.fontMapSerial();
      }

      void reset(const text::TextLayoutEngine& engine, const text::FontDescriptor& font) {
        engine_ = engine;
        font_ = font;
        serial_ = engine.fontMapSerial();
      }

      void invalidate() { engine_.reset(); }
      explicit operator bool() const { return engine_.has_value(); }

      text::TextLayout shape(std::string_view label) const {
        return engine_->layout(label, font_);
      }

    private:
      std::optional<text::TextLayoutEngine> engine_;
      text::FontDescriptor font_;
      unsigned serial_{};
  };
}
