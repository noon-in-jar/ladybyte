#pragma once
#include <ladybyte/l10n.h>
#include <ladybyte/ui/declarative/state.h>

namespace ladybyte::ui::declarative {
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
