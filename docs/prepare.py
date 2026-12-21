"""Resolve API links against this build's Doxygen symbol table."""
import json
import os
from pathlib import Path
import re
import shutil
import sys
import xml.etree.ElementTree as ET
from html import escape

base = os.environ.get("DOCS_BASE", "/")
version = os.environ.get("DOCS_VERSION", "main")
if not re.fullmatch(r"/([\w.-]+/)*", base) or not re.fullmatch(r"[\w.-]+", version):
    sys.exit("Use a slash-delimited base path and a simple version label")

symbols = {}
for compound in ET.parse(sys.argv[1]).iter("compound"):
    name = compound.findtext("name").removeprefix("ladybyte::")
    if compound.get("kind") not in {"namespace", "class", "struct"}:
        continue
    symbols[name] = compound.findtext("filename")
    for member in compound.findall("member"):
        if member.findtext("anchor"):
            key = name + "::" + member.findtext("name")
            symbols[key] = member.findtext("anchorfile") + "#" + member.findtext("anchor")

out = Path(".generated")
shutil.rmtree(out, ignore_errors=True)
out.mkdir()
search = [["API · " + key, "api/" + url] for key, url in symbols.items()]
backlinks = {}
for section in ("manual", "cookbook"):
    for path in sorted(Path(section).rglob("*.md")):
        body = path.read_text(encoding="utf8")
        title = re.search(r"^# (.+)$", body, re.M)[1]
        route = path.with_suffix("").as_posix() + "/"
        target = out / path
        if path.name == "index.md":
            route = "" if section == "manual" else "cookbook/"
            if not route:
                if version == "main":
                    releases = [tag for tag in Path("versions.txt").read_text().splitlines()
                                if tag and not tag.startswith("#")]
                    if releases:
                        body += "\n## Releases\n"
                    for tag in releases:
                        body += f"\n- [{tag}](pathname:///versions/{tag}/)\n"
                else:
                    body += f"\nArchived documentation for {version}.\n"
            body = f"---\nslug: /{route}\nsidebar_position: 1\n---\n" + body
        else:
            body = f"---\nslug: /{route}\n---\n" + body
        search.append([section.title() + " · " + title, route])
        for key in re.findall(r"\(api:([\w:]+)\)", body):
            url = symbols[key]
            backlinks.setdefault(url.split("#")[0], {})[title] = route
            body = body.replace(f"(api:{key})", f"(pathname:///api/{url})")
        for example in ("desktop", "declarative"):
            marker = f"<!-- {example} -->"
            if marker in body:
                source = Path(f"../modules/application/examples/{example}.cc").read_text()
                body = body.replace(marker, "```cpp\n" + source + "\n```")
        for name in re.findall(r"<!-- lbx ([A-Za-z_]+(?:/[A-Za-z_]+)?(?:[.][A-Za-z]+)+) -->", body):
            path = Path("../examples/lbx_desktop") / name
            language = {".css": "css", ".txt": "cmake"}.get(path.suffix, "cpp")
            source = path.read_text(encoding="utf8")
            body = body.replace(f"<!-- lbx {name} -->", f"```{language}\n{source}```")
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_text(body, encoding="utf8")

api = Path("static/api")
(api / "search.json").write_text(json.dumps(search))
nav = f"""<nav class="lb-nav">
<a href="{base}"><strong>Ladybyte</strong></a>
<a href="{base}">Reference Manual</a>
<a href="{base}cookbook/">Cookbook</a>
<a href="{base}api/" aria-current="page">API Reference</a>
<button class="lb-search">Search</button>
<button onclick="toggleTheme()" aria-label="Toggle color mode">◐</button></nav>"""
for page in api.glob("*.html"):
    html = page.read_text(encoding="utf8")
    if 'id="top"' not in html:
        continue
    html = html.replace("</head>", '<script src="../theme.js"></script>'
                        '<script defer src="../search.js"></script></head>')
    html = html.replace('<div id="top">', '<div id="top">' + nav)
    links = backlinks.get(page.name, {})
    if page.name == "index.html":
        links = {"Browse types": "api/annotated.html", "Browse namespaces": "api/namespaces.html",
                 "Reference Manual": "", "Cookbook": "cookbook/"}
    if links:
        items = " · ".join(f'<a href="{base}{route}">{escape(label)}</a>'
                           for label, route in links.items())
        html = html.replace('<div class="contents">', f'<div class="contents"><p>{items}</p>', 1)
    html = re.sub(r'<li class="footer">.*?</li>', f'<li class="footer">Ladybyte · {version}</li>', html)
    page.write_text(html, encoding="utf8")
