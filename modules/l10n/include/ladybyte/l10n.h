#pragma once
#include <ladybyte/core/events/event_bus.h>
#include <ladybyte/i18n.h>
#include <ladybyte/l10n/export.h>

#include <filesystem>
#include <functional>
#include <shared_mutex>

namespace ladybyte::l10n {
  using i18n::Locale;

  struct Request {
      std::string id, context, plural;
      unsigned long count = 1;
      std::string domain = "application";
  };

  /// Return nullopt on a miss. Callbacks must support concurrent reads.
  using Catalog = std::function<std::optional<std::string>(const Request&)>;

  /// Translation language, independently selectable formatting and layout defaults.
  struct Preferences {
      Locale language;
      std::optional<Locale> formatting;
      std::string zone = "UTC";
      std::optional<bool> rightToLeft;

      Locale formatLocale() const {
        return formatting.value_or(language);
      }

      bool rtl() const {
        return rightToLeft.value_or(language.rtl());
      }

      bool operator==(const Preferences&) const = default;
  };

  enum class Backend {
    Automatic,
    Gettext,
    Native,
    Materialized,
    Custom
  };

  struct Capabilities {
      bool available, explicitLocale, indexedPlurals, packages;
  };

  LB_L10N_API Capabilities capabilities(Backend backend);

  struct Changed : core::Event {};

  struct LocaleChanged : Changed {};

  struct CatalogChanged : Changed {};

  struct CatalogLoaded : CatalogChanged {};

  struct CatalogUnloaded : CatalogChanged {};

  struct LanguageChanged : core::Event {};

  struct CalendarChanged : core::Event {};

  struct NumberingSystemChanged : core::Event {};

  struct TimeZoneChanged : core::Event {};

  struct TextDirectionChanged : core::Event {};

  /// Concurrent readers. Perform mutations and event delivery on the owning thread.
  class LB_L10N_API Translator {
      mutable std::shared_mutex mutex_;
      Preferences settings_;
      bool dispatching_{}, pending_{};
      void notify();
      std::vector<Locale> fallback_;
      std::map<std::pair<std::string, std::string>, std::shared_ptr<const Catalog>> catalogs_;

    public:
      core::EventBus events;
      explicit Translator(Locale locale, std::vector<Locale> fallback = {});
      Locale locale() const;
      Preferences preferences() const;
      /// Commit overrides together, delivering one LocaleChanged notification.
      void configure(Preferences preferences);
      void setLocale(Locale locale);
      void install(std::string domain, Locale locale, Catalog catalog);
      void remove(std::string domain, Locale locale);
      /// Select the platform backend and install one catalog.
      void load(std::string domain, Locale locale, std::filesystem::path root = {});
      /// Root contains POSIX_LOCALE/LC_MESSAGES/domain.mo.
      void bind(std::string domain, Locale locale, std::filesystem::path root);
      /// Retain a ResourceManager::materialize lease on a standard MO path.
      void
      mount(std::string domain, Locale locale, std::shared_ptr<const std::filesystem::path> file);
      std::optional<std::string> lookup(const Request& request) const;
      std::string translate(const Request& request) const;
      std::string tr(std::string id) const;
      std::string trc(std::string context, std::string id) const;
      std::string trn(std::string id, std::string plural, unsigned long count) const;
      std::string
      trnc(std::string context, std::string id, std::string plural, unsigned long count) const;
      std::string trd(std::string domain, std::string id) const;
  };
}  // namespace ladybyte::l10n
