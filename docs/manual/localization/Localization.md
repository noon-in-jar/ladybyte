# Localization

Enable `LADYBYTE_BUILD_L10N`, link `ladybyte::l10n` and include
`<ladybyte/l10n.h>`. The runtime depends on core events and
[internationalization](./Internationalization.md). See the
[working recipe](../../cookbook/Localization.md) for build commands.

## Windows builds

With MSVC, enable `LADYBYTE_BUILD_L10N` and `LADYBYTE_BUILD_L10N_TOOLS`
and install Python 3.11 or newer. Ladybyte looks for the host gettext tools
and libgettextpo on the system and in the Gvsbuild SDK. Set
`-DMSGFMT=<path-to-msgfmt.exe>` to override the validator.

Localized manifest projects build the default domain automatically.
For a standalone CMake target, call the helper once per UTF-8 PO file
after adding Ladybyte and defining the target. The filename supplies the
locale tag.

```cmake
target_link_libraries(editor PRIVATE ladybyte::l10n)
if(WIN32)
    ladybyte_add_windows_catalog(editor application locales/application/fa-IR.po)
endif()
```

The helper builds `locales/editor/fa-IR/application.dll` under the current
binary directory and installs it under `bin/locales/editor/fa-IR`.
Pass the absolute path to the `locales/editor` directory as `root` in
`translator.load("application", ladybyte::i18n::Locale("fa-IR"), root)`.
The DLL contains a Windows string table. Only build-time validation uses
a temporary MO file. Existing applications that package MO files must
switch to deploying the DLL and calling `load` on Windows.

## Translation contexts

Give each window, service or plugin its own [Translator](api:l10n::Translator)
or share one.
Its constructor takes a language and optional ordered fallback locales.
`tr(id)`, `trc(context,id)`, `trn(id,plural,count)` and
`trnc(context,id,plural,count)` use the application domain. Use
`trd(domain,id)` for a different domain or supply all fields to
`translate(Request)`. Identity includes domain, context and singular ID.
Do not pass empty IDs, NUL or the gettext context separator U+0004.
The default convenience domain is always `application`. When configuring
another extraction domain, explicitly name it at runtime.

`lookup(request)` returns an optional owned string. An empty custom result
is distinct from a miss. Lookup tries the exact registered locale or, if
unregistered, an ICU match in that domain. It then tries configured fallbacks.
`translate` returns the source on a miss, using English singular for count
one. Translation and formatting are separate operations.

`install(domain, locale, callback)` replaces one catalog. The callback
returns an optional string, owns its captures and must tolerate concurrent
calls. In-flight readers retain shared snapshots through replacement and
`remove`. The last release can occur on a reader thread. Avoid capturing
a strong pointer back to the translator. Prepare resources off the render
path and commit changes on the owner thread.

`configure` batches language, optional formatting locale, zone and optional
direction. `setLocale` changes the language and preserves overrides.
`preferences().formatLocale()` defaults to the language. Read the zone and
direction via `preferences().rtl()`. To automatically update a UI Context
when translation preferences change, include
`<ladybyte/ui/declarative/localization.h>` and retain this connection:

```cpp
auto direction = ui::declarative::bindDirection(context, translator);
```

The binding applies the initial language and direction, listens for LocaleChanged,
and updates the same mounted tree even when the new language has the same direction.
Language is also available to CSS `:lang()` selectors. A manually selected language-specific
`Preferences::rightToLeft` overrides locale detection. Declare the connection
after both objects (or disconnect it before either is destroyed). Perform
all updates on their owning UI thread. The UI direction API is also available
without the optional localization module.

Subscribe to `events` on the owner thread and keep
the core EventConnection alive. `Changed` covers LocaleChanged and
CatalogChanged, including CatalogLoaded and CatalogUnloaded. Separate
events cover language, calendar, numbering system, time zone and direction.
Redundant preference writes and absent removals do nothing. Nested changes
are delivered in the next batch before the outer update returns. Listener
exceptions propagate after state changes. Avoid cyclic listeners.

## Runtime backends

`capabilities(backend)` reports compiled support. `load(domain, locale, root)`
selects the platform implementation. Custom callbacks can coexist under
other domain and locale pairs.

- Linux and compatible Unix builds with Intl use `bind` and
  `root/fa_IR/LC_MESSAGES/application.mo`. Install the corresponding
  UTF-8 POSIX locale. Explicit script and variant mapping is unsupported.
  GNU gettext handles context, encoding and indexed plurals. Lookups
  temporarily select a thread locale, restoring it afterwards. A nonempty
  LANGUAGE environment variable conflicts with explicit selection and
  causes an error. Domain bindings are process-wide and serialized inside
  Ladybyte. Reserve domain names against external gettext users. Use a
  fresh root for changed catalogs since gettext caches files.
- `mount` retains a materialized resource lease. Use trusted packages
  produced by the portable compiler. It emits hash-free revision-zero MO.
  The adapter checks both byte orders, table and string bounds and terminal
  NULs, with a 64 MiB limit per file. This is structural validation only.
  Gettext and installed locales are still required. Removal releases the
  lease after outstanding requests, but gettext can retain internal data.
- Android uses the Java provider in `modules/l10n/android`. Include its
  source in the application, keep the class and method names through R8,
  include generated res in the Android source set and load the native library.
  Call `Translations.connect(new Translations(context))` before lookup and
  `Translations.connect(null)` before unloading. It creates a localized
  resource context and calls getString. Resource fallback can return the
  default translation before Ladybyte's fallback list. Use API 21 or newer.
- Apple selects a locale-specific NSBundle below the supplied root or main
  bundle resources and calls localizedStringForKey with the domain table.
- Windows opens `root/tag/domain.dll` as a data resource and uses
  LoadStringW. The compiler detects collisions in the generated 16-bit
  IDs. A full key prefix guards against an unregistered ID hitting a slot.

Native generation rejects translated indexed plurals. Use ICU plural
patterns for native catalogs or preserve indexed rules in gettext.
Native resource files store the untranslated pattern syntax intact.

## Catalog tools

Use `tools/ladybyte l10n COMMAND` with host GNU gettext utilities on PATH.
Build the host-only `lbpo` with `LADYBYTE_BUILD_L10N_TOOLS=ON` and
`LADYBYTE_BUILD_L10N=ON`. Set LADYBYTE_LBPO to its path or add its directory
to PATH. LBX extraction also needs lbxc. Portable output needs lbpack.

| Command | Effect |
| --- | --- |
| `extract` | Run lbxc on markup, then xgettext on C++ with source line directives. Filter literal trd domains with libgettextpo. Merge, deduplicate and remove obsolete template entries with msgcat, msguniq and msgattrib. |
| `init --locale fa-IR` | Create a PO with msginit, refusing existing files. When msginit leaves the Persian plural placeholder unresolved, initialize two forms with n greater than one selecting the second. Review the header. |
| `update` | Merge the current POT into existing POs in place with msgmerge. Review fuzzy matches in version control. |
| `validate` | Run msgfmt checks and compare ICU argument names in source and translated patterns. |
| `status` | Validate and count translated, missing and fuzzy entries in each PO. |
| `compile --target linux` | Emit MO with msgfmt. |
| `compile --target portable` | Package MO with lbpack into a domain LBP. |
| `compile --target android` | Emit qualified XML and a base values file for the configured default locale if present. |
| `compile --target ios` or `macos` | Emit UTF-8 strings tables in locale directories. |
| `compile --target windows` | Emit UTF-8 RC scripts and identifier headers. |

Use `--project DIR`, `--domain NAME`, `--locale TAG` and `--output DIR`.
Relative output paths resolve inside the project. Default output is
`build/localization/TARGET`. Native outputs include JSON identifier maps.
`--strict` rejects missing and fuzzy entries. Independently select
`--missing warning|error` and `--fuzzy exclude|error`. `--verbose` logs
commands. `--json` emits summary rows or an error object on stdout.
Tool diagnostics remain on stderr.

The project template's localization tables configure source globs, default
domain and locale, and validation defaults. Catalog filenames take
language, optional Script and optional REGION. Android requires lowercase
resource-safe domains. Enable `localization.enabled` to build the default
domain with a generated project. Direct CMake builds need the flags above.
Cross builds require a separate native host build and LADYBYTE_HOST_LBPO.
Linux installs to `bin/locales/TARGET`. MSVC builds resource modules.
Apple projects need a bundle target. Android packaging remains a Gradle step.

Keep UTF-8 POT and PO files in `locales/DOMAIN`. Open the PO in Poedit
or point Weblate at that directory. Preserve msgctxt, source IDs, comments
and Plural-Forms. Use literal IDs and a preceding `// TRANSLATORS:` comment.
Dynamic IDs are not reliably extracted. Include all LBX headers in the
globs. Extraction does not evaluate arbitrary macros or project conditionals.
Status counts existing PO entries, so update before checking coverage.
Empty msgstr means untranslated. Fuzzy and obsolete entries are excluded.
The host validates all messages as ICU patterns regardless of format flag.
Use ICU apostrophe quoting for literal braces. GNU format flags still apply
to msgfmt. Argument name checks do not prove type or semantic equivalence.

## Redistribution

Ladybyte's MIT license does not replace dependency notices. Preserve the
[ICU and Unicode data notices](https://github.com/unicode-org/icu/blob/main/LICENSE)
for the distributed version, including third-party data notices.
[GNU gettext's licensing appendix](https://www.gnu.org/software/gettext/manual/gettext.pdf#page=289)
distinguishes LGPL libintl from GPL executables and libgettextpo.
Check the actual provider, including glibc, and the applicable source,
notice and relinking obligations before distributing linked builds.
The optional lbpo executable links GPL libgettextpo. Keep it on the host.
Distribution of that linked executable requires GPL compliance, including
corresponding source. The runtime has no libgettextpo linkage. Review
catalog content licenses independently.
