#include <ladybyte/ui/declarative.h>
#include <ladybyte/ui.h>
#include <ladybyte/ui/startup.h>
#include "../ui/portable/bridge.h"

#include <emscripten.h>
#include "canvas_frame.h"
#include <limits>
#include <unordered_map>
#include <unordered_set>

namespace ladybyte::ui::portable_detail {
  namespace {
    // Bridge v1. Strings are borrowed for one synchronous call.
    // clang-format off
    EM_JS_DEPS(ladybyte_dom, "$UTF8ToString,$lengthBytesUTF8,$stringToUTF8");
    EM_JS(int, lb_dom_send, (int id, const char* name, const char* data, double number), {
      try {
        Module.dom.apply(id, UTF8ToString(name), UTF8ToString(data), number);
        return 1;
      } catch (e) {
        Module.dom.error(e);
        return 0;
      }
    });

    EM_JS(int, lb_system_dark, (), {
      return typeof matchMedia === "function" && matchMedia("(prefers-color-scheme: dark)").matches;
    });
    // clang-format on

    std::string themeVariables(const ThemeTokens& t) {
      std::string variables;
      auto add = [&](const char* name, std::string value) {
        variables += "--lb-theme-";
        variables += name;
        variables += ':';
        variables += value;
        variables += ';';
      };
      auto color = [&](const char* name, graphics::Color c) {
        add(name, "rgb(" + std::to_string(c.red) + "," + std::to_string(c.green)
          + "," + std::to_string(c.blue) + ")");
      };
      color("primary", t.primary);
      color("on-primary", t.onPrimary);
      color("primary-container", t.primaryContainer);
      color("on-primary-container", t.onPrimaryContainer);
      color("secondary-container", t.secondaryContainer);
      color("on-secondary-container", t.onSecondaryContainer);
      color("surface", t.surface);
      color("on-surface", t.onSurface);
      color("surface-container", t.surfaceContainer);
      color("on-surface-variant", t.onSurfaceVariant);
      color("outline", t.outline);
      color("outline-variant", t.outlineVariant);
      color("error", t.error);
      color("on-error", t.onError);
      color("scrim", t.scrim);
      auto size = [&](const char* name, float value) { add(name, std::to_string(value) + "px"); };
      size("body-size", t.bodySize);
      size("label-size", t.labelSize);
      size("radius-small", t.radiusSmall);
      size("radius-medium", t.radiusMedium);
      size("radius-large", t.radiusLarge);
      size("spacing", t.spacing);
      size("control-height", t.controlHeight);
      auto percent = [&](const char* name, float opacity) {
        add(name, std::to_string(opacity * 100) + "%");
      };
      percent("hover-opacity", t.hoverOpacity);
      percent("pressed-opacity", t.pressedOpacity);
      percent("focus-opacity", t.focusOpacity);
      percent("disabled-content-opacity", t.disabledContentOpacity);
      percent("disabled-container-opacity", t.disabledContainerOpacity);
      add("scheme", t.dark ? "dark" : "light");
      return variables;
    }
  }

  // The host DOM exists before the Wasm module runs constructors. The
  // optional sink remains inert once the startup surface is dismissed.
  const startup::Session startupProgress([](const startup::Update& value) {
    apply(0,"startupProgress",value.message,value.fraction.value_or(-1));
  });

  EM_JS(int, lb_canvas_capture, (int id), {
    return Module.dom.captureCanvasPointer(id)?1:0;
  });
  bool captureCanvasPointer(int id) { return lb_canvas_capture(id); }
  bool systemDark() { return lb_system_dark(); }
  void applyTheme(std::optional<ThemeTokens> tokens) {
    const auto variables = tokens ? themeVariables(*tokens) : std::string{};
    if (!lb_dom_send(0, "theme", variables.c_str(), 0))
      throw std::runtime_error("DOM theme operation failed");
  }

  void apply(int id, const char* name, const std::string& data, double number) {
    if (data.contains('\0') || !lb_dom_send(id, name, data.c_str(), number)) {
      throw std::runtime_error(std::string("DOM operation failed: ") + name);
    }
  }

  namespace {
    // clang-format off
    EM_JS(int, lb_interactive, (int id), {
      return Module.dom.interactive(id) ? 1 : 0;
    });

    EM_JS(int, lb_select_open, (int id), {
      return Module.dom.selectOpen(id) ? 1 : 0;
    });

    EM_JS(int, lb_has_image, (const char* uri), {
      return Module.dom.hasImage(UTF8ToString(uri)) ? 1 : 0;
    });

    EM_JS(int, lb_text_length, (int id), {
      const value = Module.dom.textValue(id);
      const n = lengthBytesUTF8(value);
      return n <= 16777216 ? n : -1;
    });
    EM_JS(int, lb_text_copy, (int id, char* output, int capacity), {
      const value = Module.dom.textValue(id);
      if (lengthBytesUTF8(value) !== capacity - 1) return 0;
      stringToUTF8(value, output, capacity);
      return 1;
    });
    EM_JS(int, lb_graphemes, (const char* data, int length), {
      try {
        const decoder = new TextDecoder("utf-8", {fatal:true,ignoreBOM:true});
        const text = decoder.decode(HEAPU8.subarray(data, data + length));
        let count = 0;
        for (const item of new Intl.Segmenter(undefined, {granularity:"grapheme"}).segment(text)) ++count;
        return count;
      } catch (_) { return -1; }
    });

    // clang-format on
    int domKind(Type type) {
      switch (type) {
        case Type::Panel: return 0;
        case Type::Toolbar: return 1;
        case Type::Label: return 2;
        case Type::Button: return 3;
        case Type::Image: return 4;
        case Type::Picture: return 80;
        case Type::Slider: return 5;
        case Type::ProgressBar: return 6;
        case Type::Element: return 7;
        case Type::TextInput: return 8;
        case Type::TextArea: return 9;
        case Type::CheckBox: return 10;
        case Type::RadioButton: return 11;
        case Type::Switch: return 12;
        case Type::ComboBox: return 13;
        case Type::Select: return 14;
        case Type::SpinBox: return 15;
        case Type::Separator: return 16;
        case Type::Div: return 17;
        case Type::Span: return 18;
        case Type::Address: return 19;
        case Type::Article: return 20;
        case Type::Aside: return 21;
        case Type::Footer: return 22;
        case Type::Header: return 23;
        case Type::Hgroup: return 24;
        case Type::Main: return 25;
        case Type::Nav: return 26;
        case Type::Section: return 27;
        case Type::Search: return 28;
        case Type::Figure: return 29;
        case Type::Figcaption: return 30;
        case Type::Window: return 31;
        case Type::Body: return 32;
        case Type::H1: return 33;
        case Type::H2: return 34;
        case Type::H3: return 35;
        case Type::H4: return 36;
        case Type::H5: return 37;
        case Type::H6: return 38;
        case Type::P: return 39;
        case Type::Pre: return 40;
        case Type::Blockquote: return 41;
        case Type::Br: return 42;
        case Type::Hr: return 43;
        case Type::Ul: return 44;
        case Type::Ol: return 45;
        case Type::Li: return 46;
        case Type::ListMenu: return 47;
        case Type::Dl: return 48;
        case Type::Dt: return 49;
        case Type::Dd: return 50;
        case Type::Form: return 51;
        case Type::Fieldset: return 52;
        case Type::Legend: return 53;
        case Type::Output: return 54;
        case Type::Meter: return 55;
        case Type::ColorPicker: return 61;
        case Type::DatePicker: return 62;
        case Type::Table: return 63;
        case Type::Caption: return 64;
        case Type::Colgroup: return 65;
        case Type::Col: return 66;
        case Type::Thead: return 67;
        case Type::Tbody: return 68;
        case Type::Tfoot: return 69;
        case Type::Tr: return 70;
        case Type::Th: return 71;
        case Type::Td: return 72;
        case Type::Details: return 73;
        case Type::Summary: return 74;
        case Type::Portal: return 75;
        case Type::Popup: return 76;
        case Type::Dialog: return 77;
        case Type::FileInput: return 78;
        case Type::Canvas: return 79;
        default: throw std::invalid_argument("Widget is not implemented by Web");
      }
    }

    int serial = 0;
  }
  // Read before the first C++ Context is mounted, including imperative
  // applications that inspect the viewport during their main() function.
  // clang-format off
  EM_JS(void, lb_initial_viewport, (double* output), {
    const values = Module.dom.readViewport();
    for (let i=0; i<7; ++i) HEAPF64[(output >>> 3) + i] = values[i];
  });
  // clang-format on
  void initializeViewport() {
    static const bool initialized = [] {
      double values[7]{};
      lb_initial_viewport(values);
      publishViewport({{float(values[0]), float(values[1])},
        {float(values[2]), float(values[3]), float(values[4]), float(values[5])}, float(values[6])});
      return true;
    }();
    (void)initialized;
  }

  namespace {
    std::unordered_map<int, SelectedFile::Completion> fileReads;
    int fileReadSerial{};
    EM_JS(int, lb_file_count, (int id), {
      Module.lbPendingSelection=Module.dom.takeFileSelection(id);
      if (Module.lbPendingSelection === "unavailable") return -2;
      if (Module.lbPendingSelection === null) return -1;
      return Module.lbPendingSelection.length;
    });
    EM_JS(int, lb_file_retain, (int index), {
      return Module.dom.retainFile(Module.lbPendingSelection[index]);
    });
    EM_JS(void, lb_file_done, (), { Module.lbPendingSelection=null; });
    EM_JS(void, lb_file_release, (int id), { Module.dom.releaseFile(id); });
    EM_JS(double, lb_file_size, (int id), { return Module.dom.fileMetadata(id).size; });
    EM_JS(int, lb_file_metadata_length, (int id,int key), {
      const file=Module.dom.fileMetadata(id);
      return lengthBytesUTF8(key ? file.type : file.name);
    });
    EM_JS(void, lb_file_metadata_copy, (int id,int key,char* dest,int capacity), {
      const file=Module.dom.fileMetadata(id);
      stringToUTF8(key ? file.type : file.name,dest,capacity);
    });
    EM_JS(void, lb_file_read, (int file,int request,double offset,int count), {
      Module.dom.fileRead(file,offset,count).then(bytes=>{
        const pointer=Module._lb_file_allocate(request,bytes.length);
        if (bytes.length && !pointer) { Module._lb_file_finish(request,0); return; }
        HEAPU8.set(bytes,pointer);
        Module._lb_file_finish(request,1);
      },()=>Module._lb_file_finish(request,0));
    });
    std::unordered_map<int,SelectedFile::Bytes> readBuffers;
    struct WebFileGrant {
      int id{};
      ~WebFileGrant() { if (id) lb_file_release(id); }
    };
  }
  extern "C" EMSCRIPTEN_KEEPALIVE void* lb_file_allocate(int request,int count) {
    if (!fileReads.contains(request)||count<0||std::size_t(count)>SelectedFile::maxReadSize) return nullptr;
    auto& bytes=readBuffers[request]; bytes.resize(count); return bytes.data();
  }
  extern "C" EMSCRIPTEN_KEEPALIVE void lb_file_finish(int request,int success) {
    auto entry=fileReads.extract(request);
    if (entry.empty())return;
    auto bytes=readBuffers.extract(request);
    auto cb=std::move(entry.mapped());
    if(success&&!bytes.empty())cb(std::move(bytes.mapped()));
    else cb(std::unexpected("Unable to read selected file"));
    declarative::update();
  }
  FileSelectionResult takeFiles(int id) {
    const auto count=lb_file_count(id);
    struct Clear { ~Clear(){lb_file_done();} } clear;
    if(count==-1)return std::optional<SelectedFiles>{};
    if(count<0)return std::unexpected("Browser file chooser is unavailable");
    SelectedFiles files;
    try {
      for (int i=0;i<count;++i) {
        auto grant=std::make_shared<WebFileGrant>();
        grant->id=lb_file_retain(i);
        auto field=[&](int key){
          const int length=lb_file_metadata_length(grant->id,key);
          std::string result(length+1,'\0');
          lb_file_metadata_copy(grant->id,key,result.data(),length+1);result.resize(length);return result;
        };
        auto size=lb_file_size(grant->id);
        files.emplace_back(SelectedFile::Metadata{field(0),field(1),std::uint64_t(size)},
          [grant](std::uint64_t offset,std::size_t count,SelectedFile::Completion done){
            if (offset>9007199254740991ULL-count||fileReadSerial==INT_MAX) {
              done(std::unexpected("Browser file read range unavailable"));return;
            }
            int request=++fileReadSerial;
            fileReads.emplace(request,std::move(done));
            lb_file_read(grant->id,request,double(offset),int(count));
          });
      }
    } catch (const std::exception& e) { return std::unexpected(e.what()); }
    return std::optional<SelectedFiles>{std::move(files)};
  }

  int createWidget(Type type) {
    if (serial == INT_MAX) throw std::overflow_error("DOM handles exhausted");
    const int id = ++serial;
    apply(id, "create", {}, domKind(type));
    return id;
  }
  void removeWidget(int id) noexcept {
    lb_dom_send(id, "remove", "", 0);
  }
  bool interactive(int id) { return lb_interactive(id); }
  bool selectOpen(int id) { return lb_select_open(id); }
  bool hasImage(const std::string& uri) { return lb_has_image(uri.c_str()); }
  std::string readText(int id) {
    const int size = lb_text_length(id);
    if (size < 0) throw std::invalid_argument("Web text exceeds 16 MiB");
    std::string value(size + 1, '\0');
    if (!lb_text_copy(id, value.data(), size + 1)) throw std::invalid_argument("Invalid DOM text");
    value.resize(size);
    return value;
  }
  std::size_t countGraphemes(std::string_view value) {
    if (value.size() > 16777216 || value.contains('\0')) throw std::invalid_argument("Invalid Web editor UTF-8");
    const int count = lb_graphemes(value.data(), value.size());
    if (count < 0) throw std::invalid_argument("Invalid Web editor UTF-8 or unavailable grapheme segmentation");
    return static_cast<std::size_t>(count);
  }
}

extern "C" {
  EMSCRIPTEN_KEEPALIVE void lb_viewport(double width, double height,
    double left, double top, double right, double bottom, double ratio) {
    try {
      if (ladybyte::ui::portable_detail::publishViewport(
          {{float(width), float(height)}, {float(left), float(top), float(right), float(bottom)}, float(ratio)}))
        ladybyte::ui::declarative::update();
    } catch (const std::exception& e) {
      ladybyte::ui::portable_detail::apply(0, "error", e.what());
    }
  }
  EMSCRIPTEN_KEEPALIVE void lb_flush() {
    ladybyte::ui::declarative::update();
  }
  EMSCRIPTEN_KEEPALIVE void lb_clear() {
    ladybyte::ui::portable_detail::clear();
  }
  EMSCRIPTEN_KEEPALIVE void lb_canvas_measure(int id,double w,double h) {
    using namespace ladybyte::ui;
    try {
      auto size=portable_detail::canvasMeasure(id,{float(w),float(h)});
      portable_detail::apply(id,"canvasNaturalWidth",{},size.width);
      portable_detail::apply(id,"canvasNaturalHeight",{},size.height);
    } catch (const std::exception& e) { portable_detail::apply(0,"error",e.what()); }
  }
  EMSCRIPTEN_KEEPALIVE void lb_canvas_frame(int id,double w,double h,double x,double y) {
    using namespace ladybyte::ui;
    try {
      auto list=portable_detail::canvasRecord(id,{float(w),float(h)},{float(x),float(y)});
      portable_detail::apply(id,"canvasFrame",web_detail::canvasFrame(list));
    } catch (const std::exception& e) { portable_detail::apply(0,"error",e.what()); }
  }
  EMSCRIPTEN_KEEPALIVE void lb_canvas_input(int id,int action,double x,double y,int key,int repeat,int modifiers,double dx,double dy,double ox,double oy) {
    using namespace ladybyte::ui;
    if(action<0 || action>int(Action::Wheel))return;
    try {
      portable_detail::canvasInput(id,Input{Action(action),{float(x),float(y)},std::uint32_t(key),bool(repeat),
        {bool(modifiers&1),bool(modifiers&2),bool(modifiers&4),bool(modifiers&8)},{float(dx),float(dy)}},{float(ox),float(oy)});
      declarative::update();
    } catch (const std::exception& e) { portable_detail::apply(0,"error",e.what()); }
  }
  EMSCRIPTEN_KEEPALIVE void lb_event(int id, int event, double value) {
    ladybyte::ui::portable_detail::handleEvent(id, event, value);
  }
}
