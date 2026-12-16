"""Shared Ladybook module assets and navigation."""
from pathlib import Path
import shutil

from docutils import nodes
from sphinx.errors import ConfigError
from sphinx.util.docutils import SphinxDirective


class ModuleBadge(SphinxDirective):
    required_arguments = 1

    def run(self):
        module = self.arguments[0]
        if module not in self.config.ladybook_modules:
            raise self.error(f"Unknown Ladybook module {module}")
        return [nodes.container(
            "", classes=["module-badge", f"module-badge-{module}"]
        )]


def configure(app, config):
    icons = Path(app.srcdir).parent / "branding" / "modules"
    static = Path(app.srcdir) / "_build" / "module-static"
    destination = static / "module-icons"
    destination.mkdir(parents=True, exist_ok=True)
    for module in config.ladybook_modules:
        source = icons / f"{module}.svg"
        if not source.is_file():
            raise ConfigError(f"Missing Ladybook module icon: {source}")
        shutil.copyfile(source, destination / source.name)
    (static / "module-icons.css").write_text(
        "\n".join(
            f'.module-badge-{module} {{ background-image: url("module-icons/{module}.svg"); }}'
            for module in config.ladybook_modules
        ) + "\n",
        encoding="utf-8",
    )
    config.html_static_path.append(str(static))
    app.add_css_file("module-icons.css")


def page_context(app, page, template, context, doctree):
    parts = page.split("/")
    if len(parts) > 2 and parts[0] == "modules":
        module = parts[1]
        if module in app.config.ladybook_modules:
            context["ladybook_module"] = module
            context["ladybook_module_name"] = app.config.ladybook_modules[module]


def legacy_api_context(app, page, template, context, doctree):
    namespace = app.config.ladybook_legacy_api.get(page)
    if namespace is None:
        return

    links = {}
    for name, _, kind, docname, anchor, _ in app.env.get_domain("cpp").get_objects():
        if docname == page or not name.startswith(namespace + "::"):
            continue
        if kind in {"functionParam", "templateParam", "templateTypeParam", "templateNonTypeParam"}:
            continue
        url = app.builder.get_relative_uri(page, docname) + "#" + anchor
        links[name] = url
        links[anchor] = url
    context["ladybook_legacy_links"] = links


def setup(app):
    app.add_config_value("ladybook_modules", {}, "html")
    app.add_config_value("ladybook_legacy_api", {}, "html")
    app.add_directive("module-badge", ModuleBadge)
    app.connect("config-inited", configure)
    app.connect("html-page-context", page_context)
    app.connect("html-page-context", legacy_api_context)
    return {"parallel_read_safe": True, "parallel_write_safe": True}
