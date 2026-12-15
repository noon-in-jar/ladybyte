from pathlib import Path
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).parent))

project = "Ladybook"
author = "Noon in Jar"
copyright = "2026, Noon in Jar"
build = Path(__file__).parent / "_build"
build.mkdir(exist_ok=True)
subprocess.run(["cmake", "-P", "../../cmake/modules/Version.cmake"], cwd=build, check=True)
version = release = (build / "version.txt").read_text().strip()
extensions = ["myst_parser", "breathe", "sphinx.ext.graphviz", "module_branding"]
ladybook_modules = {"platform": "Platform"}
ladybook_legacy_api = {"reference/api": "ladybyte::app"}
html_sidebars = {"**": [
    "sidebar/brand.html", "sidebar/search.html", "sidebar/scroll-start.html",
    "sidebar/module.html", "sidebar/navigation.html", "sidebar/ethical-ads.html",
    "sidebar/scroll-end.html", "sidebar/variant-selector.html",
]}
exclude_patterns = ["README.md", ".venv", "_build"]
templates_path = ["_templates"]
breathe_projects = {"LadyByte": "_build/xml"}
breathe_default_project = "LadyByte"
graphviz_output_format = "svg"
html_theme = "furo"
html_title = f"Ladybook · {release}"
html_logo = "../branding/ladybug.svg"
html_favicon = "../branding/avatar.svg"
html_static_path = ["_static", "../branding/font"]
html_css_files = ["ladybook.css"]
html_theme_options = {
    "source_repository": "https://github.com/noon-in-jar/ladybyte/",
    "source_branch": "main",
    "source_directory": "docs/",
    "light_css_variables": {"color-brand-primary": "#a51651", "color-brand-content": "#5836ad"},
    "dark_css_variables": {
        "color-background-primary": "#0B0816", "color-background-secondary": "#17112b",
        "color-brand-primary": "#FF4D87", "color-brand-content": "#5FFFD1",
    },
}
