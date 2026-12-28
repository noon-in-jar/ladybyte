#pragma once
#include <ladybyte/l10n.h>
#include <ladybyte/ui/context.h>
#include <ladybyte/ui/declarative/state.h>

namespace ladybyte::ui::declarative {
  /// Follow translation language and direction (including an explicit direction override).
  /// Own the returned connection inside the same lifetime as both objects.
  /// Configure the Translator on the UI thread, and disconnect before either
  /// object is destroyed. No localization dependency is needed for manual direction.
  inline core::EventConnection bindDirection(ui::Context& context, l10n::Translator& translator) {
    auto apply = [&] {
      context.setLanguage(translator.preferences().language.tag());
      context.setDirection(translator.preferences().rtl()
        ? Direction::RightToLeft : Direction::LeftToRight);
    };
    apply();
    return translator.events.subscribe<l10n::LocaleChanged>(
      [apply](auto&) { apply(); });
  }

  /// Keep alive for the lifetime of the subtree. Read inside render or bind:text.
  class Localization {
      std::shared_ptr<l10n::Translator> translator_;
      State<unsigned> revision_{0};
      core::EventConnection connection_;

    public:
      explicit Localization(std::shared_ptr<l10n::Translator> translator)
        : translator_(std::move(translator)) {
        if (!translator_) {
          throw std::invalid_argument("Missing translator");
        }
        connection_ =
          translator_->events.subscribe<l10n::Changed>([state = revision_, n = 0u](auto&) mutable {
            state.set(++n);
          });
      }

      const l10n::Translator& get() const {
        revision_.get();
        return *translator_;
      }
  };
}  // namespace ladybyte::ui::declarative
