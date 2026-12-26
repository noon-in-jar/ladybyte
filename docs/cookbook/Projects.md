# Build and distribute a styled LBX application

[Install the SDK with LBX](../manual/application/Projects.md) and put
its bin directory on PATH. Work outside the engine source tree.

```sh
ladybyte create studio --name Studio
cd studio
ladybyte check
ladybyte run
```

The generated `src/main.cpp` owns the manager, application, window and
polling callback. `src/application.cpp` binds the style adapter and attaches
manifest styles. The LBX translation unit `ui/App.lbx` includes the reusable
factory in `ui/components/Badge.lbxh`. Try placing two `<Badge />` elements
in the panel. Each has its own widget and shares the scoped parse.

## Switch themes

Keep the generated light theme. Create `resources/styles/themes/dark.css`
with these rules.

```css
:root { color: #eef4ff; --mark: url("builtin://icons/mark.png"); }
.badge { border-color: #839acc; border-width: 1px; }
```

Change the first line of `resources/styles/main.css` to
`@import "themes/dark.css";`. Rebuild once to include the new file.
To switch without editing CSS, leave the original light import in place
and add this after `project_Studio::initializeStyles(context, manager)` in main.

```cpp
context.attachStyleSheet("app://styles/themes/dark.css");
// To restore the original theme later in a UI callback:
// context.detachStyleSheet("app://styles/themes/dark.css");
```

The badge uses `background-image: var(--mark)` in its scoped sheet.
The workspace uses `url(app://images/background.png)`. Replace either
generated single-color PNG with your own PNG. The images package mounts
on demand and the icons package is embedded. The scoped sheet and
theme belong to the startup styles package. Inspect the actual package
configuration in the generated `resources.toml`.

## Load a packaged font

Copy a licensed regular TrueType font to `resources/fonts/Studio.ttf` and
retain any required license. Append these rules after the imports in
`resources/styles/main.css`.

```css
@font-face {
  font-family: "Studio";
  src: url("app://fonts/Studio.ttf") format("truetype");
  font-weight: 400;
  font-style: normal;
}
label { font-family: "Studio"; }
```

The template's fonts package permits extraction on demand and retains
decoded faces. Pango 1.56 or newer registers the file using the generated
application's private cache directory. No font files ship with the template.

## Add a private scheme

To serve the existing icons from `editor://`, change the icons package's
`mount` to `"editor://"` and update `--mark` in both themes to
`url("editor://icons/mark.png")`. Run `ladybyte build` again. Access
depends on the manager's mounts. Pick a separate manager if different
windows need different permissions.

## Reload and install

Run `ladybyte run` and edit a color in the imported theme or replace an
existing PNG atomically. The generated Debug application polls every
250 ms. A failed parse reports an error on stderr. Fix the file and save
again. Widgets remain mounted. Font changes request fresh layout, though
native font maps may retain earlier registrations.

```sh
ladybyte build --config Release
ladybyte package --config Release
# Direct Linux staging and smoke test
cmake --install build/linux/Release --config Release --prefix dist/manual
dist/manual/bin/Studio --smoke
```

Distribute the executable with its sibling resources directory and the
required platform libraries. To embed the styles and images too, set
`embed = true` in each of those package tables, rebuild, and install to a
fresh directory. The generated application always uses the same URIs.
A library build leaves distribution to its host. Include library assets in
the host's package configuration and avoid linking multiple generated
bundle definitions.

From the engine checkout the following automated example generates an
application and library, exercises loose, external and embedded assets,
and checks an incremental stylesheet edit. Use an existing font on your
system, or omit the option to skip the font assertion.

```sh
python3 tools/test_project.py --font /path/to/regular.ttf
```

See the [manifest reference](../manual/application/Projects.md) and
[stylesheet API](../manual/ui/ExternalStyles.md).
