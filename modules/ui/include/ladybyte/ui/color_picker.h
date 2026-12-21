#pragma once
#include <ladybyte/ui/picker.h>

namespace ladybyte::ui {
  /// Committed palette choice.
  struct ColorChanged final : core::Event {
      explicit ColorChanged(Color color)
        : value(color) {
      }

      Color value;
  };

  /// Four by four palette. Programmatic colors may be outside the palette.
  class LB_UI_API ColorPicker final : public detail::Picker {
    public:
      using ChangeEvent = ColorChanged;
      static constexpr Color defaultValue{};
      explicit ColorPicker(Color value = defaultValue);

      Color value() const {
        return value_;
      }

      /// Set the swatch silently and reset the highlighted color.
      void setValue(Color);

    private:
      Size measureContent(Size, text::TextLayoutEngine&) override;
      void resetPreview() override;
      void commit() override;
      bool navigate(std::uint32_t) override;
      void pick(int) override;
      void drawGrid(graphics::Canvas&) const override;
      void drawValue(graphics::Canvas&, Rect) const override;
      Color value_;
      int cursor_{};
  };
}  // namespace ladybyte::ui
