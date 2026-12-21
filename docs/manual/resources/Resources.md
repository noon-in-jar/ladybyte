# Resources

Link `ladybyte::resources` and include `<ladybyte/resources.h>` for the
C++23 runtime. It uses threads and libzstd. A separate `ladybyte::assets`
adapter connects the runtime to text, graphics and UI. See the
[application recipe](../../cookbook/Resources.md).

## Virtual files

[VirtualFileSystem](api:resources::VirtualFileSystem) owns shared
[Mount](api:resources::Mount) providers. A URI consists of a scheme and
a case-sensitive key. `normalize` lowercases the ASCII scheme, removes dot
components and repeated internal separators, and rejects traversal above
the root, absolute native paths, backslashes, controls, reserved device names
and ambiguous punctuation. Use forward slashes and portable filenames.
There is no percent decoding. `resolve("app://styles/main.css", "../a.png")`
returns `app://a.png`. A scheme can have several prefixes.

```cpp
using namespace ladybyte::resources;
VirtualFileSystem fs;
auto memory = std::make_shared<MemoryMount>();
auto id = fs.mount("user://", memory);
std::string value = "{}";
fs.write("user://settings.json", std::as_bytes(std::span(value)));
auto input = fs.openStream("user://settings.json");
fs.unmount(id);
auto bytes = input->read();
```

Higher numeric priority wins. Newer mounts win ties, regardless of prefix
length. Missing keys fall through. Writes target the first matching mount
and fail on a read-only provider. `files(prefix)` recursively enumerates
sorted, unique file URIs. `exists`, `metadata`, `read` and `readText` use the
same resolution order. VFS `openStream` returns null for absence. Manager
reads and opens throw `ResourceError` on absence. Native filesystem errors
and loader exceptions can propagate. Text reads preserve the bytes.

- `MemoryMount` copies on write and retains previous buffers for existing readers.
- `DirectoryMount(root, writable = false)` requires an existing trusted root.
  On POSIX, component walks use directory descriptors and no-follow flags.
  Writes use an exclusive temporary file and atomic rename. Windows checks
  reparse points by path. Keep roots private and their ancestors stable,
  particularly on Windows. Do not allow hostile concurrent filesystem changes.
- `PackageMount` takes a filename, stream or shared immutable byte vector.
  The index stays resident. Entry streams retain the underlying source.
- `mountLazy(prefix, factory, priority)` runs the factory on the first
  matching operation, including enumeration. A throwing factory can be retried.

[ResourceStream](api:resources::ResourceStream) has no shared cursor.
Call `readAt(offset, writableSpan)` from independent readers. It returns the
number copied, zero at EOF. `metadata()` gives logical size and revision.
`read(limit)` defaults to 512 MiB. `mapped()` borrows contiguous bytes until
stream release. Empty means empty data or unavailable mapping. Use
`readAt` as fallback. Replace loose files atomically, never truncate a
mapped file in place. VFS operations snapshot the provider list.

## Build configuration

The native `lbpack` tool uses toml++. Paths in the configuration are
relative to the TOML file. An explicit CLI output directory is relative
to the invocation directory. Keep output outside every input tree.

```sh
lbpack validate resources.toml
lbpack build resources.toml -o build/resources
lbpack create resources/images -o images.lbp
lbpack list images.lbp
lbpack inspect images.lbp
lbpack verify images.lbp
lbpack extract images.lbp -o extracted
lbpack extract images.lbp --resource logo.png -o extracted
lbpack embed images.lbp -o images.cpp
```

Build and validate default to `resources.toml`. Exit status is zero on
success and one on error. Create preserves paths relative to its input.
Verify reads every chunk. Standalone embed emits `lb_data` and `lb_size`
for one file. Build emits a combined `resources.cpp`, a `resources.lbc`
catalog, archives and an installation script. The private `.lbpack` directory
stores input and archive fingerprints. Its private `loose.index` index contains
absolute source paths for `Bundle::useLooseFiles`. Never distribute this
directory. Optional packages with no entries skip archive generation. A scan on each build detects
membership and content changes. Unchanged packages skip compression.
The writer and generated source currently buffer whole output packages.
Use the same toolchain and Zstd version for reproducible bytes.

| Section | Settings |
| --- | --- |
| `[resources]` | `root` defaults to `resources`, `roots` is an array overriding it. `output` defaults to `build/resources`. Output is always sorted, including when `deterministic = false` permits nondeterminism. |
| `[defaults]` | All mount and per-entry settings below. |
| `[[package]]` | Required unique `name` with ASCII letters, digits, hyphens or underscores. `output` defaults to the name plus `.lbp`. Override `root` or `roots`, `include` (default `["**"]`), `exclude` (default empty), `strip_prefix`, `prefix`, `dependencies` (package names), `optional` and `embed` (both false). |
| `[[rule]]` | Required `pattern`, optional `package` and per-entry settings. |
| `[[group]]` | Unique `name`, `packages` array and `preload` array of full catalog URIs. |

Patterns match original source-relative paths before stripping and adding
prefixes. `*` and `?` match within a segment. A whole `**` segment matches
zero or more segments. Exclusion wins. Duplicate keys, conflicting ownership,
unknown settings and dependency cycles fail validation. Effective settings
apply in order from engine defaults to project defaults, package, global
matching rules, then package matching rules. Later matches within each tier win.

Mount settings are `mount` (default `app://`), integer `mount_priority`
(default zero) and `mount_policy`. Per-entry settings include `compression`
(`zstd` or `none`), `compression_level` (default 3), `chunk_size` (default
1 MiB, maximum 16 MiB), `load_policy`, `unpack_policy`, `extract_to` (default
`cache://`), `cache_policy` and `cache_budget`. Sizes accept integer byte
counts or strings such as `"256 KiB"`, `"16 MiB"`, `"1 GiB"` and `"128 B"`.

## Catalog and policies

[PackageCatalog](api:resources::PackageCatalog) serializes a versioned
`LBC1` text manifest with quoted fields. Package records include format
version, filename, mount settings, flags, budget and dependencies. Resource
records contain relative paths and resolved policies. Group records follow.
The runtime builds an ownership map without parsing TOML. Use
`initialize(absoluteCatalogPath)` for all-external sets. For embedded
packages pass `embeddedResources()` and an absolute package directory.
Configure extraction roots before initialization. Use one manager per catalog.

| Setting | Behavior |
| --- | --- |
| `mount_policy = "startup"` | Open the package and read its index at initialization. |
| `on_demand` (default mount) | Resolve the owner on a manager request. Direct VFS calls only see mounted providers. |
| `manual` mount | Call `mountPackage` or explicitly mount a group. Automatic requests cannot activate manual dependencies. |
| `load_policy = "on_demand"` (default) | Read on request. `preloadPackage` can pin the raw bytes. |
| `preload` | Pin raw bytes at initialization for nonmanual packages. This can activate an on-demand package. |
| `stream` | Skip ordinary package preloads. Use `openStream` for incremental reads. |
| `manual` load | Skip automatic and package preloads. Explicit reads and group preload lists request data directly. |
| `unpack_policy = "memory"` (default) | Read bytes without physical output. |
| `stream` | The loader can consume the stream directly. Explicit whole reads still request all bytes. |
| `memory_mapped` | Raw loads prefer mapped bytes and copy into owned storage. Use the stream view for zero-copy access. Compressed entries fall back to decoding. POSIX files support mapping. |
| `extract_on_demand` | Native consumers call `materialize` when they need a path. |
| `extract_on_mount` | Materialize selected entries during package mount. |
| `extract_on_startup` | Materialize at initialization. Combining this with manual mounting fails validation. |
| `manual` unpack | Only explicit materialization writes a file. |

`extractionRoot("cache://", directory, true)` requests best-effort removal
on final lease release. The default retains files. `extract_to` can select
a subdirectory. Materialization compares existing bytes and verifies the
atomic replacement. Keep the returned shared path alive. Use a private
cache per manager for temporary files. Files are never executed.

`mountGroup`, `preloadGroup`, `group` and `unmountGroup` manage logical
sets. Dependencies mount first in declared order. Named group ownership
is idempotent. Explicitly mounted packages and other active groups retain
shared dependencies. `unmountPackage` releases explicit ownership. Existing
streams and decoded handles survive unmount. Optional missing archives
are skipped. A required unavailable dependency fails mounting.

## Loading and retention

[ResourceManager](api:resources::ResourceManager) owns a VFS, the catalog,
a worker pool (default two), dependency graph and caches. Register each
`ResourceLoader<T>` once before work begins. The borrowed `ResourceLoadContext`
provides URI, options, effective policy and stream. Use `ctx.load<T>(reference)`
for synchronous dependencies. Relative paths resolve from the parent URI.
Cycles fail. Cache identity combines canonical URI, type, options string
and source revision. Shared futures coalesce concurrent decodes.

`loadAsync<T>` returns a future. Progress callbacks receive completed and
total counts on the executing thread. Single loads report start and finish.
A stop token cancels a subscriber before or after decoding. Shared work
can finish. Group and package preloads check cancellation between files.
Avoid waiting on queued jobs from worker callbacks. Destroy the manager
from its owning thread after callers stop. The destructor joins workers.
Create renderer objects on the renderer thread and dispatch their final
destruction there through a custom deleter when necessary.

| Cache policy | Retention |
| --- | --- |
| `none` | Share in-flight work only. |
| `weak` (default) | Reuse while a consumer or preload owns a handle. |
| `persistent` | Keep a strong reference until explicit invalidation, package eviction or manager destruction. |
| `lru` | Trim least recently used unreferenced entries against soft limits. |

`setBudget` sets the global LRU limit (256 MiB initially). `setTypeBudget`
sets a type limit. Package and rule budgets constrain package trimming.
`trim()` requests release of all unreferenced LRU values. Active consumers
can exceed limits. `statistics()` reports hits, misses and tracked raw and
decoded bytes. Supply a size callback for dynamic allocations. Extracted
files are outside these counters. `state` reports queued, loading, ready,
failed or unloaded. Use `invalidate(uri)` to drop all revisions and parents,
then load again. `evictPackage` applies invalidation across a package.
Call `pollChanges()` in development to detect revision changes and refresh
affected consumers. This uses metadata polling, so explicitly invalidate
edits that preserve the revision.

## LBP version 1

All integers are unsigned little-endian. No native structs or padding
are stored. `pack` accepts sorted keys and `PackageEntry` sources.
`compress` and `decompress` operate on a single bounded chunk.

| Region | Fields in byte order |
| --- | --- |
| Header (32 bytes) | ASCII LBP and zero, version u16, flags u16 (zero), count u32, index offset u64, index size u64, index CRC-32 u32 |
| Payload | Contiguous independent chunks in sorted key order |
| Index entry | Path length u16, path bytes, path CRC-32 u32, codec u8 (0 stored, 1 Zstd), logical size u64, chunk count u32 |
| Chunk descriptor | Absolute offset u64, stored size u64, logical size u64, logical CRC-32 u32 |

The index ends at EOF. The reader limits it to 64 MiB and 100,000
entries, verifies contiguous ranges and sums before payload access, and
checks decoded chunks when read. Empty files have zero chunks. CRC-32
detects accidental corruption. It provides no authentication or encryption.
Treat manifests, native libraries and fonts as trusted application inputs.

## Asset integration and platform APIs

`memory(sharedBytes)` retains a caller-owned vector. `staticMemory(view)`
borrows immutable, static storage for the lifetime of the program. Generated
bundles use the latter for embedded archives. No default font or licensed
third-party content ships with this module. Include the relevant license
files when adding your own built-in assets.

Include `<ladybyte/assets.h>` and call `assets::registerLoaders(manager)`
once. `load<graphics::ImageData>` uses the existing PNG decoder.
[Font](api:assets::Font) stores the bytes for a FreeType memory face and a
read-only HarfBuzz blob. Use `family`, `style`, `weight`, `italic` and
`glyph(scalar)` without creating a window. A zero glyph means the caller
needs a fallback. For UI rendering, `assets::applyStyleSheet` resolves imports.
Elements retain computed backgrounds. Matching font faces require an
extraction policy and Pango file registration. See
[external styles](../ui/ExternalStyles.md) for the binding and reload APIs.
Use the UI thread for registration and applying styles.

The implementation follows the [Zstandard API](https://facebook.github.io/zstd/zstd_manual.html),
[FreeType face lifetime rules](https://freetype.org/freetype2/docs/reference/ft2-face_creation.html),
[HarfBuzz blob ownership modes](https://harfbuzz.github.io/harfbuzz-hb-blob.html)
and [Pango file registration](https://docs.gtk.org/Pango/method.FontMap.add_font_file.html).
