"""Check static links outside the Docusaurus router, including search results."""
import json
import os
import re
from functools import cache
from pathlib import Path

root = Path("build")
base = os.environ.get("DOCS_BASE", "/")
errors = set()


@cache
def read(path):
    return path.read_text(encoding="utf8")


def check(url):
    route, _, anchor = url.partition("#")
    path = root / route
    if path.is_dir():
        path /= "index.html"
    if not path.is_file() or (anchor and f'id="{anchor}"' not in read(path)
                              and f'name="{anchor}"' not in read(path)):
        errors.add(url)


entries = json.loads(read(root / "api/search.json"))
for asset in ("theme.js", "search.js", "api/doxygen-awesome.css", "api/site.css"):
    check(asset)
for label, url in entries:
    check(url)
    if url.startswith("api/"):
        page = root / url.split("#")[0]
        if 'class="lb-nav"' not in read(page):
            errors.add(f"Missing API navigation in {page}")
    elif label.startswith("Manual · ") and url:
        html = read(root / url / "index.html")
        links = re.findall(r'href="' + re.escape(base) + r'(api/[^"#]+[.]html)', html)
        if not links:
            errors.add(f"Missing API link on {url}")
        for link in links:
            if not (root / link).is_file() or f'href="{base}{url}"' not in read(root / link):
                errors.add(f"Missing backlink from {link} to {url}")
for path in root.rglob("*.html"):
    html = read(path)
    if path.name in {"404.html", "doxygen_crawl.html"}:
        continue
    for url in re.findall(r'href="(/[^"]*)"', html):
        if not url.startswith(base):
            errors.add(url)
        elif not url.startswith(base + "versions/"):
            check(url[len(base):])
    if path.name == "index.html" and f'href="{base}api/"' not in html:
        errors.add(f"Missing API navigation in {path}")
if not list((root / "api").glob("*inherit*.svg")):
    errors.add("Missing Graphviz inheritance diagram")
if errors:
    raise SystemExit("Broken documentation targets:\n" + "\n".join(sorted(errors)))
print(f"Verified {len(entries)} search entries and site links")
