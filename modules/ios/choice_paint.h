#pragma once

#include <ladybyte/graphics/color.h>
#include <ladybyte/ui/options.h>

namespace ladybyte::ui::ios_detail {
  // Presentation only; options, selected value, highlight navigation and
  // native row reuse remain owned by PickerProjection and the native list.
  struct ForcedChoicePaint {
    graphics::Color surface,ink,disabledInk,highlight,highlightInk,border;
    bool operator==(const ForcedChoicePaint&) const = default;
    struct Row {
      graphics::Color background,foreground;
      bool highlighted{};
      bool operator==(const Row&) const = default;
    };
    Row row(const detail::ChoiceRow& choice,bool requestedHighlight) const {
      const bool active=requestedHighlight&&choice.index>=0&&!choice.disabled;
      return {active?highlight:surface,
        choice.disabled||choice.index<0?disabledInk:active?highlightInk:ink,active};
    }
  };
}
