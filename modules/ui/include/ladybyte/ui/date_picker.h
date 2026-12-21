#pragma once
#include <ladybyte/ui/picker.h>

#include <array>
#include <chrono>

namespace ladybyte::ui {
  /// Committed civil date, independent of time zone.
  struct DateChanged final : core::Event {
      explicit DateChanged(std::chrono::year_month_day date)
        : value(date) {
      }

      std::chrono::year_month_day value;
  };

  /// Monday-first Gregorian calendar for years 1 through 9999.
  class LB_UI_API DatePicker final : public detail::Picker {
    public:
      using ChangeEvent = DateChanged;
      using Date = std::chrono::year_month_day;
      static constexpr Date defaultValue{std::chrono::year{1970},
        std::chrono::January,
        std::chrono::day{1}};
      explicit DatePicker(Date value = defaultValue);

      Date value() const {
        return value_;
      }

      /// Set silently. Invalid or unsupported dates throw std::invalid_argument.
      void setValue(Date);

    private:
      Size measureContent(Size, text::TextLayoutEngine&) override;
      void resetPreview() override;
      void commit() override;
      bool navigate(std::uint32_t) override;
      void pick(int) override;
      void drawGrid(graphics::Canvas&) const override;
      void drawValue(graphics::Canvas&, Rect) const override;
      void shiftMonth(int);
      int firstCell() const;
      Date value_, cursor_;
      text::TextLayout title_, previous_, next_;
      std::array<text::TextLayout, 7> weekdays_;
      std::array<text::TextLayout, 31> days_;
  };
}  // namespace ladybyte::ui
