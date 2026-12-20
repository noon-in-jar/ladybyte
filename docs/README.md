# Ladybyte documentation

The [Reference Manual](manual/index.md) describes components. The
[Cookbook](cookbook/index.md) combines them in tasks. The API Reference
is generated from the public C++ headers and selected implementation files.
The existing [UI notes](ui.md) remain available separately.

## Build and preview

Run from the repository root with Node.js 24 and npm, Python 3.10+,
CMake 3.24+, Doxygen with Graphviz support and Graphviz (`dot`) on PATH.
On Ubuntu 24.04 install `doxygen graphviz cmake python3` and supply Node separately.
The standalone build requires no native Ladybyte dependencies.

```sh
npm ci --prefix docs
cmake -S docs -B build-docs
cmake --build build-docs --target docs
npm run preview --prefix docs
```

Open [localhost:8000](http://127.0.0.1:8000/). Rebuild after edits and refresh.
The preview serves static files over HTTP so search can load its index.
Use Ctrl+C to stop. Run npm ci again after lockfile updates. Configuration
downloads the pinned MIT-licensed [Doxygen Awesome stylesheet](https://github.com/jothepro/doxygen-awesome-css/tree/v2.4.0)
and checks its SHA-256. Keep its attribution in the published files.

For an existing native build with CMake 4 and the engine prerequisites,
configure with `cmake -S . -B build -DLADYBYTE_BUILD_DOCS=ON`, then use
`cmake --build build --target docs`. Both modes write the same ignored directories.
Run one documentation build per checkout at a time.

## Authoring

- Copy the [component template](templates/component.md) into `docs/manual/<module>/`
  or the [recipe template](templates/recipe.md) into `docs/cookbook/`. Use one
  top-level heading, a unique filename within the folder and relative Markdown
  links including the extension. Reserve `index.md` for section landing pages.
  Register new modules in `sidebars.js` and `Doxyfile.in`.
- Use `[Window](api:platform::Window)` or `[Mode](api:platform::WindowDecoration)`.
  The key omits the leading Ladybyte namespace. Doxygen's tag file provides
  the page and anchor. Missing keys fail the build. API pages link back to
  the manual pages and recipes that cite them. Overloaded names resolve to one entry.
- Put concise contracts next to declarations using `///`, `@param`, `@tparam`,
  `@return` and `@throws`. Document ownership, thread and invalidation rules.
  Doxygen extracts declarations even without comments. Review coverage manually.
- Use fenced Mermaid blocks for conceptual diagrams. Graphviz produces API
  inheritance and collaboration diagrams. Keep examples compilable.
  The marker `<!-- desktop -->` embeds the checked-in desktop program.
  Verify it with `cmake --build build --target ladybyte-desktop` in a native build.
- Edit shared design variables in `static/site.css`. The API theme script
  uses the same stored color preference as Docusaurus. Search matches page
  titles and C++ names within the selected version, without a hosted service.

CMake runs Doxygen into `docs/static/api/`. The preparation script writes
`docs/.generated/`, adds API navigation and builds the search index.
Docusaurus assembles `docs/build/`. The checker validates targets, anchors
and diagram output. Fix warnings and broken links at their source. After
changing a route, clear stale Docusaurus caches with
`cd docs && npx docusaurus clear` if old links persist, then rebuild from the root.

## Hosting and releases

Deploy the **contents** of `docs/build/` to a static host. For a subpath
set the origin and slash-delimited mount point before building. For example,
use a separate staging directory to reproduce project Pages locally.

```sh
export DOCS_URL=https://noon-in-jar.github.io
export DOCS_BASE=/ladybyte/
cmake --build build-docs --target docs
bash docs/releases.sh
mkdir -p build-preview
cp -R docs/build build-preview/ladybyte
python3 -m http.server 8000 --bind 127.0.0.1 --directory build-preview
```

Start with an empty staging directory. Visit [the mounted site](http://127.0.0.1:8000/ladybyte/).
Unset DOCS_URL and DOCS_BASE before rebuilding for the default preview.

Each release is a complete site with its own API, examples and search index.
List trusted, immutable release tags such as `v1.2.0` in `versions.txt`, one
per line, starting with releases that contain this documentation build.
Fetch the tags locally first. The main manual links to the listed versions.
The Bash release script uses Git and tar to extract each tag into a temporary
directory, installs its locked dependencies and builds with DOCS_VERSION and
DOCS_BASE set for `versions/<tag>/`. Run it once after each main build.
Older tags without these sources cannot be rendered by this script.

In repository Settings → Pages select **GitHub Actions** as the publishing
source. The [workflow](../.github/workflows/docs.yml) validates pull requests,
pushes to main and manual runs. Only successful main pushes or manual runs
on main upload and deploy the assembled site. The deployment job alone has
Pages write and OIDC permissions. Adjust the workflow's origin and base for
a custom domain. The local preview never publishes anything.
