# Reference Manual

Choose [Application](./application/Application.md) for a desktop UI or
[ContextManager](./platform/ContextManager.md) for your own event loop.
The [Cookbook](../cookbook/index.md) walks through complete tasks.
See [overlays](./ui/Overlay.md) for portals, popups, dialogs and tooltips.
See the [widget reference](./ui/Controls.md) for form controls and indicators, and [semantic elements](./ui/SemanticElements.md) for HTML/CSS parity, and [document metadata](./ui/DocumentHead.md) for the nonvisual head.
See [declarative UI](./ui/Declarative.md) for reactive components.
See [UI navigation](./ui/Navigation.md) for scoped pages, history and focus.
See [Ladybyte XML](./lbx/Language.md) for embedded markup and CMake integration.
See [browser applications](./application/Web.md) for the LBX and WebAssembly target.
See [CSS stylesheets](./css/Stylesheet.md) for standalone parsing.
See [Resources](./resources/Resources.md) for virtual paths, archives and typed loaders.

```mermaid
flowchart LR
  Application --> Platform
  Platform --> Events
  Application --> UI
  UI --> Text
  UI --> Canvas
  Canvas --> DisplayList --> CairoRenderer --> Surface
  Surface --> Window
```

Link the C++23 target `ladybyte::ladybyte` or the individual module targets.
Examples assume `using namespace ladybyte;` and the matching umbrella header,
such as `<ladybyte/platform.h>`. Use the main thread for window, UI, text and
drawing operations. Look up exact signatures and event payloads in the
[API Reference](api:platform).

See [Ladybyte projects](./application/Projects.md) and [external styles](./ui/ExternalStyles.md) for project generation and runtime styling.

See [Internationalization](./localization/Internationalization.md) and [Localization](./localization/Localization.md) for ICU formatting, translation catalogs and host tooling.
