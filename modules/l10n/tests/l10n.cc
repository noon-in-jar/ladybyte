#include <ladybyte/l10n.h>
#include <ladybyte/resources.h>

#include <atomic>
#include <catch2/catch_test_macros.hpp>
#include <thread>
using namespace ladybyte;
using namespace l10n;

TEST_CASE("Independent domains and concurrent replacement") {
  Locale en("en-US"), fa("fa-IR");
  Translator app(en), plugin(fa, {en});
  int changes = 0;
  auto connection = app.events.subscribe<Changed>([&](auto&) {
    ++changes;
  });
  app.setLocale(en);
  CHECK(changes == 0);
  CHECK_FALSE(app.lookup({"Settings"}));
  app.install("application", fa, [](auto&) {
    return "الف";
  });
  app.setLocale(fa);
  CHECK(changes == 2);
  CHECK(app.tr("a") == "الف");
  CHECK(plugin.tr("a") == "a");
  plugin.install("editor", en, [](auto&) {
    return "";
  });
  CHECK(plugin.trd("editor", "a").empty());
  std::atomic<bool> valid = true;
  std::jthread reader([&] {
    for (int i = 0; i < 1000; ++i) {
      auto s = app.tr("a");
      if (s != "الف" && s != "ب") {
        valid = false;
      }
    }
  });
  for (int i = 0; i < 100; ++i) {
    app.install("application", fa, [](auto&) {
      return "ب";
    });
  }
  reader.join();
  CHECK(valid.load());
  app.remove("application", fa);
  CHECK(app.trnc("files", "file", "files", 2) == "files");
  CHECK_THROWS(app.tr(""));
}
#ifdef LB_TEST_PACK
TEST_CASE("GNU gettext from materialized LBP") {
  resources::ResourceManager resources;
  resources.extractionRoot("cache://", LB_TEST_CACHE, true);
  auto handle = resources.vfs.mountLazy("app://", [] {
    return std::make_shared<resources::PackageMount>(LB_TEST_PACK);
  });
  Locale fa("fa-IR");
  Translator t(fa);
  t.mount("application", fa, resources.materialize("app://fa_IR/LC_MESSAGES/application.mo"));
  resources.vfs.unmount(handle);
  CHECK(t.tr("Settings") == "تنظیمات");
  CHECK(t.trc("action", "Save") == "ذخیره");
  CHECK(t.trc("another", "Save") == "Save");
  CHECK(t.trnc("files", "item", "items", 7) == "special");
  CHECK(t.trnc("files", "item", "items", 1) == "ordinary");
  CHECK(t.tr("Fuzzy") == "Fuzzy");
  t.remove("application", fa);
  CHECK(t.tr("Settings") == "Settings");
}
#endif
TEST_CASE("Preferences batch changes and deliver nested updates") {
  Locale en("en-US"), fa("fa-IR");
  Translator app(en);
  int updates = 0, zones = 0;
  auto a = app.events.subscribe<LocaleChanged>([&](auto&) {
    ++updates;
    if (updates == 1) {
      app.setLocale(en);
    }
  });
  auto b = app.events.subscribe<TimeZoneChanged>([&](auto&) {
    ++zones;
  });
  app.configure({fa, en.with("ca", "persian"), "Asia/Tehran", true});
  CHECK(updates == 2);
  CHECK(zones == 1);
  CHECK(app.locale() == en);
  CHECK(app.preferences().rtl());
  CHECK(app.preferences().formatLocale().preferences().calendar == "persian");
  CHECK_THROWS(app.configure({en, {}, "bad-zone", {}}));
  CHECK(app.preferences().zone == "Asia/Tehran");
}

#include "../src/validate.h"

TEST_CASE("Portable MO bounds in both byte orders") {
  for (bool swap : {false, true}) {
    std::string bytes(46, 0);
    auto put = [&](size_t i, uint32_t n) {
      if (swap) {
        n = std::byteswap(n);
      }
      std::memcpy(bytes.data() + i, &n, 4);
    };
    put(0, 0x950412de);
    put(8, 1);
    put(12, 28);
    put(16, 36);
    put(32, 44);
    put(40, 45);
    CHECK_NOTHROW(l10n::detail::validatePortable(bytes));
    for (size_t size = 0; size < bytes.size(); ++size) {
      CHECK_THROWS(l10n::detail::validatePortable(bytes.substr(0, size)));
    }
    put(40, 0xffffffff);
    CHECK_THROWS(l10n::detail::validatePortable(bytes));
    put(16, 0xffffffff);
    CHECK_THROWS(l10n::detail::validatePortable(bytes));
  }
}
