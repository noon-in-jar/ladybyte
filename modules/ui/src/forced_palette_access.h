#pragma once
#include <ladybyte/ui/context.h>
#include <ladybyte/ui/detail/forced_colors.h>

namespace ladybyte::ui::detail {
  // Private implementation/test boundary, not a public application switch.
  // Actual host activation must wait for all SDL paint paths.
  struct ForcedPaletteAccess {
    static const ForcedPalette* palette(const Context* context) {
      return context?context->forcedPalette_.get():nullptr;
    }
    static const ForcedPalette* automatic(const Context* context,const Style& style) {
      return style.forcedColorAdjust==ForcedColorAdjust::Auto?palette(context):nullptr;
    }
    static bool setForTesting(Context& context,std::shared_ptr<const ForcedPalette> palette) {
      if(palette&&!palette->complete())return false;
      if(context.forcedPalette_==palette||
          (context.forcedPalette_&&palette&&*context.forcedPalette_==*palette))return true;
      context.forcedPalette_=std::move(palette);
      context.propertyRegistry_.reset();
      context.layoutDirty_=context.paintDirty_=true;
      return true;
    }
  };
}
