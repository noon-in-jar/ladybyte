#include <ladybyte/l10n.h>

#include <cstdlib>
#include <fstream>
#include <mutex>

#include "native.h"
#include "validate.h"
#ifdef LB_GETTEXT
  #include <libintl.h>
  #include <locale.h>
#endif

namespace ladybyte::l10n {
  namespace {
    void validate(const std::string& domain) {
      if (domain.empty()
        || domain.find_first_not_of(
             "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-")
          != domain.npos) {
        throw std::invalid_argument("Invalid domain");
      }
    }
#ifdef LB_GETTEXT
    struct ThreadLocale {
        locale_t value;

        explicit ThreadLocale(std::string name)
          : value(newlocale(LC_ALL_MASK, name.c_str(), nullptr)) {
          if (!value) {
            throw std::runtime_error("Install system locale " + name);
          }
        }

        ~ThreadLocale() {
          freelocale(value);
        }
    };

    struct Scope {
        locale_t previous;

        explicit Scope(locale_t locale)
          : previous(uselocale(locale)) {
          if (!previous) {
            throw std::runtime_error("uselocale failed");
          }
        }

        ~Scope() {
          uselocale(previous);
        }
    };

    std::mutex bindings;
#endif
    Catalog gettextCatalog(std::string domain,
      Locale locale,
      std::filesystem::path root,
      std::shared_ptr<const std::filesystem::path> lease = {}) {
      validate(domain);
#ifdef LB_GETTEXT
      auto name = locale.language();
      if (!locale.script().empty() || !locale.variant().empty() || name.empty()) {
        throw std::invalid_argument("Expected language or language-region for gettext");
      }
      if (!locale.region().empty()) {
        name += "_" + locale.region();
      }
      auto file = root / name / "LC_MESSAGES" / (domain + ".mo");
      if ((lease && *lease != file) || !std::filesystem::is_regular_file(file)) {
        throw std::invalid_argument("Expected " + file.string());
      }
      if (lease) {
        auto size = std::filesystem::file_size(file);
        if (size > 64ull * 1024 * 1024) {
          throw std::invalid_argument("Portable MO exceeds 64 MiB");
        }
        std::string bytes(size, 0);
        if (!std::ifstream(file, std::ios::binary).read(bytes.data(), size)) {
          throw std::runtime_error("Cannot read " + file.string());
        }
        detail::validatePortable(bytes);
      }
      auto selected = std::make_shared<ThreadLocale>(name + ".UTF-8");
      return [selected, domain, root = std::filesystem::absolute(root), lease](
               const Request& r) -> std::optional<std::string> {
        if (auto language = std::getenv("LANGUAGE"); language && *language) {
          throw std::runtime_error("LANGUAGE overrides explicit gettext locales");
        }
        std::string key = r.context.empty() ? r.id : r.context + '\004' + r.id;
        std::lock_guard lock(bindings);
        Scope scope(selected->value);
        if (!bindtextdomain(domain.c_str(), root.c_str())
          || !bind_textdomain_codeset(domain.c_str(), "UTF-8")) {
          throw std::runtime_error("Cannot bind domain " + domain);
        }
        auto p = r.plural.empty()
          ? dgettext(domain.c_str(), key.c_str())
          : dngettext(domain.c_str(), key.c_str(), r.plural.c_str(), r.count);
        if (!p || p == key.c_str() || p == r.plural.c_str()) {
          return {};
        }
        return std::string(p);
      };
#else
      throw std::runtime_error("Gettext backend unavailable");
#endif
    }
  }  // namespace

  Translator::Translator(Locale l, std::vector<Locale> fallback)
    : settings_{std::move(l), {}, "UTC", {}},
      fallback_(std::move(fallback)) {
  }

  Locale Translator::locale() const {
    std::shared_lock lock(mutex_);
    return settings_.language;
  }

  Capabilities capabilities(Backend backend) {
#ifdef LB_NATIVE
    if (backend == Backend::Automatic || backend == Backend::Native) {
      return {true, true, false, false};
    }
#endif
#ifdef LB_GETTEXT
    if (backend == Backend::Automatic || backend == Backend::Gettext
      || backend == Backend::Materialized) {
      return {true, true, true, true};
    }
#endif
    return {backend == Backend::Custom, false, false, false};
  }

  void Translator::notify() {
    // Core dispatch drains only its entry batch. Deliver nested changes afterwards.
    pending_ = true;
    if (dispatching_) {
      return;
    }
    dispatching_ = true;
    try {
      while (pending_) {
        pending_ = false;
        events.dispatch();
      }
    } catch (...) {
      dispatching_ = false;
      throw;
    }
    dispatching_ = false;
  }

  Preferences Translator::preferences() const {
    std::shared_lock lock(mutex_);
    return settings_;
  }

  void Translator::setLocale(Locale l) {
    auto next = preferences();
    next.language = std::move(l);
    configure(std::move(next));
  }

  void Translator::configure(Preferences next) {
    auto old = preferences();
    if (old == next) {
      return;
    }
    auto before = old.formatLocale().preferences();
    auto after = next.formatLocale().preferences();
    i18n::Calendar(next.formatLocale()).at({}, next.zone);
    {
      std::unique_lock lock(mutex_);
      settings_ = next;
    }
    if (old.language != next.language) {
      events.post(LanguageChanged{});
    }
    if (before.calendar != after.calendar) {
      events.post(CalendarChanged{});
    }
    if (before.numbering != after.numbering) {
      events.post(NumberingSystemChanged{});
    }
    if (old.zone != next.zone) {
      events.post(TimeZoneChanged{});
    }
    if (old.rtl() != next.rtl()) {
      events.post(TextDirectionChanged{});
    }
    events.post(LocaleChanged{});
    notify();
  }

  void Translator::install(std::string domain, Locale l, Catalog catalog) {
    validate(domain);
    if (!catalog) {
      throw std::invalid_argument("Empty catalog");
    }
    auto snapshot = std::make_shared<const Catalog>(std::move(catalog));
    {
      std::unique_lock lock(mutex_);
      catalogs_[{domain, l.tag()}].swap(snapshot);
    }
    if (snapshot) {
      events.post(CatalogChanged{});
    } else {
      events.post(CatalogLoaded{});
    }
    notify();
  }

  void Translator::remove(std::string domain, Locale l) {
    decltype(catalogs_)::node_type old;
    {
      std::unique_lock lock(mutex_);
      old = catalogs_.extract(std::make_pair(domain, l.tag()));
      if (!old) {
        return;
      }
    }
    events.post(CatalogUnloaded{});
    notify();
  }

  void Translator::load(std::string domain, Locale l, std::filesystem::path root) {
    validate(domain);
#ifdef LB_NATIVE
    install(domain, l, detail::nativeCatalog(domain, l, root));
#else
    bind(domain, l, root);
#endif
  }

  void Translator::bind(std::string domain, Locale l, std::filesystem::path root) {
    install(domain, l, gettextCatalog(domain, l, root));
  }

  void Translator::mount(std::string domain,
    Locale l,
    std::shared_ptr<const std::filesystem::path> file) {
    if (!file) {
      throw std::invalid_argument("Missing lease");
    }
    install(domain,
      l,
      gettextCatalog(domain, l, file->parent_path().parent_path().parent_path(), file));
  }

  std::optional<std::string> Translator::lookup(const Request& r) const {
    if (r.id.empty()) {
      throw std::invalid_argument("Empty message");
    }
    for (auto s : {&r.id, &r.context, &r.plural}) {
      if (s->find_first_of("\004\0", 0, 2) != s->npos) {
        throw std::invalid_argument("Invalid message separator");
      }
    }
    std::vector<std::shared_ptr<const Catalog>> candidates;
    {
      std::shared_lock lock(mutex_);
      auto append = [&](const Locale& l) {
        auto found = catalogs_.find({r.domain, l.tag()});
        if (found != catalogs_.end()) {
          candidates.push_back(found->second);
        }
      };
      append(settings_.language);
      if (!catalogs_.contains({r.domain, settings_.language.tag()})) {
        std::vector<Locale> supported;
        for (auto& [key, c] : catalogs_) {
          if (key.first == r.domain) {
            supported.emplace_back(key.second);
          }
        }
        if (auto best = settings_.language.match(supported)) {
          append(*best);
        }
      }
      for (auto& l : fallback_) {
        if (l != settings_.language) {
          append(l);
        }
      }
    }
    for (auto& catalog : candidates) {
      if (auto result = (*catalog)(r)) {
        return result;
      }
    }
    return {};
  }

  std::string Translator::translate(const Request& r) const {
    return lookup(r).value_or(r.count == 1 || r.plural.empty() ? r.id : r.plural);
  }

  std::string Translator::tr(std::string id) const {
    return translate({id, {}, {}});
  }

  std::string Translator::trc(std::string context, std::string id) const {
    return translate({id, context, {}});
  }

  std::string Translator::trn(std::string id, std::string plural, unsigned long count) const {
    return translate({id, {}, plural, count});
  }

  std::string Translator::trnc(std::string context,
    std::string id,
    std::string plural,
    unsigned long count) const {
    return translate({id, context, plural, count});
  }

  std::string Translator::trd(std::string domain, std::string id) const {
    return translate({id, {}, {}, 1, domain});
  }
}  // namespace ladybyte::l10n
