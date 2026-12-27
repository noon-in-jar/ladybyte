---
title: FileInput
---

# FileInput

A renderer-independent file chooser, backed by the browser's real file input,
desktop file-dialog service, or native mobile document provider. Unlike
`platform::files::File` (which represents a filesystem location within a known
directory), a selected-file capability grants read access only to a document
the user chose. The application never receives a filesystem path or provider
URI through this API.

## Declarative LBX

```cpp
#include <ladybyte/ui/declarative.h>

struct ImportText {
  ladybyte::ui::declarative::State<std::string> status{"No file selected"};
  ladybyte::ui::declarative::ElementRef<ladybyte::ui::FileInput> input;
  auto render() {
    using namespace ladybyte::ui::declarative;
    return <Panel>
      <FileInput ref={input} accept=".txt,text/plain" multiple
        onChange={[this](const ladybyte::ui::FilesChanged& e){
          status.set(e.files.empty() ? "None" : e.files.front().metadata().name);
        }}
        onCancel={[this](const ladybyte::ui::FileSelectionCancelled&){
          status.set("Cancelled");
        }}
        onError={[this](const ladybyte::ui::FileSelectionFailed& e){
          status.set(e.message);
        }}/>
      <Label bind:text={status}/>
      <Button onClick={[this]{if(auto* f=input.get())f->clear();}}>Clear</Button>
    </Panel>;
  }
};
```

With no `multiple` attribute a single file may be chosen. `accept` is a comma-separated
chooser hint (extensions or MIME types); it is not content validation. Some
desktop dialogs can only filter by extension. Always validate untrusted file
bytes before interpreting them. Empty filters allow all supported documents.

## Imperative C++

```cpp
auto& input = parent.createElement<ladybyte::ui::FileInput>();
input.setAccept(".txt");
input.setMultiple(true);
auto changed = input.events.subscribe<ladybyte::ui::FilesChanged>(
  [](const auto& event) {
    if (event.files.empty()) return;
    auto file = event.files.front(); // copying retains the read-only grant
    file.read(0, 4096, [](ladybyte::ui::SelectedFile::ReadResult result) {
      if (!result) return; // unavailable, permission lost, unsupported seek, etc.
      // Interpret result.value() as untrusted bytes.
    });
  });
```

Retain the subscription for as long as it is needed. The callbacks run on
the UI thread; Web reads complete asynchronously, while native reads can
complete synchronously. Do not retain borrowed widget references in read
callbacks. Read at most 1 MiB per call; read in bounded chunks and handle
errors and short reads. An empty result means EOF. Metadata exposes a display
name, optional byte size, and a MIME type when the provider supplies one.
Metadata is not a trusted MIME/format declaration.

The files list contains only opaque read-only grants. A successful selection
replaces that list and emits `FilesChanged`; cancelling or failing leaves the
previous selection intact and emits its own event. Programmatic `clear()`
does not emit any change event. A grant copied by application code can
outlive the control and remains readable until released or revoked by the
provider. Do not store grants as persistent bookmarks; they are valid only
within the current application process.

## Platform projection

| Renderer | Native chooser | Read access |
| --- | --- | --- |
| Windows/Linux/macOS SDL | SDL3 open-file dialog | Retained read-only file stream |
| macOS AppKit | NSOpenPanel | Scoped native file handle |
| iOS UIKit | UIDocumentPickerViewController | Scoped native file handle |
| Android SDL (API 28+) | Storage Access Framework ACTION_OPEN_DOCUMENT | Read-only provider descriptor; nonseekable providers may reject range reads |
| Web | HTML input type=file | Browser File/Blob, no path exposed |

The chooser is opened on an explicit user action. No broad Android storage
permission, write permission, automatic upload, native path conversion on
Web/mobile, or implicit server submission is involved. File grants are not
serialized into ordinary string-valued Form submissions. A user application
may choose to process a grant explicitly. Embedded SDL contexts must install
the optional `Context::chooseFiles` host callback or report unavailable;
WindowUiHost installs this callback automatically. Native Apple and Android
device behavior needs verification on the corresponding operating systems.

The generated FeatureLab's **Selection and resources** page demonstrates
selection, display-name reporting, cancellation, errors and clearing.
