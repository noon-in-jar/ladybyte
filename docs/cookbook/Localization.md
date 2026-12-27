# Switch languages and calendars

## Build and run the multilingual example

From the checkout on Linux, install ICU4C 73+, GNU gettext utilities,
libgettextpo headers and the standard Ladybyte build dependencies.
Enable the fa_IR.UTF-8 system locale for the Persian gettext demo.
Use a shell without a LANGUAGE override.

Clone [LBX](https://github.com/noon-in-jar/lbx) beside Ladybyte as `../lbx`
or set `LADYBYTE_LBX_SOURCE_DIR` in CMake to its checkout.

```sh
cmake -S . -B build -G Ninja -DLADYBYTE_BUILD_LBX=ON \
  -DLADYBYTE_BUILD_L10N=ON -DLADYBYTE_BUILD_L10N_TOOLS=ON
cmake --build build
export PATH="$PWD/build/modules/l10n:$PWD/build/modules/lbx:$PWD/build/modules/resources:$PATH"
tools/ladybyte l10n validate --project examples/localization --strict
tools/ladybyte l10n compile --project examples/localization --target linux --output "$PWD/build/translations"
build/examples/localization/ladybyte-localization "$PWD/build/translations"
ctest --test-dir build --output-on-failure
```

The example first prints Settings in English, switches to Persian and
formats an ICU plural pattern. It displays the same day in Persian,
Umm al-Qura and Gregorian calendars. The other catalogs are Arabic,
German and Japanese. The UI test exercises a translated settings button.

## Maintain a catalog

In a generated project, use literal calls such as `t.trc("action", "Save")`
or `t.trn("{count} item", "{count} items", count)`. Retrieve first and
pass the pattern and a named integer to `locale.message`. For native
output use `t.tr("{count, plural, one {# item} other {# items}}")`.

```sh
ladybyte l10n extract
ladybyte l10n init --locale fa-IR
# Translate locales/application/fa-IR.po with a gettext editor.
ladybyte l10n status
ladybyte l10n validate --strict
ladybyte l10n compile --target linux
# After changing source strings
ladybyte l10n extract
ladybyte l10n update
```

To add a plugin domain, use `t.trd("editor", "Window")`, repeat these steps
with `--domain editor` and register the output with
`t.load("editor", locale, root)`. Use a separate Translator for a preview.

## Update a settings button

Pass a shared `ui::declarative::Localization` as a component property.
See `examples/localization/ui/settings.lbxh` and its test for the full mount.
A child can receive a different instance to override the parent context.

```cpp
using namespace ladybyte;
auto t = std::make_shared<l10n::Translator>(i18n::Locale("en-US"));
auto language = std::make_shared<ui::declarative::Localization>(t);
i18n::Locale fa("fa-IR");
t->load("application", fa, "build/translations");
t->configure({fa, fa.with("nu", "latn").with("hc", "h23"), "Asia/Tehran", true});
```

```jsx
<Button bind:text={[l = language] { return l->get().tr("Settings"); }} />
```

Read through `get()` inside the binding so LBX tracks the dependency.
Run the normal UI update on the owner thread. The text setter handles
measurement invalidation. The direction preference is available through `preferences().rtl()`. Bind the
Context once, retaining the returned connection for the lifetime of the
mounted UI and translator:

```cpp
auto direction = ui::declarative::bindDirection(context, *t);
```

Now switching locale (or setting the explicit direction preference) updates
horizontal layout and inherited direction without changing widget identity.
Keep the connection alive and destroy it before the Context or Translator.
See [reading direction](../manual/ui/Context.md#reading-direction) for limits.

## Change calendar in a date picker model

Keep the selected civil date with its calendar. After conversion, derive
the number of selectable months and days from the target calendar.

```cpp
using namespace ladybyte::i18n;
Locale en("en-US"), fa("fa-IR");
Calendar source("gregory", en), target("persian", fa);
Date selected = target.convert({2024, 3, 20}, source);
auto choices = target.inspect(selected);
auto nextMonth = target.add(selected, Unit::Month, 1);
auto caption = target.format(nextMonth, "MMMM y");
```

## Load a downloadable language pack

```sh
tools/ladybyte l10n compile --project examples/localization --target portable --output "$PWD/build/packs"
mkdir -p build/cache
```

Use a private cache directory. Register only trusted downloads and perform
the materialization before rendering. Keep the manager alive for the pack.

```cpp
using namespace ladybyte;
resources::ResourceManager manager;
manager.extractionRoot("cache://", "build/cache", true);
auto mount = manager.vfs.mountLazy("app://", [] {
  return std::make_shared<resources::PackageMount>("build/packs/application.lbp");
});
i18n::Locale fa("fa-IR");
l10n::Translator t(fa);
t.mount("application", fa, manager.materialize("app://fa_IR/LC_MESSAGES/application.mo"));
auto title = t.tr("Settings");
t.remove("application", fa);
manager.vfs.unmount(mount);
```

A new mount with new content can be materialized and explicitly registered
again. Resource changes do not automatically refresh catalogs.

## Generate native resource sources

```sh
for target in android ios macos windows; do
  tools/ladybyte l10n compile --project examples/localization --target "$target"
done
```

Look under `examples/localization/build/localization`. Include Android
resources and the Java provider in the application, add the Apple locale
directories to the bundle, or build Windows resource DLLs from the RC
files. See the [runtime requirements](../manual/localization/Localization.md)
before packaging. Generating files on Linux does not validate SDK builds.
