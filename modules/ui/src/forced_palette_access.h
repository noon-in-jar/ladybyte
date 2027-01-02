#pragma once
#include <ladybyte/ui/context.h>
#include <ladybyte/ui/detail/forced_colors.h>
#include <ladybyte/ui/detail/media_css.h>

namespace ladybyte::ui::detail {
  // Private implementation/test boundary, not a public application switch.
  struct ForcedPaletteAccess {
    static const ForcedPalette* palette(const Context* context) {
      if(!context)return nullptr;
      return context->forcedPalette_?context->forcedPalette_.get():context->hostForcedPalette_.get();
    }
    static const ForcedPalette* automatic(const Context* context,const Style& style) {
      return style.forcedColorAdjust==ForcedColorAdjust::Auto?palette(context):nullptr;
    }
    static const ForcedPalette* activeHost(const Context* context) {
      // A test override is deliberately not evidence of actual host mode.
      return context&&!context->forcedPalette_?context->hostForcedPalette_.get():nullptr;
    }
    static css::MediaEnvironment media(const Context* context) {
      auto result=mediaEnvironment(context?context->viewportMetrics():ViewportMetrics{},
        context?std::optional<bool>{context->hostDark_}:std::nullopt,
        context?context->hostReducedMotion_:std::nullopt,
        context?context->hostInputCapabilities_:css::MediaInputCapabilities{},
        context?context->hostAccessibilityPreferences_:css::MediaAccessibilityPreferences{});
      if(context){
        result.output=context->hostOutputCapabilities_;
        result.rendererColor=context->rendererColorCapabilities_;
        result.video=context->videoColorCapabilities_;
        result.displayMode=context->hostDisplayMode_;
        result.update=context->hostUpdateCapability_;
        result.overflow=context->hostOverflowCapabilities_;
        result.invertedColors=context->hostInvertedColors_;
        result.environmentBlending=context->hostEnvironmentBlending_;
        result.navControls=context->hostNavControls_;
        result.scripting=context->hostScripting_;
        result.segments=context->hostViewportSegments_;
        result.displayCharacteristics=context->hostDisplayCharacteristics_;
        result.reducedData=context->hostReducedData_;
      }
      if(auto host=activeHost(context)) {
        result.forcedColors={true,host->contrast};
        if(auto dark=host->canvasDark())result.preferredDark=dark;
      }
      return result;
    }
    static bool preferredDark(const Context* context) {
      if(auto host=activeHost(context))return host->canvasDark().value_or(context->hostDark_);
      return context&&context->preferredDark();
    }
    static bool setForTesting(Context& context,std::shared_ptr<const ForcedPalette> palette) {
      return assign(context,context.forcedPalette_,std::move(palette));
    }
    // Called only by a real host provider (or controlled host-snapshot
    // tests). Empty means the host no longer supplies an enforced palette.
    static bool setFromHost(Context& context,std::shared_ptr<const ForcedPalette> palette) {
      return assign(context,context.hostForcedPalette_,std::move(palette));
    }
  private:
    static bool same(const ForcedPalette* a,const ForcedPalette* b) {
      return a==b||(a&&b&&*a==*b);
    }
    static bool assign(Context& context,std::shared_ptr<const ForcedPalette>& slot,
                       std::shared_ptr<const ForcedPalette> next) {
      if(next&&!next->complete())return false;
      if(same(slot.get(),next.get()))return true;
      // Retain the old effective palette until the comparison is complete.
      const auto previous=context.forcedPalette_?context.forcedPalette_:context.hostForcedPalette_;
      const bool wasActive=activeHost(&context)!=nullptr;
      slot=std::move(next);
      if(wasActive!=(activeHost(&context)!=nullptr)||!same(previous.get(),palette(&context))) {
        context.propertyRegistry_.reset();
        context.layoutDirty_=context.paintDirty_=true;
      }
      return true;
    }
  };
}
