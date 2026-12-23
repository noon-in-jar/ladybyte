# Ladybyte projects

Use the source checkout's `tools/ladybyte` with Python 3.11 or newer,
CMake 4, Ninja and the [engine build prerequisites](../index.md).
The framework currently provides a source-tree aggregate target.
The separately installable LBX compiler alone cannot build a UI application.

Clone [LBX](https://github.com/noon-in-jar/lbx) beside Ladybyte as `../lbx`
or set `LADYBYTE_LBX_SOURCE_DIR` in CMake to its checkout.

## Commands

Put the checkout's `tools` directory on PATH. The CLI uses the checkout
containing the script unless `LADYBYTE_SOURCE_DIR` names another checkout.
Run these commands in a shell with a C++23 toolchain.

```sh
ladybyte new MyApplication --template application
ladybyte new Widgets --template library
cd MyApplication
ladybyte configure
ladybyte check
ladybyte build
ladybyte run
ladybyte clean
ladybyte build --config Release
cmake --install build --prefix dist
```

`new` defaults to application. Use `ladybyte init` in an existing directory
whose name is a valid target identifier. Generation rejects collisions.
`check` builds the configured target, including LBX translation and package
validation. CSS is validated at runtime. `clean` invokes CMake's clean target.
Use `--manifest /path/to/ladybyte.toml` to select another project.
The CLI defaults to Debug. The supplied `dev` preset assumes the default
build folder. For direct CMake use set `LADYBYTE_SOURCE_DIR` in the
environment or as a cache path.

## Manifest

Paths resolve against the manifest. The following example shows every
setting. `generated` is a subdirectory of the CMake binary directory.
The source and UI directories hold editable files. Keep packages and
translated files in the build tree. Empty categories and the suggested
`tests`, `ui/views`, and `resources/styles/views` directories are optional.

```toml
[project]
name = "Studio"
id = "com.example.studio"
type = "application"
version = "0.1.0"
description = "A Ladybyte application"

[paths]
source = "src"
ui = "ui"
resources = "resources"
build = "build"
generated = "generated"

[application]
target = "Studio"
entry = "src/main.cpp"

[lbx]
entry = "ui/App.lbx"
include_paths = ["ui", "src"]

[resources]
config = "resources.toml"

[styles]
global = ["app://styles/main.css"]

[development]
loose_resources = true
hot_reload = true
```

`project.name` is required. The ID, version and description are descriptive
strings. Type defaults to application. For a library use `type = "library"`
and omit `application.entry`. Game and plugin types are reserved for future
work. The target defaults to the project name. Omit `lbx.entry` for native
projects. One LBX translation unit and all LBXH headers under the UI root
are registered automatically. Keep LBX sources and include roots under the
CMake source directory. Use normal CMake target commands for other C++
sources and external C++ headers. Resource paths must agree with the
[resource configuration](../resources/Resources.md), which owns all
package settings. Empty optional packages emit no new archive.

```cmake
cmake_minimum_required(VERSION 4.0)
project(Studio LANGUAGES C CXX)
set(LADYBYTE_BUILD_LBX ON CACHE BOOL "")
add_subdirectory(external/ladybyte ladybyte EXCLUDE_FROM_ALL)
add_executable(Studio src/application.cpp)
ladybyte_configure_project(TARGET Studio MANIFEST ladybyte.toml)
```

The helper adds the application entry if absent, links the aggregate,
generates `<ladybyte/project.h>`, invokes the existing translation and
packaging helpers and installs an executable and external files in
`bin` and `bin/resources`. Use a separate binary directory per package set.
For cross compilation supply `LADYBYTE_HOST_LBXC` and pass
`HOST_TOOL /absolute/path/to/lbpack` to the helper. External content changes
update the archive. Catalog membership, policies and embedded bytes can
change generated C++ and require a relink.

## Runtime

The template creates the manager and application, registers decoders,
sets a private extraction root and initializes the generated bundle beside
the executable using SDL's application base path. The catalog controls
startup work. Each new window has its own style context. Call the generated
example's `initializeStyles` to bind resources, register project sheets in
list order and mount the root. The host measures and paints in its event loop.

Both development settings default to false and are enabled only in Debug.
Loose mode uses lbpack's private build-tree index to map authorized package
entries to directory providers under the normal mount and loading policies.
Rebuild when adding or removing entries. Only use trusted build outputs.
The installer excludes that index, source files and TOML. Production uses
the generated catalog and embedded bytes plus any installed LBP archives.
See [external styles](../ui/ExternalStyles.md) and the
[project recipe](../../cookbook/Projects.md).

[API Reference · application::Application](api:application::Application)
