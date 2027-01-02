#include "image_form.h"
#include <ladybyte/ui.h>
#include <ladybyte/ui/declarative.h>

#include "../bridge.h"
#include "../inline_utf16.h"
#include "../apple_media_input.h"
#include "../apple_media_accessibility.h"
#include "../apple_media_data.h"
#include "../apple_media_output.h"
#include "../apple_media_presentation.h"
#include <ladybyte/ui/detail/native_css_color.h>
#include <ladybyte/ui/detail/native_css_scripting.h>
#include <ladybyte/ui/detail/native_css_display.h>
#include "basic_form.h"
#include "toggle_form.h"
#include "text_form.h"
#include "range_form.h"
#include "selection_form.h"
#include "semantic_form.h"
#include "document_elements.h"
#include "semantic_list_form.h"
#include <ladybyte/ui/detail/list_marker.h>
#include <ladybyte/ui/detail/font_metrics.h>
#include <ladybyte/ui/detail/system_colors.h>
#include <ladybyte/ui/detail/rich_css.h>
#include <ladybyte/ui/detail/zero_text_projection.h>
#include "document_head.h"
#include "scoped_form.h"
#include "../../../ios/picker_projection.h"
#include "../../../ios/style_tree.h"
#include "../../../ios/numeric_projection.h"
#include "../../../macos/projection.h"
#include "../../../macos/layout_projection.h"
#include "../../../macos/spin_projection.h"
#include "../../../macos/field_editor_paint.h"
#include "../../../web/canvas_frame.h"
#include "canvas_form.h"

#include <algorithm>
#include <iostream>
#include <map>
#include <stdexcept>
#include <vector>
#include <thread>

using namespace ladybyte::ui;

namespace {
  struct View {
      Type type;
      std::map<std::string,std::string> strings;
      std::map<std::string,double> numbers;
      int parent{}, index{};
      bool visible = true, enabled = true;
      std::string editorText, committed;
      bool composing{};
      ladybyte::ui::ios_detail::PickerProjection picker;
      bool popup{};
      int optionCommits{};
      ladybyte::core::RichTextReceiver richReceiver;
      std::optional<ladybyte::core::RichText> rich;
      int richCommits{};
  };
  std::map<int,View> views;
  FileSelectionResult fileResult=std::optional<SelectedFiles>{};
  int serial = 0;
  std::string error;
  std::vector<std::pair<std::string,std::string>> documentOps;
  std::string hostDirection;
  std::optional<ThemeTokens> projectedTheme;
  int themeProjections{};

  void assertView(bool result, const char* expression, int line) {
    if (!result) throw std::runtime_error(std::string(expression) + " at " + std::to_string(line));
  }
#define CHECK(x) assertView(bool(x), #x, __LINE__)

  int named(std::string_view value) {
    for (const auto& [id, v] : views) {
      auto found = v.strings.find("id");
      if (found != v.strings.end() && found->second == value) return id;
    }
    throw std::runtime_error("Widget missing: " + std::string(value));
  }

  template<class F>
  bool throws(F&& operation) {
    try { operation(); return false; }
    catch (const std::exception&) { return true; }
  }
}

namespace ladybyte::ui::portable_detail {
  FileSelectionResult takeFiles(int) { return std::exchange(fileResult,std::optional<SelectedFiles>{}); }
  int createWidget(Type type) {
    // Match the supported UIKit projection; other portable widgets fail clearly.
#ifdef LB_UI_APPKIT
    if (!appkit_detail::supports(type)) throw std::invalid_argument("Unsupported test AppKit widget");
#else
    if (!isOverlayType(type) && !isSemanticContainer(type) && !isTextBlock(type) && !isRuleType(type) && type != Type::Element && type != Type::Panel && type != Type::Label
        && type != Type::Button && type != Type::Summary && type != Type::Image && type != Type::Picture && type != Type::Toolbar
        && type != Type::CheckBox && type != Type::RadioButton && type != Type::Switch
        && type != Type::TextInput && type != Type::TextArea
        && type != Type::Slider && type != Type::ProgressBar && type != Type::Meter && type != Type::SpinBox && type != Type::Separator
        && type != Type::ComboBox && type != Type::Select
        && type != Type::ColorPicker && type != Type::DatePicker && type != Type::FileInput && type != Type::Canvas)
      throw std::invalid_argument("Unsupported test UIKit widget");
#endif
    const int id = ++serial;
    views.emplace(id, View{type});
    return id;
  }

  void removeWidget(int id) noexcept { views.erase(id); }

  bool systemDark() { return false; }
  void applyTheme(std::optional<ThemeTokens> tokens,std::optional<ThemeTokens>,std::optional<ThemeTokens>) {
    projectedTheme = std::move(tokens);
    ++themeProjections;
  }

  void apply(int id, const char* name, const std::string& data, double number) {
    std::string_view op(name);
    if (!id) {
      if (op == "reset") { views.clear(); error.clear(); documentOps.clear(); hostDirection.clear(); projectedTheme = {}; }
      else if (op.starts_with("head")) documentOps.emplace_back(op, data);
      else if (op == "direction") hostDirection = data;
      else if (op == "error") { views.clear(); error = data; }
      else if (op == "validateRichCss") { (void)ladybyte::ui::detail::parseRichDeclarations(data); }
      return;
    }
    auto& view = views.at(id);
    if (op == "place") {
      const auto parent = std::stoi(data);
      if (parent) CHECK(isPanelType(views.at(parent).type));
      view.parent = parent;
      view.index = int(number);
    } else if (op == "richBegin") view.richReceiver.begin();
    else if (op == "richOpen") view.richReceiver.open(data);
    else if (op == "richText") view.richReceiver.text(data);
    else if (op == "richAttr") {
      const auto cut = data.find('\n');
      CHECK(cut != std::string::npos);
      view.richReceiver.attribute(data.substr(0,cut),data.substr(cut+1));
    } else if (op == "richClose") view.richReceiver.close();
    else if (op == "richCommit") {
      view.rich = view.richReceiver.finish();
      view.strings["text"] = view.rich->plain();
      ++view.richCommits;
    } else if (op == "text") {
      view.rich.reset();
      view.strings[name] = data;
    } else if(op=="defaultChecked") {
      CHECK((view.type==Type::CheckBox||view.type==Type::RadioButton));CHECK(number==0||number==1);view.numbers[name]=number;
    } else if(op=="indeterminate") {
      CHECK((view.type==Type::CheckBox||view.type==Type::ProgressBar));CHECK(number==0||number==1);view.numbers[name]=number;
    } else if (op == "checked") {
      CHECK(view.type == Type::CheckBox || view.type == Type::RadioButton || view.type == Type::Switch);
      CHECK(number == 0 || number == 1);
      view.numbers[name] = number;
    } else if (op == "textValue" || op == "syncTextValue" || op == "restoreTextValue" || op == "cancelComposition") {
      CHECK(view.type == Type::TextInput || view.type == Type::TextArea);
      if (op == "syncTextValue" && view.composing) return;
      view.committed = view.editorText = data;
      if (op != "syncTextValue") view.composing = false;
      view.strings[name] = data;
    } else if (op == "optionsBegin") view.picker.begin();
    else if (op == "option") view.picker.append(data, number != 0);
    else if (op == "optionsGroup") view.picker.group(data, number != 0);
    else if (op == "optionsGroupEnd") view.picker.endGroup();
    else if (op == "optionValue") {}
    else if (op == "suggestionsBegin" || op == "suggestion" || op == "suggestionLabel" || op == "suggestionsCommit") {}
    else if (op == "optionsCommit") {
      view.popup = false;
      view.picker.commit(static_cast<int>(number));
      ++view.optionCommits;
    } else if (op == "selectedIndex") view.picker.select(static_cast<int>(number));
    else if (op == "visible" || op == "enabled") {
      if (op == "visible") view.visible = bool(number);
      else view.enabled = bool(number);
      for (auto& [handle, projected] : views)
        if (!interactive(handle)) projected.popup = false;
    }
    else { view.strings[name] = data; view.numbers[name] = number; }
  }

  bool interactive(int id) {
    while (id) {
      auto v = views.find(id);
      if (v == views.end() || !v->second.enabled || !v->second.visible) return false;
      if(v->second.parent && views.at(v->second.parent).type==Type::Details && v->second.type!=Type::Summary &&
         views.at(v->second.parent).numbers["disclosureOpen"]==0) return false;
      id = v->second.parent;
    }
    return true;
  }
  bool captureCanvasPointer(int id) { return interactive(id) && views.at(id).type==Type::Canvas; }
  bool hasImage(const std::string& uri) { return uri == "app://images/cover.png" || uri == "app://images/wide.png" || uri == "app://images/retina.png" || uri == "app://images/tall.png"; }
  bool selectOpen(int id) { return views.at(id).popup; }
  std::string readText(int id) { return views.at(id).editorText; }
  // This projection only exercises ASCII validation. Real Unicode grapheme
  // segmentation is performed by UIKit or the browser, not this test double.
  std::size_t countGraphemes(std::string_view value) {
    if (value.contains('\0')) throw std::invalid_argument("Invalid text");
    return value.size();
  }
}

namespace {
  struct CustomProbeTheme : Theme {
    std::string_view name() const override { return "Custom Probe"; }
    std::string_view variant() const override { return "mocha"; }
    std::optional<ThemeTokens> tokens(bool) const override {
      auto result = materialTokens("dark");
      result.primary = {11,22,33};
      return result;
    }
  };

  void themeSelection() {
    CHECK(materialTokens("light").primary != materialTokens("dark").primary);
    CHECK(materialTokens("system", true) == materialTokens("dark"));
    CHECK(materialTokens("system") == materialTokens("light"));
    Context context, other;
    CHECK(!context.activeTheme());
    const auto before = themeProjections;
    context.setTheme(MaterialTheme("dark"));
    CHECK(themeProjections == before);
    auto& panel = context.createElement<Panel>();
    auto& button = panel.createElement<Button>("Go");
    button.setId("theme_button");
    button.setCss("background:red;");
    const auto id = named("theme_button");
    const auto dark = materialTokens("dark");
    CHECK(projectedTheme == dark);
    other.setTheme(MaterialTheme("light"));
    CHECK(projectedTheme == dark);
    context.resetTheme();
    CHECK(!projectedTheme);
    CHECK(named("theme_button") == id);
    CHECK(views.at(id).strings.at("css") == "background:red;");
    int calls = 0;
    auto connection = button.clicked.subscribe<Clicked>([&](const Clicked&) { ++calls; });
    context.setTheme(CustomProbeTheme{});
    CHECK(context.activeTheme()->variant() == "mocha");
    CHECK(projectedTheme->primary == (Color{11,22,33}));
    CHECK(calls == 0);
    portable_detail::handleEvent(id, 0, 0);
    CHECK(calls == 1);
    CHECK(throws([&] { context.setTheme(MaterialTheme("invalid")); }));
    CHECK(context.activeTheme()->variant() == "mocha");
    context.setRoot({});
    CHECK(!projectedTheme);
    declarative::mount<BasicForm>(context, BasicForm{});
    const auto first = named("basic_row1");
    CHECK(projectedTheme->primary == (Color{11,22,33}));
    context.setTheme(MaterialTheme("system"));
    CHECK(named("basic_row1") == first && projectedTheme == materialTokens("light"));
    declarative::unmount(context);
    declarative::setContent(declarative::Label("Material"), std::make_shared<MaterialTheme>("dark"));
    CHECK(projectedTheme == dark);
    declarative::unmount();
    CHECK(!projectedTheme);
  }

  void themeCascade() {
    using namespace ios_detail;
    StyleTree styles([](const std::string&) {
      return "button { background:red; border-radius:3px; } #label { color:blue; }";
    }, {}, {"app://theme-test.css"});
    styles.add(1, Type::Panel);
    styles.add(2, Type::Button);
    styles.add(3, Type::Label);
    styles.place(2, 1);
    styles.place(3, 1);
    styles.identity(3, "label");
    const auto native = styles.resolve(2);
    CHECK(!styles.resolve(1).background);
    const auto light = materialTokens("light"), dark = materialTokens("dark");
    styles.setThemeTokens(light);
    CHECK(styles.resolve(1).background == light.surface);
    CHECK(styles.resolve(2).background == (Color{255, 0, 0}));
    CHECK(styles.resolve(2).foreground == light.onPrimary);
    CHECK(uniformBorder(styles.resolve(2)).radius == 3);
    CHECK(styles.resolve(3).foreground == (Color{0, 0, 255}));
    styles.inlineStyle(2, "color:green; padding:1px;");
    styles.setThemeTokens(dark);
    CHECK(styles.resolve(1).background == dark.surface);
    CHECK(styles.resolve(2).foreground == (Color{0, 128, 0}));
    CHECK(styles.resolve(2).padding == (Insets{1, 1, 1, 1}));
    styles.inlineStyle(2, "");
    CHECK(styles.resolve(2).foreground == dark.onPrimary);
    styles.add(4, Type::CheckBox);
    styles.place(4, 1);
    styles.add(5, Type::TextInput);
    styles.place(5, 1);
    auto checked = styles.resolve(4, {.checked = true});
    auto unchecked = styles.resolve(4);
    CHECK(checked.themeIndicator == dark.primary);
    CHECK(unchecked.themeIndicator == dark.onSurfaceVariant);
    CHECK(checked.foreground == unchecked.foreground);
    CHECK(styles.resolve(4, {.disabled = true, .checked = true}).themeIndicator != dark.primary);
    auto field = styles.resolve(5);
    CHECK(field.background == dark.surface);
    CHECK(field.placeholder == dark.onSurfaceVariant);
    CHECK(field.themeMinimumHeight == dark.controlHeight);
    CHECK(uniformBorder(field).color == dark.outline);
    styles.inlineStyle(5, "color:red; border-color:blue; background-color:white;");
    CHECK(styles.resolve(5).foreground == (Color{255, 0, 0}));
    CHECK(uniformBorder(styles.resolve(5)).color == (Color{0, 0, 255}));
    CHECK(styles.resolve(5).background == (Color{255, 255, 255}));
    styles.setThemeTokens(std::nullopt);
    CHECK(!styles.resolve(4).themeIndicator);
    CHECK(styles.resolve(2) == native);
    styles.setThemeTokens(light);
    styles.reset();
    styles.add(4, Type::Panel);
    CHECK(!styles.resolve(4).background);
  }

  void imperative() {
    std::weak_ptr<void> life;
    {
      Context context;
      auto& root = context.createElement<Panel>(Orientation::Horizontal, 12);
      root.setId("root");
      auto& label = root.createElement<Label>("Ready");
      label.setId("label");
      auto& button = root.createElement<Button>("Go");
      button.setId("go");
      auto& image = root.createElement<Image>();
      image.setId("image");
      image.setSource("app://images/cover.png");
      image.setAlt("Art");
      image.setFit(ImageFit::Cover);
      life = button.lifetime();
      const int rid = named("root"), bid = named("go"), iid = named("image");
      CHECK(views.at(rid).numbers.at("spacing") == 12);
      CHECK(views.at(rid).numbers.at("orientation") == int(Orientation::Horizontal));
      CHECK(views.at(iid).strings.at("source") == "app://images/cover.png");
      CHECK(views.at(iid).strings.at("alt") == "Art");
      CHECK(views.at(iid).numbers.at("imageFit") == int(ImageFit::Cover));
      int clicks = 0;
      bool guarded = false;
      auto connection = button.clicked.subscribe<Clicked>([&](const Clicked&) {
        label.setText(std::to_string(++clicks));
        guarded = throws([&] { root.remove(button); });
      });
      portable_detail::handleEvent(bid, 0, 0);
      CHECK(clicks == 1 && guarded);
      CHECK(views.at(named("label")).strings.at("text") == "1");
      root.setEnabled(false);
      portable_detail::handleEvent(bid, 0, 0);
      CHECK(clicks == 1);
      root.setEnabled(true);
      root.moveChild(button, 0);
      CHECK(named("go") == bid && views.at(bid).index == 0);
      Context other;
      CHECK(throws([&] { other.createElement<Panel>(); }));
      CHECK(throws([&] { declarative::setContent(other, declarative::Label("No")); }));
      root.remove(button);
      CHECK(!views.contains(bid) && life.expired());
    }
    CHECK(views.empty());
  }

  void richInlineCss() {
    using namespace ladybyte;
    using core::RichText;
    using core::InlineTag;
    ios_detail::StyleTree styles([](const std::string&) {
      return "p { --ink: blue; font-size: 16px; } strong {color:red;} "
        ".word {font-size:23px;color:var(--ink)} #vocab {color:green}";
    }, {}, {"app://styles/inline.css"});
    styles.add(1, Type::Panel); styles.add(2, Type::P); styles.place(2, 1);
    CHECK(styles.boundary(1, true));
    CHECK(styles.scopedInline(1, ".word {--ink:#345678;}"));
    auto rich = RichText::mark(InlineTag::Strong,
      RichText::mark(InlineTag::Span, RichText::text("word"),
        {{"class","word"},{"id","vocab"},{"style","color:var(--ink);font-weight:normal;background-color:#abcdef;text-decoration:line-through"}}));
    auto runs = rich.runs(true, styles.richResolver(2, {16.f, false, false},rich), styles.richInitial(2));
    CHECK(runs.size() == 1);
    CHECK((runs[0].style.foreground == core::InlineColor{0x34,0x56,0x78,255}));
    CHECK((runs[0].style.background == core::InlineColor{0xab,0xcd,0xef,255}));
    CHECK(runs[0].style.scale == 23.f/16.f);
    CHECK(runs[0].style.boldOverride == false);
    CHECK(runs[0].style.strike);
    CHECK(styles.boundary(1, false));
    runs = rich.runs(true, styles.richResolver(2,{16.f,false,false},rich));
    CHECK((runs[0].style.foreground == core::InlineColor{0,0,255,255}));
    CHECK(throws([] { (void)detail::parseRichDeclarations("background-color:url(https://example.com/a)"); }));
  }

  void documentMetadata() {
    using namespace ladybyte::ui::document;
    const auto head = makeDocumentHead();
    CHECK(head.title() == "Ladybyte Metadata");
    CHECK(head.meta().size() == 1 && head.meta().front().first == "description");
    CHECK(head.resolve("other.css") == "app://styles/other.css");
    CHECK(head.icon() == "app://images/icon.png");
    CHECK(head.styles().size() == 2 && head.styles()[0].linked);
    CHECK(throws([] { makeHead(Title("a"), Title("b")); }));
    CHECK(throws([] { makeHead(Link("stylesheet", "https://example.com/x.css")); }));
    CHECK(throws([] { makeHead(Base("app://../")); }));
    CHECK(throws([] { makeHead(Meta("viewport", "width=200")); }));
    CHECK(throws([] { makeHead(Style("main {background-image:url(https://example.com/x);}")); }));
    CHECK(throws([] { makeHead(Meta().charset("UTF-16")); }));
    {
      Context context;
      std::optional<std::string> title;
      context.onDocumentTitle = [&](const auto& value) { title = value; };
      context.setHead(head);
      context.createElement<Panel>();
      CHECK(title == head.title());
      CHECK(documentOps.front().first == "headBegin");
      CHECK(documentOps.back().first == "headCommit");
      CHECK(std::ranges::count_if(documentOps, [](const auto& op) { return op.first == "headLink"; }) == 1);
      CHECK(throws([&] { context.setHead(makeHead(Title("late"))); }));
      CHECK(views.size() == 1);
      context.setRoot({});
      CHECK(documentOps.empty());
      declarative::setContent(context, declarative::Main());
      CHECK(documentOps.back().first == "headCommit");
      CHECK(throws([&] { context.setHead(makeHead(Title("late"))); }));
    }
    CHECK(views.empty() && documentOps.empty());
    ios_detail::StyleTree styles([](const std::string&) { return "main {color:blue;}"; },
      {}, {});
    styles.add(1, Type::Main);
    styles.setDocumentStyles(head.styles());
    CHECK(styles.resolve(1).foreground == (Color{255,0,0}));
    // Failed replacement does not erase the previous document layer.
    CHECK(throws([&] { styles.setDocumentStyles({{false,"not { broken"}}); }));
    CHECK(styles.resolve(1).foreground == (Color{255,0,0}));
    styles.reset();
    styles.add(2, Type::Main);
    CHECK(!styles.resolve(2).foreground);
  }

  void documentElements() {
    {
      Context context;
      auto& window = context.createElement<ladybyte::ui::Window>();
      auto& body = window.createElement<ladybyte::ui::Body>();
      auto& h1 = body.createElement<ladybyte::ui::H1>("Greeting");
      h1.setId("heading");
      CHECK(views.at(named("heading")).type == Type::H1);
      CHECK(throws([&] { window.createElement<ladybyte::ui::Body>(); }));
      CHECK(throws([&] { window.createElement<ladybyte::ui::Panel>(); }));
      CHECK(throws([&] { body.createElement<ladybyte::ui::Window>(); }));
      CHECK(throws([&] { body.createElement<ladybyte::ui::Body>(); }));
    }
    CHECK(views.empty());
    {
      Context context;
      DocumentElements form;
      declarative::mount<DocumentElements>(context, form);
      const int window = named("window_root"), body = named("document_body"), h1 = named("document_heading");
      CHECK(views.at(window).type == Type::Window);
      CHECK(views.at(body).type == Type::Body && views.at(body).parent == window);
      CHECK(views.at(h1).type == Type::H1 && views.at(h1).parent == body);
      CHECK(views.at(h1).strings.at("text") == "One");
      CHECK(views.at(named("document_pre")).strings.at("text") == "  line\n  two");
      CHECK(views.at(named("document_paragraph")).type == Type::P);
      CHECK(views.at(named("document_break")).type == Type::Br);
      CHECK(views.at(named("document_rule")).type == Type::Hr);
      form.title.set("Two");
      context.update();
      CHECK(named("document_heading") == h1 && views.at(h1).strings.at("text") == "Two");
    }
    CHECK(views.empty());
  }

  void richInline() {
    Context context;
    RichInlineForm form;
    declarative::mount<RichInlineForm>(context, form);
    const auto id = named("rich_paragraph");
    CHECK(views.size() == 2);
    CHECK(views.at(id).rich.has_value());
    CHECK(views.at(id).strings["text"] == "Hello world again!\nשלום marked");
    CHECK(views.at(id).richCommits == 1);
    form.word.set("friend"); context.update();
    CHECK(named("rich_paragraph") == id);
    CHECK(views.at(id).strings["text"] == "Hello friend again!\nשלום marked");
    form.plain.set(true); context.update();
    CHECK(named("rich_paragraph") == id);
    CHECK(!views.at(id).rich);
    CHECK(views.at(id).strings["text"] == "Plain replacement");
    form.plain.set(false); context.update();
    CHECK(views.at(id).rich.has_value());
  }

  void rubyInline() {
    Context context;
    RubyForm form;
    declarative::mount<RubyForm>(context, form);
    const auto id = named("ruby_paragraph");
    CHECK(views.at(id).strings["text"] == "Study 漢字!");
    CHECK(views.at(id).rich.has_value());
    auto initial = *views.at(id).rich;
    form.pronunciation.set("kan"); context.update();
    CHECK(named("ruby_paragraph") == id);
    CHECK(views.at(id).strings["text"] == "Study 漢字!");
    CHECK(views.at(id).rich.has_value() && *views.at(id).rich != initial);
    auto runs = views.at(id).rich->runs();
    CHECK(std::ranges::any_of(runs, [](const auto& run) {
      return run.ruby && run.ruby->annotation.front().text == "kan";
    }));
  }


  void inlineLinks() {
    Context context;
    InlineLinkForm form;
    declarative::mount<InlineLinkForm>(context, form);
    const auto id = named("links");
    CHECK(views.at(id).rich->links().size() == 2);
    portable_detail::handleEvent(id,10,0);
    CHECK(form.chosen.get() == "/lesson");
    form.target.set("/next"); context.update();
    CHECK(named("links") == id);
    portable_detail::handleEvent(id,10,0);
    CHECK(form.chosen.get() == "/next");
    portable_detail::handleEvent(id,10,1);
    CHECK(form.chosen.get() == "#review");
    portable_detail::handleEvent(id,10,99);
    portable_detail::handleEvent(id,10,0.5);
    CHECK(form.chosen.get() == "#review");
    views.at(id).enabled = false;
    portable_detail::handleEvent(id,10,0);
    CHECK(form.chosen.get() == "#review");
  }

  void scopedInlineStyle() {
    {
      Context context;
      ScopedForm form;
      declarative::mount<ScopedForm>(context, form);
      const auto root = named("scoped_player"), action = named("scoped_action");
      const auto nested = named("scoped_inner"), custom = named("scoped_custom");
      const auto conditional = named("scoped_conditional");
      CHECK(views.at(root).strings.at("scopeInline").contains("border-radius: 8px"));
      CHECK(views.at(root).numbers.at("boundary") == 1);
      CHECK(views.at(action).numbers.at("boundary") == 0);
      CHECK(views.at(nested).strings.at("scopeInline").contains("border-radius: 3px"));
      CHECK(views.at(custom).numbers.at("boundary") == 1);
      CHECK(views.at(named("scoped_peer")).numbers.at("boundary") == 0);
      form.alternate.set(true); context.update();
      CHECK(named("scoped_conditional") == conditional);
      CHECK(views.at(conditional).strings.at("scopeInline").contains("padding: 23px"));
      form.alternate.set(false); context.update();
      CHECK(named("scoped_conditional") == conditional);
      CHECK(views.at(conditional).numbers.at("boundary") == 0);
    }
    CHECK(views.empty());
    using namespace ladybyte::ui::ios_detail;
    StyleTree style({}, {}, {});
    style.add(1, Type::Panel); style.add(2, Type::Button);
    style.add(3, Type::Button); style.add(4, Type::Button);
    style.place(2,1); style.place(3,1);
    style.boundary(1, true); style.boundary(3, true);
    style.scopedInline(1, "/* comment */ Button { width: 120px; }");
    CHECK(style.resolve(2).width == 120);
    CHECK(!style.resolve(3).width && !style.resolve(4).width);
    CHECK(throws([&] { style.scopedInline(1, "Button { background: u/**/rl(x); }"); }));
    CHECK(style.resolve(2).width == 120);
    style.boundary(1, false);
    CHECK(!style.resolve(2).width);
  }

  void semanticLists() {
    {
      Context context;
      auto& list = context.createElement<Ol>();
      auto& first = list.createElement<Li>();
      first.createElement<Label>("First");
      CHECK(throws([&] { list.createElement<Label>("bad"); }));
      CHECK(throws([&] { first.createElement<Li>(); }));
    }
    CHECK(views.empty());
    {
      Context context;
      SemanticListForm form;
      declarative::mount<SemanticListForm>(context, form);
      auto id1 = named("1"), id2 = named("2"), parent = named("numbered");
      CHECK(views.at(parent).type == Type::Ol);
      CHECK(views.at(id1).type == Type::Li && views.at(id1).parent == parent);
      CHECK(views.at(id1).index == 0 && views.at(id2).index == 1);
      CHECK(views.at(named("actions")).type == Type::ListMenu);
      CHECK(views.at(named("terms")).type == Type::Dl);
      form.reverse.set(true); context.update();
      CHECK(named("1") == id1 && named("2") == id2);
      CHECK(views.at(id1).index == 1 && views.at(id2).index == 0);
    }
    CHECK(views.empty());
    {
      Context context;
      NestedInlineListForm form;
      declarative::mount<NestedInlineListForm>(context, form);
      auto paragraph = named("nested_inline");
      CHECK(views.at(paragraph).parent == named("inner_row"));
      CHECK(views.at(named("inner_row")).parent == named("nested_unordered"));
      CHECK(views.at(named("nested_unordered")).parent == named("outer_row"));
      CHECK(views.at(paragraph).rich && views.at(paragraph).rich->links().size() == 1);
      auto rich = views.at(paragraph).rich->runs();
      CHECK(std::ranges::any_of(rich, [](const auto& run) { return run.ruby != nullptr; }));
      portable_detail::handleEvent(paragraph,10,0);
      CHECK(form.chosen.get() == "/lesson");
      form.target.set("/next"); context.update();
      CHECK(named("nested_inline") == paragraph);
      portable_detail::handleEvent(paragraph,10,0);
      CHECK(form.chosen.get() == "/next");
    }
    CHECK(views.empty());
    ios_detail::StyleTree tree({}, {}, {});
    tree.add(1, Type::Ol); tree.add(2, Type::Li); tree.place(2,1);
    tree.inlineStyle(1, "--marker: upper-alpha;list-style-type:var(--marker)");
    CHECK(tree.resolve(2).listStyleType == ListStyle::UpperAlpha);
  }

  void semanticContainers() {
    {
      Context context;
      auto& root = context.createElement<ladybyte::ui::Main>();
      root.setId("semantic");
      auto& section = root.createElement<ladybyte::ui::Section>();
      section.setId("section");
      auto& span = section.createElement<ladybyte::ui::Span>();
      span.setId("span");
      auto& label = span.createElement<ladybyte::ui::Label>("Hello");
      label.setId("semantic_label");
      CHECK(views.at(named("semantic")).type == Type::Main);
      CHECK(views.at(named("section")).type == Type::Section);
      CHECK(views.at(named("span")).numbers.at("orientation") == int(Orientation::Horizontal));
      CHECK(views.at(named("semantic_label")).parent == named("span"));
      auto& header = root.createElement<ladybyte::ui::Header>();
      header.setId("header");
      root.moveChild(header, 0);
      CHECK(views.at(named("header")).index == 0);
    }
    CHECK(views.empty());
    {
      Context context;
      using namespace ladybyte::ui::declarative;
      setContent(context, declarative::Main(
        declarative::Header(declarative::Label("Title")).id("heading"),
        declarative::Section(declarative::Span(declarative::Label("Text")).id("inline")).id("body")
      ).id("page"));
      CHECK(views.at(named("heading")).type == Type::Header);
      CHECK(views.at(named("heading")).parent == named("page"));
      CHECK(views.at(named("inline")).parent == named("body"));
      CHECK(views.at(named("inline")).numbers.at("orientation") == int(Orientation::Horizontal));
    }
    CHECK(views.empty());
    {
      Context context;
      SemanticForm form;
      declarative::mount<SemanticForm>(context, form);
      const int root = named("semantic_lbx_root");
      const int action = named("semantic_lbx_action");
      const int sectionId = named("semantic_lbx_section");
      const int spanId = named("semantic_lbx_span");
      const auto& section = views.at(sectionId);
      CHECK(section.type == Type::Section);
      CHECK(views.at(action).parent == sectionId);
      CHECK(views.at(spanId).parent == sectionId);
      CHECK(section.parent == root);
      CHECK(views.at(root).type == Type::Main);
      CHECK(views.at(root).strings.at("scope") == "app://semantic.css");
      CHECK(views.at(root).numbers.at("boundary") == 1);
      CHECK(views.at(sectionId).numbers.at("boundary") == 0);
      CHECK(views.at(spanId).numbers.at("boundary") == 0);
      CHECK(views.at(sectionId).strings.at("classes") == "card");
      CHECK(views.at(root).strings.at("css") == "gap:8px");
      CHECK(std::ranges::any_of(views, [](const auto& pair) {
        const auto& view = pair.second;
        return view.type == Type::Label && view.strings.contains("text")
          && view.strings.at("text") == "Inline";
      }));
      form.visible.set(false);
      context.update();
      CHECK(!views.at(sectionId).visible);
      CHECK(!portable_detail::interactive(action));
      form.visible.set(true);
      context.update();
      CHECK(named("semantic_lbx_action") == action);
      CHECK(portable_detail::interactive(action));
    }
    CHECK(views.empty());
    auto html = detail::parseSelector("html");
    auto root = detail::parseSelector(":root");
    auto section = detail::parseSelector("section");
    CHECK(html.matches(Type::Main, "", {}, true));
    CHECK(!html.matches(Type::Main, "", {}, false));
    CHECK(html.matchingRank(Type::Main,"",{},true) < root.matchingRank(Type::Main,"",{},true));
    CHECK(section.matches(Type::Section, "", {}, false));
    CHECK(!section.matches(Type::Panel, "", {}, false));
    CHECK(!section.matches(Type::Div, "", {}, false));
    ios_detail::StyleTree styles([](const std::string&) {
      return "html {color:red;} :root {color:blue;} section {background-color:white;} div {background-color:black;}";
    }, {}, {"app://main.css"});
    styles.add(1, Type::Main);
    styles.add(2, Type::Section);
    styles.add(3, Type::Div);
    styles.place(2, 1);
    styles.place(3, 2);
    CHECK(styles.resolve(1).foreground == (Color{0,0,255}));
    CHECK(styles.resolve(2).foreground == (Color{0,0,255}));
    CHECK(styles.resolve(2).background == (Color{255,255,255}));
    CHECK(styles.resolve(3).background == (Color{0,0,0}));
  }

  void declarativeRoot() {
    const auto oldSerial = serial;
    {
      Context context, other;
      BasicForm form;
      declarative::mount<BasicForm>(context, form);
      const int first = named("basic_row1"), second = named("basic_row2");
      CHECK(first > oldSerial);
      CHECK(throws([&] { declarative::setContent(other, declarative::Label("No")); }));
      CHECK(throws([&] { context.createElement<Panel>(); }));
      portable_detail::handleEvent(first, 0, 0);
      context.update();
      CHECK(views.at(named("basic_count")).strings.at("text") == "1");
      form.reverse.set(true);
      context.update();
      CHECK(named("basic_row1") == first && named("basic_row2") == second);
      CHECK(views.at(second).index == 0 && views.at(first).index == 1);
      form.mode.set(2);
      context.update();
      portable_detail::handleEvent(first, 0, 0);
      context.update();
      CHECK(views.at(named("basic_count")).strings.at("text") == "3");
      form.enabled.set(false);
      context.update();
      portable_detail::handleEvent(first, 0, 0);
      context.update();
      CHECK(views.at(named("basic_count")).strings.at("text") == "3");
      form.includeFirst.set(false);
      context.update();
      CHECK(!views.contains(first) && views.contains(second));
      declarative::unmount(other);
      CHECK(!views.empty());
      declarative::unmount(context);
      CHECK(views.empty());
      declarative::mount<BasicForm>(context, form);
      context.setRoot({});
      CHECK(views.empty());
      context.createElement<Label>("Imperative again");
    }
    CHECK(views.empty());
  }

  bool checked(int id) { return views.at(id).numbers.at("checked") != 0; }

  void imperativeToggles() {
    Context context;
    auto& toolbar = context.createElement<Toolbar>();
    toolbar.setId("toolbar");
    auto& check = toolbar.createElement<CheckBox>("Remember", false);
    check.setId("check");
    auto& power = toolbar.createElement<Switch>("Power", true);
    power.setId("power");
    auto& first = toolbar.createElement<RadioButton>("First", true);
    first.setId("first");
    auto& second = toolbar.createElement<RadioButton>("Second", false);
    second.setId("second");
    auto& subgroup = toolbar.createElement<Panel>();
    auto& independent = subgroup.createElement<RadioButton>("Independent", true);
    independent.setId("independent");
    const int tid = named("toolbar"), cid = named("check"), pid = named("power");
    const int fid = named("first"), sid = named("second"), iid = named("independent");
    CHECK(views.at(tid).type == Type::Toolbar);
    CHECK(views.at(tid).numbers.at("orientation") == int(Orientation::Horizontal));
    CHECK(views.at(tid).numbers.at("spacing") == toolbarSpacing);
    CHECK(views.at(cid).parent == tid && views.at(pid).parent == tid);
    CHECK(!checked(cid) && checked(pid) && checked(fid) && !checked(sid) && checked(iid));

    int checkEvents = 0, powerEvents = 0, radioEvents = 0, peerEvents = 0;
    auto cc = check.events.subscribe<CheckedChanged>([&](const auto& e) {
      CHECK(e.checked == check.checked()); ++checkEvents;
    });
    auto pc = power.events.subscribe<CheckedChanged>([&](const auto& e) {
      CHECK(e.checked == power.checked()); ++powerEvents;
    });
    auto sc = second.events.subscribe<CheckedChanged>([&](const auto& e) {
      CHECK(e.checked); ++radioEvents;
    });
    auto fc = first.events.subscribe<CheckedChanged>([&](const auto&) { ++peerEvents; });
    check.setChecked(true);
    power.setChecked(false);
    CHECK(checked(cid) && !checked(pid) && checkEvents == 0 && powerEvents == 0);
    check.setIndeterminate(true);
    CHECK(check.indeterminate()&&checked(cid)&&views.at(cid).numbers.at("indeterminate")==1);
    CHECK(checkEvents==0);

    portable_detail::handleEvent(cid, 0, 0);
    portable_detail::handleEvent(pid, 0, 0);
    CHECK(!checked(cid) && checked(pid) && checkEvents == 1 && powerEvents == 1);
    CHECK(!check.indeterminate()&&views.at(cid).numbers.at("indeterminate")==0);

    portable_detail::handleEvent(sid, 0, 0);
    CHECK(!checked(fid) && checked(sid) && checked(iid));
    CHECK(radioEvents == 1 && peerEvents == 0);
    portable_detail::handleEvent(sid, 0, 0);
    CHECK(radioEvents == 1);
    toolbar.setEnabled(false);
    portable_detail::handleEvent(cid, 0, 0);
    portable_detail::handleEvent(pid, 0, 0);
    CHECK(checkEvents == 1 && powerEvents == 1);
    toolbar.setEnabled(true);
    power.setVisible(false);
    portable_detail::handleEvent(pid, 0, 0);
    CHECK(powerEvents == 1);
    power.setVisible(true);
    toolbar.moveChild(second, 0);
    CHECK(named("second") == sid && views.at(sid).index == 0 && checked(sid));
    first.setGroup("other");
    first.setChecked(true);
    CHECK(checked(fid) && checked(sid));
    first.setGroup("");
    CHECK(checked(fid) && !checked(sid) && checked(iid));
    auto moved = toolbar.remove(first);
    subgroup.add(std::move(moved));
    CHECK(first.checked() && !independent.checked() && !checked(iid));
    CHECK(peerEvents == 0 && radioEvents == 1);
    portable_detail::handleEvent(fid, 0, 0); // stale projection after transfer
    CHECK(peerEvents == 0);
  }

  void declarativeToggles() {
    Context context;
    ToggleForm form;
    using namespace ladybyte::ui::declarative;
    setContent(context, declarative::Toolbar(Component<ToggleForm>(form)).id("toggle_toolbar"));
    const int bar = named("toggle_toolbar"), root = named("toggle_root");
    CHECK(views.at(bar).type == Type::Toolbar && views.at(root).parent == bar);
    const int check = named("toggle_check"), power = named("toggle_power");
    const int first = named("toggle_radio1"), second = named("toggle_radio2"), other = named("other_radio");
    CHECK(!checked(check) && checked(power) && checked(first) && !checked(second) && checked(other));
    auto activate = [&](int id) { portable_detail::handleEvent(id, 0, 0); context.update(); };
    activate(check);
    CHECK(form.check.get() && checked(check) && form.changes.get() == 1);
    form.check.set(false);
    context.update();
    CHECK(!checked(check) && form.changes.get() == 1);
    form.enabled.set(false);
    context.update();
    activate(check);
    CHECK(!checked(check) && form.changes.get() == 1);
    activate(power);
    CHECK(!form.power.get() && !checked(power) && form.changes.get() == 2);
    activate(second);
    CHECK(form.selected.get() == 2 && !checked(first) && checked(second) && checked(other));
    CHECK(form.radioChanges.get() == 1);
    activate(second);
    CHECK(form.radioChanges.get() == 1);
    form.reverse.set(true);
    context.update();
    CHECK(named("toggle_radio1") == first && named("toggle_radio2") == second);
    CHECK(views.at(second).index == 0 && checked(second));
    form.includeFirst.set(false);
    context.update();
    CHECK(!views.contains(first) && checked(second) && checked(other));
    activate(first);
    CHECK(form.radioChanges.get() == 1);
  }

  void imperativeText() {
    Context context;
    auto& root = context.createElement<Panel>();
    auto& field = root.createElement<TextInput>();
    field.setId("field");
    field.setPlaceholder("Username");
    field.setValue("A\r\nB");
    field.setMaxLength(3);
    field.setValidator([](std::string_view value) { return !value.contains('!'); });
    const auto id = named("field");
    CHECK(field.value() == "AB" && views.at(id).committed == "AB");
    CHECK(views.at(id).strings.at("placeholder") == "Username");
    int changes = 0, submits = 0;
    auto changed = field.events.subscribe<TextChanged>([&](const auto& event) {
      CHECK(event.value == field.value()); ++changes;
    });
    auto submitted = field.events.subscribe<Submitted>([&](const auto& event) {
      CHECK(event.value == field.value()); ++submits;
    });
    auto edit = [&](std::string value) {
      views.at(id).editorText = std::move(value);
      portable_detail::handleEvent(id, 4, 0);
    };
    edit("ABC");
    CHECK(field.value() == "ABC" && views.at(id).committed == "ABC" && changes == 1);
    edit("ABCD");
    CHECK(views.at(id).editorText == "ABC" && changes == 1);
    edit("A!");
    CHECK(views.at(id).editorText == "ABC" && changes == 1);
    edit(std::string("A\0B", 3));
    CHECK(views.at(id).editorText == "ABC" && changes == 1);
    field.setValue("programmatic");
    CHECK(field.value() == "programmatic" && changes == 1);
    field.select(1, 200);
    CHECK(views.at(id).strings.at("selection") == "1");
    CHECK(views.at(id).numbers.at("selection") == field.value().size());
    field.setPassword(true);
    CHECK(views.at(id).numbers.at("password") == 1);
    // Retained layout reconfiguration must not overwrite marked IME text.
    views.at(id).composing = true;
    views.at(id).editorText = "preedit";
    field.setBox(Box{});
    CHECK(views.at(id).editorText == "preedit" && changes == 1);
    field.setReadOnly(true);
    CHECK(views.at(id).editorText == "programmatic" && !views.at(id).composing);
    edit("ok");
    CHECK(field.value() == "programmatic" && views.at(id).editorText == "programmatic" && changes == 1);
    field.setReadOnly(false);
    portable_detail::handleEvent(id, 5, 0);
    CHECK(submits == 1);
    root.setEnabled(false);
    portable_detail::handleEvent(id, 5, 0);
    CHECK(submits == 1);
    root.setEnabled(true);
    auto& area = root.createElement<TextArea>();
    area.setId("area");
    area.setWrap(true);
    area.setAcceptEnter(false);
    area.setAcceptTab(true);
    area.setValue("Line\r\nNext\rLast");
    const auto aid = named("area");
    CHECK(area.value() == "Line\nNext\nLast");
    CHECK(views.at(aid).numbers.at("wrap") == 1 && views.at(aid).numbers.at("acceptTab") == 1
      && views.at(aid).numbers.at("acceptEnter") == 0);
    CHECK(throws([&] { area.setPassword(true); }));
    views.at(aid).editorText = "New\r\nLine";
    portable_detail::handleEvent(aid, 4, 0);
    CHECK(area.value() == "New\nLine" && views.at(aid).committed == "New\nLine");
  }

  void declarativeText() {
    Context context;
    TextForm form;
    declarative::mount<TextForm>(context, form);
    const int field = named("username"), notes = named("notes");
    CHECK(views.at(field).editorText.empty());
    CHECK(views.at(notes).editorText == "Line" && views.at(notes).numbers.at("wrap") == 1);
    auto edit = [&](int id, std::string value) {
      views.at(id).editorText = std::move(value);
      portable_detail::handleEvent(id, 4, 0);
      context.update();
    };
    edit(field, "Ada");
    CHECK(form.username.get() == "Ada" && form.edits.get() == 1);
    CHECK(views.at(named("value")).strings.at("text") == "Ada");
    edit(field, "Ada!");
    CHECK(form.username.get() == "Ada" && form.edits.get() == 1 && views.at(field).editorText == "Ada");
    form.username.set("Jo");
    context.update();
    CHECK(named("username") == field && views.at(field).editorText == "Jo" && form.edits.get() == 1);
    form.readOnly.set(true);
    context.update();
    edit(field, "No");
    CHECK(form.username.get() == "Jo" && views.at(field).editorText == "Jo" && form.edits.get() == 1);
    form.readOnly.set(false);
    context.update();
    edit(notes, "Line\nTwo");
    CHECK(form.notes.get() == "Line\nTwo");
    portable_detail::handleEvent(field, 5, 0);
    context.update();
    CHECK(form.submissions.get() == 1);
    form.includeField.set(false);
    context.update();
    CHECK(!views.contains(field));
    portable_detail::handleEvent(field, 5, 0);
    CHECK(form.submissions.get() == 1);
  }

  void typedEditorsAndPickers() {
    {
      Context context;
      auto& root = context.createElement<Panel>();
      auto& input = root.createElement<TextInput>();
      input.setId("date-entry");
      input.setRequired(true);
      input.setInputKind(InputKind::Date);
      CHECK(!input.checkValidity());
      CHECK(throws([&]{input.setValue("2023-02-29");}));
      input.setValue("2024-02-29");
      CHECK(input.checkValidity());
      CHECK(views.at(named("date-entry")).strings.at("inputKind") == "date");
      auto& date = root.createElement<DatePicker>();
      date.setId("calendar");
      int changes = 0;
      auto dateListener = date.events.subscribe<DateChanged>([&](const DateChanged&){++changes;});
      auto handle = named("calendar");
      CHECK(views.at(handle).numbers.at("pickerValue") == 19700101);
      portable_detail::handleEvent(handle,12,20240229);
      CHECK(date.value() == (std::chrono::year{2024}/2/29) && changes == 1);
      portable_detail::handleEvent(handle,12,20230229);
      CHECK(views.at(handle).numbers.at("pickerValue") == 20240229 && changes == 1);
      date.setValue(std::chrono::year{2025}/5/3);
      CHECK(changes == 1);
      auto& color = root.createElement<ColorPicker>();
      color.setId("swatch");
      auto colorListener = color.events.subscribe<ColorChanged>([&](const ColorChanged&){++changes;});
      auto rgb = Color{12,34,56,255};
      auto code = detail::colorNumber(rgb);
      portable_detail::handleEvent(named("swatch"),13,code);
      CHECK(color.value() == rgb && changes == 2);
      root.setEnabled(false);
      portable_detail::handleEvent(named("swatch"),13,255);
      CHECK(color.value() == rgb && changes == 2);
    }
    {
      Context context;
      declarative::mount<TypedInputForm>(context);
      CHECK(views.at(named("email")).strings.at("inputKind") == "email");
      CHECK(views.at(named("email")).numbers.at("required") == 1);
      CHECK(views.at(named("calendar")).numbers.at("pickerValue") == 20250503);
      CHECK(views.at(named("swatch")).numbers.at("pickerValue") == detail::colorNumber({12,34,56,255}));
    }
  }

  void numericProjection() {
    using namespace ladybyte::ui::ios_detail;
    const Range range{-10,90,5};
    CHECK(fraction(range, -10) == 0 && fraction(range, 90) == 1 && fraction(range, 40) == 0.5);
    CHECK(fraction(range, -100) == 0 && fraction(range, 200) == 1);
    CHECK(sliderValue(range, 0) == -10 && sliderValue(range, 1) == 90);
    CHECK(sliderValue(range, 0.274) == 15 && sliderValue(range, 0.276) == 20);
    CHECK(sliderValue(Range{0,10,3}, 1) == 9);
    CHECK(sliderValue(Range{0,0.3,0.1}, 1) == 0.3);
    CHECK(sliderValue(Range{0,1,2}, 1) == 0);
    CHECK(sliderValue(Range{-1e200,1e200,5e199}, 0.75) == 5e199);
    CHECK(!sliderValue(Range{1,1,1}, 0.5) && !sliderValue(range, std::numeric_limits<double>::quiet_NaN()));
    CHECK(!sliderValue(Range{0,1,std::numeric_limits<double>::denorm_min()}, 0.5));
    SliderGesture drag;
    const auto first = drag.event(range, -10, 0.25f, false);
    CHECK(first && first->code == 1 && first->value == 15);
    CHECK(!drag.event(range, 15, 0.26f, false));
    const auto moved = drag.event(range, 15, 0.5f, false);
    CHECK(moved && moved->code == 1 && moved->value == 40);
    const auto commit = drag.event(range, 40, 0.5f, true);
    CHECK(commit && commit->code == 3 && commit->value == 40);
    CHECK(!drag.event(range, 40, 0.5f, true));
    const auto discrete = drag.event(range, 40, 0.75f, true);
    CHECK(discrete && discrete->code == 2 && discrete->value == 65);
    const auto pending = drag.event(range, 65, 0.9f, false);
    CHECK(pending && pending->code == 1);
    drag.reset();
    CHECK(!drag.event(range, pending->value, 0.9f, true));
    CHECK(parseDecimal("3.3") == 3.3 && parseDecimal("-.5") == -0.5);
    CHECK(parseDecimal("1.") == 1.0 && parseDecimal("-0.0") == 0.0);
    for (auto invalid : {"", "-", ".", "-.", "3e2", "+2", " 1", "1 ", "2,5", "1..2", "nan", "inf"})
      CHECK(!parseDecimal(invalid));
    CHECK(!parseDecimal(std::string(400, '9')));
    CHECK(!parseDecimal("0." + std::string(400, '0') + "1"));
    CHECK(displayNumber(3.3) == "3.3");
  }

  void imperativeRanges() {
    Context context;
    auto& toolbar = context.createElement<Toolbar>();
    auto& slider = toolbar.createElement<Slider>();
    slider.setId("slider");
    slider.setRange(-10,90,5);
    auto& progress = toolbar.createElement<ProgressBar>();
    progress.setId("progress");
    progress.setRange(slider.range());
    auto& spin = toolbar.createElement<SpinBox>();
    spin.setId("spin");
    spin.setRange(-10,10,0.5);
    auto& sep = toolbar.createElement<Separator>(Orientation::Vertical);
    sep.setId("separator");
    const auto sid = named("slider"), pid = named("progress"), spid = named("spin"), sepId = named("separator");
    CHECK(views.at(sid).numbers.at("min") == -10 && views.at(sid).numbers.at("max") == 90);
    CHECK(views.at(pid).numbers.at("max") == 100);
    progress.setValue(-10);
    CHECK(views.at(pid).numbers.at("value") == 0);
    CHECK(!progress.indeterminate()&&views.at(pid).numbers.at("indeterminate")==0);
    progress.setIndeterminate(true);progress.setValue(30);
    CHECK(progress.indeterminate()&&views.at(pid).numbers.at("indeterminate")==1);
    CHECK(views.at(pid).numbers.at("value")==40);
    progress.setRange(-20,80);
    CHECK(views.at(pid).numbers.at("value")==50&&views.at(pid).numbers.at("indeterminate")==1);
    progress.setRange(-10,90);progress.setIndeterminate(false);
    CHECK(progress.value()==30&&views.at(pid).numbers.at("indeterminate")==0);
    progress.setValue(-10);
    CHECK(views.at(pid).numbers.at("value")==0);
    CHECK(views.at(sepId).numbers.at("separatorAxis") == int(Orientation::Vertical));
    sep.setOrientation(Orientation::Horizontal);
    CHECK(views.at(sepId).numbers.at("separatorAxis") == int(Orientation::Horizontal));
    int sliderEvents = 0, spinEvents = 0;
    auto change = slider.events.subscribe<ValueChanged>([&](const auto& e) {
      ++sliderEvents;
      progress.setValue(e.value);
    });
    auto spinChange = spin.events.subscribe<ValueChanged>([&](const auto&) { ++spinEvents; });
    slider.setValue(92);
    CHECK(slider.value() == 90 && sliderEvents == 0);
    CHECK(throws([&] { slider.setRange(2,2); }));
    portable_detail::handleEvent(sid, 1, 25);
    portable_detail::handleEvent(sid, 3, 25);
    CHECK(slider.value() == 25 && sliderEvents == 1 && views.at(pid).numbers.at("value") == 35);
    portable_detail::handleEvent(sid, 2, 28); // off-grid user input is rejected
    CHECK(slider.value() == 25 && sliderEvents == 1);
    spin.setValue(2.5);
    CHECK(spinEvents == 0);
    portable_detail::handleEvent(spid, 8, 0);
    portable_detail::handleEvent(spid, 9, 2);
    portable_detail::handleEvent(spid, 7, std::numeric_limits<double>::infinity());
    CHECK(spin.value() == 2.5 && spinEvents == 0);
    portable_detail::handleEvent(spid, 7, 3.3);
    CHECK(spin.value() == 3.3 && spinEvents == 1);
    portable_detail::handleEvent(spid, 8, 1);
    CHECK(spin.value() == 3.8 && spinEvents == 2);
    portable_detail::handleEvent(spid, 9, -1);
    CHECK(spin.value() == -10 && spinEvents == 3);
    portable_detail::handleEvent(spid, 8, -1);
    CHECK(spinEvents == 3);
    portable_detail::handleEvent(spid, 7, 100);
    CHECK(spin.value() == 10 && spinEvents == 4);
    toolbar.setEnabled(false);
    portable_detail::handleEvent(spid, 8, -1);
    portable_detail::handleEvent(sid, 2, 30);
    CHECK(spinEvents == 4 && sliderEvents == 1);
    toolbar.setEnabled(true);
    spin.setRange(-1,1,0.25);
    CHECK(spin.value() == 1 && spinEvents == 4);
    portable_detail::handleEvent(spid, 8, 1);
    CHECK(spin.value() == 1 && spinEvents == 4);
    portable_detail::handleEvent(spid, 8, -1);
    CHECK(spin.value() == 0.75 && spinEvents == 5);
  }

  void declarativeRanges() {
    Context context;
    RangeForm form;
    declarative::mount<RangeForm>(context, form);
    const int slider = named("range_level"), progress = named("range_progress"), spin = named("range_spin");
    CHECK(views.at(slider).numbers.at("value") == 35 && views.at(progress).numbers.at("value") == 25);
    CHECK(views.at(named("range_zero")).numbers.at("value") == 0);
    CHECK(views.at(named("range_min")).numbers.at("value") == 0);
    auto activate = [&](int id, int event, double value) {
      portable_detail::handleEvent(id, event, value);
      context.update();
    };
    activate(slider, 1, 40);
    activate(slider, 3, 40);
    CHECK(form.level.get() == 40 && form.edits.get() == 1 && views.at(progress).numbers.at("value") == 30);
    form.level.set(65);
    context.update();
    CHECK(named("range_level") == slider && views.at(slider).numbers.at("value") == 65 && form.edits.get() == 1);
    activate(spin, 7, 3.3);
    activate(spin, 8, 1);
    CHECK(form.quantity.get() == 3.8 && form.spinEdits.get() == 2);
    form.spinEnabled.set(false);
    form.enabled.set(false);
    context.update();
    activate(spin, 8, -1);
    activate(slider, 2, 70);
    CHECK(form.spinEdits.get() == 2 && form.edits.get() == 1);
    form.includeSlider.set(false);
    context.update();
    CHECK(!views.contains(slider));
    activate(slider, 2, 70);
    CHECK(form.edits.get() == 1);
    declarative::unmount(context);
    using namespace ladybyte::ui::declarative;
    int input = 0, commits = 0;
    setContent(context, declarative::Slider().id("live").range({0, 100, 5})
      .onInput([&](const ValueChanged&) { ++input; })
      .onChange([&](const ValueChanged&) { ++commits; }));
    const int live = named("live");
    activate(live, 1, 20);
    activate(live, 1, 25);
    activate(live, 3, 25);
    CHECK(input == 2 && commits == 1);
  }

  void pickerProjection() {
    using namespace ladybyte::ui::ios_detail;
    const PickerRect area{10, 20, 320, 600};
    auto placement = pickerPlacement(area, {20, 100, 100, 44}, 20000, 44);
    CHECK(placement && placement->x == 20 && placement->y == 144
      && placement->width == 160 && placement->height == 8 * 44);
    auto above = pickerPlacement(area, {290, 570, 40, 44}, 20000, 44);
    CHECK(above && above->x == 170 && above->y == 570 - 8 * 44 && above->height == 8 * 44);
    auto small = pickerPlacement({0, 0, 200, 200}, {20, 70, 180, 44}, 200, 44);
    CHECK(small && small->height == 44 && small->y == 114);
    CHECK(!pickerPlacement({0,0,200,100}, {20,30,100,44}, 10, 44));
    CHECK(!pickerPlacement(area, {20,700,100,44}, 10, 44));
    CHECK(!pickerPlacement(area, {20,100,100,44}, 0, 44));
    CHECK(!pickerPlacement(area, {20,100,100,44}, 10, 0));
    auto twice = pickerPlacement(area, {20,100,100,44}, 2, 44);
    CHECK(twice && twice->height == 88);

    PickerProjection projection;
    projection.begin();
    for (int i = 0; i < 25000; ++i) projection.append("Item " + std::to_string(i));
    projection.commit(24999);
    CHECK(projection.count() == 25000 && projection.label(24999) == "Item 24999");
    CHECK(projection.initialHighlight() == 24999);
    CHECK(projection.advance(24999, 1) == 24999 && projection.advance(0, -1) == 0);
    projection.select(17);
    projection.begin();
    projection.append("音楽 🎵");
    CHECK(projection.count() == 25000 && projection.selected() == 17);
    projection.commit(-1);
    CHECK(projection.count() == 1 && projection.label(0) == "音楽 🎵");
    CHECK(projection.selected() == -1 && projection.initialHighlight() == 0);
    CHECK(throws([&] { projection.select(1); }));
    projection.begin();
    projection.commit(-1);
    CHECK(projection.count() == 0 && projection.initialHighlight() == -1);
  }

  void imperativeSelection() {
    Context context;
    auto& toolbar = context.createElement<Toolbar>();
    auto& combo = toolbar.createElement<ComboBox>();
    auto& below = toolbar.createElement<Label>("Unchanged");
    combo.setId("combo");
    below.setId("below");
    combo.setItems({"Mic", "音楽 🎵", "<img src=x>"});
    auto& other = toolbar.createElement<Select>();
    other.setId("other");
    other.setItems({"Mono", "Stereo"});
    const auto cid = named("combo"), bid = named("below"), oid = named("other");
    CHECK(!combo.isOpen() && combo.selectedIndex() == -1 && views.at(cid).picker.count() == 3);
    int changes = 0;
    auto connection = combo.events.subscribe<SelectionChanged>([&](const SelectionChanged& event) {
      CHECK(!combo.isOpen() && combo.selectedIndex() == event.index);
      ++changes;
    });
    combo.setSelectedIndex(1);
    CHECK(changes == 0 && views.at(cid).picker.selected() == 1);
    views.at(cid).popup = true;
    CHECK(combo.isOpen() && views.at(bid).index == 1);
    auto commits = views.at(cid).optionCommits;
    combo.setBox(Box{});
    CHECK(combo.isOpen() && views.at(cid).optionCommits == commits);
    views.at(cid).popup = false; // Native overlay closes before selection event.
    portable_detail::handleEvent(cid, 6, 2);
    CHECK(combo.selectedIndex() == 2 && changes == 1 && views.at(oid).picker.selected() == -1);
    portable_detail::handleEvent(cid, 6, 2);
    portable_detail::handleEvent(cid, 6, 2.5);
    portable_detail::handleEvent(cid, 6, 3);
    CHECK(changes == 1);
    views.at(cid).popup = true;
    combo.setItems({"Replacement", "Next"});
    CHECK(!combo.isOpen() && combo.selectedIndex() == -1 && changes == 1);
    CHECK(views.at(bid).index == 1 && views.at(cid).picker.count() == 2);
    CHECK(throws([&] { combo.setSelectedIndex(2); }));
    CHECK(throws([&] { combo.setItems({std::string("Invalid\0label", 13)}); }));
    CHECK(combo.items().size() == 2);
    views.at(cid).popup = true;
    toolbar.setEnabled(false);
    CHECK(!combo.isOpen());
    portable_detail::handleEvent(cid, 6, 0);
    CHECK(changes == 1);
    toolbar.setEnabled(true);
    views.at(cid).popup = true;
    combo.setVisible(false);
    CHECK(!combo.isOpen());
    combo.setVisible(true);
    combo.setEnabled(false);
    portable_detail::handleEvent(cid, 6, 0);
    CHECK(changes == 1);
    std::vector<std::string> many;
    for (int i = 0; i < 25000; ++i) many.push_back("Row " + std::to_string(i));
    other.setItems(std::move(many));
    other.setSelectedIndex(24999);
    CHECK(views.at(oid).picker.count() == 25000 && views.at(oid).picker.label(24999) == "Row 24999");
    auto largeCommits = views.at(oid).optionCommits;
    views.at(oid).popup = true;
    other.setBox(Box{});
    CHECK(other.isOpen() && views.at(oid).optionCommits == largeCommits);
    toolbar.remove(combo);
    CHECK(!views.contains(cid));
    portable_detail::handleEvent(cid, 6, 0);
    CHECK(changes == 1);
  }

  void structuredOptions() {
    Context context;
    auto& p = context.createElement<Panel>();
    auto& choice = p.createElement<Select>();
    choice.setId("structured");
    choice.setOptions({Option("One").value("v1"), Optgroup({Option("No")}).label("Disabled").disabled(),
                       Optgroup({Option("Yes").value("v3")}).label("Enabled")});
    auto id = named("structured");
    CHECK(views.at(id).picker.rowCount() == 5 && views.at(id).picker.count() == 3);
    CHECK(views.at(id).picker.row(1).disabled && views.at(id).picker.row(2).disabled);
    CHECK(views.at(id).picker.advance(0,1) == 2);
    portable_detail::handleEvent(id, 6, 1);
    CHECK(choice.selectedIndex() == -1);
    portable_detail::handleEvent(id, 6, 2);
    CHECK(choice.selectedValue() == "v3");
    auto& input = p.createElement<TextInput>();
    input.setId("suggestions");
    input.setSuggestions(Datalist({Option("One").value("one"), Option("No").disabled(), Option("Long").value("long")}));
    input.setValue("free");
    input.setMaxLength(3);
    auto inputId = named("suggestions");
    int changes = 0;
    auto conn = input.events.subscribe<TextChanged>([&](const auto&) { ++changes; });
    portable_detail::handleEvent(inputId, 11, 1);
    portable_detail::handleEvent(inputId, 11, 2);
    CHECK(input.value() == "free" && changes == 0);
    portable_detail::handleEvent(inputId, 11, 0);
    CHECK(input.value() == "one" && changes == 1);
    input.setPassword(true);
    input.setValue("free");
    portable_detail::handleEvent(inputId, 11, 0);
    CHECK(input.value() == "free" && changes == 1);
  }

  void declarativeSelection() {
    Context context;
    SelectionForm form;
    declarative::mount<SelectionForm>(context, form);
    const int combo = named("selection_combo"), other = named("selection_other"), below = named("selection_below");
    CHECK(views.at(combo).picker.selected() == 1 && views.at(other).picker.selected() == -1);
    const int belowIndex = views.at(below).index, count = views.at(combo).optionCommits;
    views.at(combo).popup = true;
    form.wide.set(true);
    context.update();
    CHECK(named("selection_combo") == combo && views.at(combo).popup && views.at(combo).optionCommits == count);
    CHECK(views.at(below).index == belowIndex);
    views.at(combo).popup = false;
    portable_detail::handleEvent(combo, 6, 2);
    context.update();
    CHECK(form.selected.get() == 2 && form.changes.get() == 1 && views.at(combo).picker.selected() == 2);
    form.reduced.set(true);
    context.update();
    CHECK(views.at(combo).picker.count() == 1 && views.at(combo).picker.selected() == -1);
    CHECK(form.changes.get() == 1);
    form.selected.set(0);
    context.update();
    CHECK(views.at(combo).picker.selected() == 0 && form.changes.get() == 1);
    form.enabled.set(false);
    context.update();
    portable_detail::handleEvent(combo, 6, 0);
    CHECK(form.changes.get() == 1);
    portable_detail::handleEvent(other, 6, 1);
    context.update();
    CHECK(form.selectedOther.get() == 1 && views.at(other).picker.selected() == 1);
  }

  void cssFontMeasurementFallbacks() {
    ladybyte::text::FontMetrics measured;
    measured.xHeight=8;measured.capHeight=13;measured.zeroAdvance=7;
    measured.ideographicAdvance=15;measured.ascent=16;
    CHECK(detail::cssFontMetrics(measured,20.f)==(detail::FontMetricReferences{8,13,7,15}));
    measured.xHeight.reset();measured.capHeight.reset();
    measured.zeroAdvance.reset();measured.ideographicAdvance.reset();
    CHECK(detail::cssFontMetrics(measured,20.f)==(detail::FontMetricReferences{10,16,10,20}));
    measured.zeroAdvance=0;measured.ideographicAdvance=0;
    CHECK(detail::cssFontMetrics(measured,20.f)==(detail::FontMetricReferences{10,16,0,0}));
    // A missing font reference cannot become a guessed cap-height or em.
    CHECK(detail::cssFontMetrics({},std::nullopt)==detail::FontMetricReferences{});
    CHECK(!detail::cssFontMetrics({},20.f).cap);
  }

  void cssMathKnownReferences() {
    ios_detail::StyleTree style([](const std::string&) {
      return R"css(:root {font-size:16px;line-height:1.5}
        Panel#math {font-size:calc(100% + 4px);line-height:calc(1.5 * 2);
          width:clamp(100px, 50vw, 280px);padding:calc(1em + 2px) min(10px,1rem);
          margin-inline:calc(2px + 3px) max(6px,4px);height:calc(50% * 2)}
        Panel#math::before {content:"";width:calc(1lh + 2px);height:min(2rem,30px)}
      )css";
    },{},{ "app://math.css" });
    style.add(1,Type::Panel,16);style.add(2,Type::Panel,16);style.place(2,1);style.identity(2,"math");
    style.viewport({600,400});
    auto card=style.resolve(2);
    CHECK(card.fontSize==20);
    CHECK(card.lineHeight==(ladybyte::text::LineHeight{ladybyte::text::LineHeight::Kind::Factor,3}));
    CHECK(card.width==280);CHECK(card.percentages.height==1);
    CHECK(card.resolvedPadding().top==22&&card.resolvedPadding().left==10);
    CHECK(card.generatedText[0].limits.min==(Size{62,30}));
    style.viewport({400,400});CHECK(style.resolve(2).width==200);
    style.inlineStyle(2,"width:calc(50% + 2px)");CHECK(style.resolve(2).resolvedConstraints({}, {400.f,200.f}).min.width==202);
    style.inlineStyle(2,"width:calc(1px - 30px)");CHECK(style.resolve(2).width==0);
  }

  void cssMixedLengthDimensions() {
    ios_detail::StyleTree style([](const std::string&) {
      return R"css(:root {font-size:20px}
        @layer base,theme;
        @layer base {Panel#mixed {inline-size:clamp(80px,calc(50% + 1em),200px);block-size:calc(50% - 10px)}}
        @layer theme {Panel#mixed {width:40px;width:revert-layer}}
        Panel#mixed::before {content:"";width:calc(100% - 24px);height:calc(25% + 2px)}
      )css";
    },{},{ "app://mixed.css" });
    style.add(1,Type::Panel,16);style.add(2,Type::Panel,16);style.place(2,1);style.identity(2,"mixed");
    auto card=style.resolve(2);
    CHECK(card.percentages.widthMath&&card.percentages.heightMath&&!card.width);
    CHECK(card.resolvedConstraints({}, {360.f,200.f}).min==(Size{200,90}));
    CHECK(card.resolvedConstraints({}, {260.f,200.f}).min==(Size{150,90}));
    CHECK(card.resolvedConstraints({}, {260.f,{}}).max.height==unbounded);
    CHECK(card.generatedText[0].resolvedLimits({150.f,90.f}).min==(Size{126,24.5f}));
    style.inlineStyle(1,"font-size:24px");
    card=style.resolve(2);CHECK(card.resolvedConstraints({}, {260.f,200.f}).min.width==154);
    style.inlineStyle(2,"width:10px;min-width:calc(25% + 15px);max-width:calc(50% - 10px);height:100px;max-height:calc(50% - 10px)");
    CHECK(style.resolve(2).resolvedConstraints({}, {260.f,200.f}).min==(Size{80,90}));
    style.inlineStyle(2,"width:42px;height:20px");card=style.resolve(2);
    CHECK(!card.percentages.any()&&card.resolvedConstraints({}, {260.f,200.f}).min==(Size{42,20}));
    style.inlineStyle(2,"width:var(--missing);height:20px");CHECK(!style.resolve(2).percentages.widthMath);
  }

  void cssAdvancedFiniteMath() {
    ios_detail::StyleTree style([](const std::string&) {
      return R"css(:root{font-size:20px}
        #card{width:round(up,calc(50% + 10px),20px);height:hypot(60px,80px);padding:mod(calc(10% + 3px),10px);
          border-radius:abs(calc(20% - 25px));line-height:round(1.7)}
      )css";
    },{},{ "app://math-advanced.css" });
    style.add(1,Type::Panel,16);style.add(2,Type::Panel,16);style.place(2,1);style.identity(2,"card");
    auto card=style.resolve(2);
    CHECK(card.resolvedConstraints({}, {420.f,300.f}).min==(Size{220,100}));
    CHECK(card.resolvedConstraints({}, {460.f,300.f}).min==(Size{240,100}));
    CHECK(card.resolvedPadding({}, {420.f,300.f}).left==5);
    CHECK(card.resolvedPadding({}, {460.f,300.f}).left==9);
    CHECK(card.lineHeight==(ladybyte::text::LineHeight{ladybyte::text::LineHeight::Kind::Factor,2}));
    CHECK(detail::resolveCornerRadii(card.frame,{220,100})[0]==(detail::CornerRadius{19,5}));
    style.inlineStyle(2,"width:calc(20px * (1 + sign(50% - 200px)));padding:0px");
    card=style.resolve(2);CHECK(card.resolvedConstraints({}, {380.f,300.f}).min.width==0);
    CHECK(card.resolvedConstraints({}, {460.f,300.f}).min.width==40);
    CHECK(throws([&]{style.inlineStyle(2,"width:sign(50% - 2px)");}));
  }

  void cssExponentialMath() {
    ios_detail::StyleTree style([](const std::string&) {
      return R"css(:root{font-size:16px}
        #card{width:calc(40px * pow(2,sign(50% - 200px)));height:calc(25px * sqrt(16));
          line-height:log(8,2);padding:calc(1px * exp(log(4)));font-size:calc(1rem * pow(2,1))}
      )css";
    },{},{ "app://math-exponential.css" });
    style.add(1,Type::Panel,16);style.add(2,Type::Panel,16);style.place(2,1);style.identity(2,"card");
    auto card=style.resolve(2);
    CHECK(card.resolvedConstraints({}, {380.f,300.f}).min==(Size{20,100}));
    CHECK(card.resolvedConstraints({}, {400.f,300.f}).min==(Size{40,100}));
    CHECK(card.resolvedConstraints({}, {460.f,300.f}).min==(Size{80,100}));
    CHECK(card.resolvedPadding().top==4);
    CHECK(card.lineHeight==(ladybyte::text::LineHeight{ladybyte::text::LineHeight::Kind::Factor,3}));
    style.inlineStyle(2,"width:calc(10px * round(pi))");CHECK(style.resolve(2).width==30);
    CHECK(throws([&]{style.inlineStyle(2,"width:pow(2,sign(50% - 100px))");}));
  }

  void cssTrigonometricMath() {
    ios_detail::StyleTree style([](const std::string&) {
      return R"css(:root{font-size:16px}
        #card{width:calc(100px * cos(atan2(50% - 100px,100px)));height:calc(80px * sin(.25turn));
          line-height:calc(1 + sin(90deg));padding:calc(8px * tan(45deg));font-size:calc(2rem * sin(100grad))}
      )css";
    },{},{ "app://math-trig.css" });
    style.add(1,Type::Panel,16);style.add(2,Type::Panel,16);style.place(2,1);style.identity(2,"card");
    auto card=style.resolve(2);
    CHECK(card.resolvedConstraints({}, {200.f,300.f}).min==(Size{100,80}));
    CHECK(std::abs(card.resolvedConstraints({}, {400.f,300.f}).min.width-70.710678f)<.01f);
    CHECK(card.resolvedPadding().top==8&&card.fontSize==32);
    CHECK(card.lineHeight==(ladybyte::text::LineHeight{ladybyte::text::LineHeight::Kind::Factor,2}));
    CHECK(throws([&]{style.inlineStyle(2,"width:atan2(50%,100px)");}));
    CHECK(throws([&]{style.inlineStyle(2,"padding:asin(1)");}));
    CHECK(throws([&]{style.inlineStyle(2,"font-size:atan(1)");}));
  }

  void cssDimensionalRatios() {
    ios_detail::StyleTree style([](const std::string&) {
      return R"css(:root{font-size:16px}
        #card{width:calc(10px * ((50% + 10px) / 10px));height:calc(40px * (.5turn / 90deg));
          padding:calc(2px * (50% / 25%));line-height:calc(24px / 16px);
          font-size:calc(1rem * (100vw / 200px))}
      )css";
    },{},{ "app://math-ratios.css" });
    style.add(1,Type::Panel,16);style.add(2,Type::Panel,16);style.place(2,1);style.identity(2,"card");
    style.viewport({200,300});auto card=style.resolve(2);
    CHECK(card.resolvedConstraints({}, {200.f,300.f}).min==(Size{110,80}));
    CHECK(card.resolvedPadding({}, {200.f,300.f}).top==4&&card.fontSize==16);
    CHECK(card.lineHeight==(ladybyte::text::LineHeight{ladybyte::text::LineHeight::Kind::Factor,1.5f}));
    style.viewport({400,300});card=style.resolve(2);
    CHECK(card.resolvedConstraints({}, {400.f,300.f}).min==(Size{210,80}));CHECK(card.fontSize==32);
    CHECK(throws([&]{style.inlineStyle(2,"width:calc(20px / 10px)");}));
    CHECK(throws([&]{style.inlineStyle(2,"width:calc(10px * (1deg / 1px))");}));
    style.inlineStyle(2,"width:calc(20px * (50% / (50% - 100px)))");
    card=style.resolve(2);CHECK(card.percentages.widthMath&&card.percentages.widthMath.resolve(200)==262144);
    CHECK(card.resolvedConstraints({}, {400.f,300.f}).min.width==40);
  }

  void cssCompoundDimensions() {
    ios_detail::StyleTree style([](const std::string&) {
      return R"css(:root{font-size:16px}
        #card{width:calc((50% * 10px + 10px * 10px) / 10px);
          height:calc(10px * 20px / 5px);padding:calc(10px * 2px / 5px);
          line-height:calc((24px * 1rad) / (16px * 1rad));font-size:calc(2rem * 10px / 20px)}
      )css";
    },{},{ "app://math-compound.css" });
    style.add(1,Type::Panel,16);style.add(2,Type::Panel,16);style.place(2,1);style.identity(2,"card");
    auto card=style.resolve(2);
    CHECK(card.resolvedConstraints({}, {200.f,300.f}).min==(Size{110,40}));
    CHECK(card.resolvedConstraints({}, {400.f,300.f}).min==(Size{210,40}));
    CHECK(card.resolvedPadding().top==4&&card.fontSize==16);
    CHECK(card.lineHeight==(ladybyte::text::LineHeight{ladybyte::text::LineHeight::Kind::Factor,1.5f}));
    CHECK(throws([&]{style.inlineStyle(2,"width:calc(20px * 10px)");}));
    CHECK(throws([&]{style.inlineStyle(2,"width:calc((1px * 1px + 1px * 1deg) / 1px)");}));
    style.inlineStyle(2,"width:calc(10px * 20px / (50% * 2px) * 10px)");
    card=style.resolve(2);CHECK(card.percentages.widthMath&&card.percentages.widthMath.resolve(0)==262144);
    CHECK(card.resolvedConstraints({}, {400.f,300.f}).min.width==5);
  }

  void cssUnboundedClamp() {
    ios_detail::StyleTree style([](const std::string&) {
      return R"css(:root{font-size:16px}
        #card{--lower:none;width:clamp(var(--lower),50% + 10px,120px);
          height:clamp(80px,50%,none);font-size:clamp(16px,5vw,none);
          line-height:clamp(none,2,1.5);padding:clamp(none,4px,none)}
      )css";
    },{},{ "app://math-clamp-none.css" });
    style.add(1,Type::Panel,16);style.add(2,Type::Panel,16);style.place(2,1);style.identity(2,"card");
    style.viewport({200,300});auto card=style.resolve(2);
    CHECK(card.resolvedConstraints({}, {200.f,300.f}).min==(Size{110,150}));
    CHECK(card.resolvedPadding().top==4&&card.fontSize==16);
    CHECK(card.lineHeight==(ladybyte::text::LineHeight{ladybyte::text::LineHeight::Kind::Factor,1.5f}));
    style.viewport({400,100});card=style.resolve(2);
    CHECK(card.resolvedConstraints({}, {400.f,100.f}).min==(Size{120,80}));CHECK(card.fontSize==20);
    style.inlineStyle(2,"width:clamp(none,50% + 10px,none)");
    CHECK(style.resolve(2).resolvedConstraints({}, {400.f,100.f}).min.width==210);
    CHECK(throws([&]{style.inlineStyle(2,"width:clamp(none,none,120px)");}));
    CHECK(throws([&]{style.inlineStyle(2,"padding:clamp(none,1deg,none)");}));
  }

  void cssNonfiniteIntermediate() {
    ios_detail::StyleTree style([](const std::string&) {
      return R"css(:root{font-size:16px}
        #card{width:calc(20px * min(5,10px / (50% - 50px)));height:min(80px,1px / 0);
          padding:calc(10px / infinity);line-height:max(1.5,-infinity);font-size:min(2rem,infinity * 1px)}
      )css";
    },{},{ "app://math-nonfinite.css" });
    style.add(1,Type::Panel,16);style.add(2,Type::Panel,16);style.place(2,1);style.identity(2,"card");
    auto card=style.resolve(2);
    CHECK(card.resolvedConstraints({}, {100.f,300.f}).min==(Size{100,80}));
    CHECK(card.resolvedConstraints({}, {200.f,300.f}).min==(Size{4,80}));
    CHECK(card.resolvedPadding().top==0&&card.fontSize==32);
    CHECK(card.lineHeight==(ladybyte::text::LineHeight{ladybyte::text::LineHeight::Kind::Factor,1.5f}));
    style.inlineStyle(2,"width:calc(infinity * 1px)");CHECK(style.resolve(2).width==262144);
    CHECK(throws([&]{style.inlineStyle(2,"font-size:calc(NaN)");}));
    style.inlineStyle(2,"width:calc(50% + NaN * 1px)");
    card=style.resolve(2);CHECK(card.percentages.widthMath&&card.percentages.widthMath.resolve(200)==0);
  }

  void cssFinalNaN() {
    ios_detail::StyleTree style([](const std::string&) {
      return R"css(:root{font-size:16px}
        #card{width:calc(10px * sqrt(sign(50% - 50px)));height:calc(NaN * 1px);
          padding:round(4px,0px);line-height:calc(NaN);font-size:calc(1rem * (1 + sign(-1 * 0)))}
      )css";
    },{},{ "app://math-final-nan.css" });
    style.add(1,Type::Panel,16);style.add(2,Type::Panel,16);style.place(2,1);style.identity(2,"card");
    auto card=style.resolve(2);
    CHECK(card.resolvedConstraints({}, {50.f,300.f}).min==(Size{0,0}));
    CHECK(card.resolvedConstraints({}, {200.f,300.f}).min==(Size{10,0}));
    CHECK(card.resolvedPadding().top==0&&card.fontSize==16);
    CHECK(card.lineHeight==(ladybyte::text::LineHeight{ladybyte::text::LineHeight::Kind::Factor,0}));
    CHECK(throws([&]{style.inlineStyle(2,"width:calc(NaN)");}));
  }

  void cssGeometryRanges() {
    ios_detail::StyleTree style([](const std::string&) {
      return R"css(:root{font-size:16px}
        #card{width:calc(infinity * 1px);max-width:120px;height:calc(-infinity * 1px);
          padding:calc(1e30px);gap:calc(infinity * 1px);outline-offset:calc(-infinity * 1px)}
      )css";
    },{},{ "app://math-range.css" });
    style.add(1,Type::Panel,16);style.add(2,Type::Panel,16);style.place(2,1);style.identity(2,"card");
    auto card=style.resolve(2);
    CHECK(card.width==262144&&card.height==0);
    CHECK(card.resolvedConstraints({}, {400.f,300.f}).min==(Size{120,0}));
    CHECK(card.resolvedPadding().top==262144&&card.gap==262144&&card.frame.offset==-262144);
    style.inlineStyle(2,"width:calc(infinity * 50%);max-width:none");
    card=style.resolve(2);
    CHECK(card.percentages.widthMath.resolve(0)==0);
    CHECK(card.percentages.widthMath.resolve(100)==262144);
    CHECK(card.maxWidth==unbounded);
    using LH=ladybyte::text::LineHeight;using Kind=LH::Kind;
    style.inlineStyle(2,"font-size:calc(infinity * 1px);line-height:calc(infinity)");
    card=style.resolve(2);CHECK(card.fontSize==1024&&card.lineHeight==(LH{Kind::Factor,256}));
    style.inlineStyle(2,"font-size:1e30px;line-height:calc(infinity * 50%)");
    card=style.resolve(2);CHECK(card.fontSize==1024&&card.lineHeight==(LH{Kind::Length,262144}));
    style.inlineStyle(2,"font-size:200%;line-height:400px");
    card=style.resolve(2);CHECK(card.fontSize==32&&card.lineHeight==(LH{Kind::Length,400}));
    style.inlineStyle(2,"line-height:calc(-infinity * 1px)");
    CHECK(style.resolve(2).lineHeight==(LH{Kind::Length,0}));
    CHECK(throws([&]{style.inlineStyle(2,"line-height:-2");}));
  }

  void cssOrdinaryCurrentColor() {
    using ladybyte::graphics::Color;
    ios_detail::StyleTree style([](const std::string&) {
      return R"css(:root{color:currentColor}
        #current{background-color:currentColor;color:Orchid}
        #child{background-color:inherit;color:currentColor}
        #current.active{color:Teal}
      )css";
    },{},{ "app://currentcolor.css" });
    style.setForegroundLookup([](int handle,const ios_detail::BasicCssStyle&)->std::optional<Color> {
      return handle==1?Color{20,30,40}:Color{70,80,90};
    });
    style.add(1,Type::Panel);style.add(2,Type::Panel);style.add(3,Type::Label);
    style.place(2,1);style.place(3,2);style.identity(2,"current");style.identity(3,"child");
    CHECK(style.resolve(1).foreground==std::optional(Color{20,30,40}));
    auto card=style.resolve(2);CHECK(card.backgroundCurrentColor);
    CHECK(ios_detail::backgroundPaint(card,false,true).surface==std::optional(Color{218,112,214}));
    CHECK(style.resolve(3).background==std::optional(Color{218,112,214}));
    style.inlineStyle(3,"color:Tomato");
    CHECK(style.resolve(3).background==std::optional(Color{255,99,71}));
    style.inlineStyle(3,"color:currentcolor");style.classes(2,"active");
    CHECK(style.resolve(3).background==std::optional(Color{0,128,128}));
    style.inlineStyle(2,R"(--ink:currentcolor;background:var(--ink);color:CURRENT\63 olor)");
    CHECK(style.resolve(2).background==std::optional(Color{20,30,40}));
    style.inlineStyle(3,"color:initial;background-color:inherit");
    CHECK(style.resolve(3).background==std::optional(Color{70,80,90}));
    style.inlineStyle(2,"background-color:currentcolor;background-color:gold");
    CHECK(!style.resolve(2).backgroundCurrentColor&&style.resolve(2).background==std::optional(Color{255,215,0}));
    style.inlineStyle(2,"background-color:currentcolor;background-color:unset");
    CHECK(style.resolve(2).background==std::optional(Color{0,0,0,0}));
    style.inlineStyle(1,"color:initial;background-color:currentcolor");
    CHECK(ios_detail::backgroundPaint(style.resolve(1),true,true).scene==std::optional(Color{20,30,40}));
  }

  void cssRichCurrentColor() {
    using ladybyte::graphics::Color;using RT=ladybyte::core::RichText;
    using Tag=ladybyte::core::InlineTag;using Ink=ladybyte::core::InlineColor;
    ios_detail::StyleTree style([](const std::string&) {
      return R"css(P{background-color:currentColor} #parent {color:Red;background-color:currentColor}
        #nested {color:Blue} #inherited {color:Gold;background-color:inherit})css";
    },{},{"app://rich-color.css"});
    style.setForegroundLookup([](int,const ios_detail::BasicCssStyle&)->std::optional<Color>{return Color{20,30,40};});
    style.add(1,Type::Panel);style.add(2,Type::P);style.place(2,1);
    auto span=[](std::string id,RT content){return RT::mark(Tag::Span,std::move(content),{{"id",std::move(id)}});};
    auto rich=RT::join("Plain ",RT::mark(Tag::Span,RT::text("Host "),{{"style","background-color:currentColor"}}),
      span("parent",RT::join("Red ",span("nested",RT::text("Blue ")),span("inherited",RT::text("Gold ")))),
      RT::mark(Tag::Span,RT::text("Paragraph"),{{"style","background-color:inherit;color:Orchid"}}));
    style.richText(2,&rich);
    auto check=[&](Ink host) {
      auto runs=rich.runs(true,style.richResolver(2,{16.f,false,false},rich));
      auto get=[&](std::string_view text) {
        const auto it=std::ranges::find_if(runs,[&](const auto& r){return r.text.find(text)!=std::string::npos;});
        if(it==runs.end())throw std::runtime_error("Missing rich currentcolor run");
        return it->style;
      };
      CHECK(!get("Plain").background);CHECK(!get("Plain").foreground);
      CHECK(get("Host").background==host);CHECK(!get("Host").foreground);
      CHECK((get("Red").background==Ink{255,0,0,255}));
      CHECK((get("Blue").foreground==Ink{0,0,255,255}));CHECK((get("Blue").background==Ink{255,0,0,255}));
      CHECK((get("Gold").background==Ink{255,215,0,255}));
      CHECK((get("Paragraph").background==Ink{218,112,214,255}));
    };
    check({20,30,40,255});style.inlineStyle(2,"color:Teal");check({0,128,128,255});
  }

  void cssNamedColors() {
    using ladybyte::graphics::Color;
    ios_detail::StyleTree style([](const std::string&) {
      return R"css(:root{--ink:ReBeccAPurple;color:var(--ink)}
        #colors{background-color:AliceBlue;border:2px solid DarkSlateGrey;outline:1px dotted Tomato}
        Panel#colors::before{content:"Before";color:GoldenRod;background-color:HoneyDew}
        TextInput::placeholder{color:LightSlateGrey}
        Li::marker{color:CornflowerBlue}
        Dialog:modal::backdrop{background-color:LavenderBlush}
      )css";
    },{},{ "app://named-colors.css" });
    style.add(1,Type::Panel);style.add(2,Type::Panel);style.place(2,1);style.identity(2,"colors");
    style.add(3,Type::TextInput);style.place(3,2);
    style.add(4,Type::Ol);style.add(5,Type::Li);style.place(4,2);style.place(5,4);
    style.add(6,Type::Dialog);style.place(6,1);
    style.add(7,Type::P);style.place(7,2);
    const auto box=style.resolve(2);
    CHECK(box.foreground==std::optional(Color{102,51,153}));
    CHECK(box.background==std::optional(Color{240,248,255}));
    CHECK(box.frame.sides[0].color==std::optional(Color{47,79,79}));
    CHECK(box.frame.outline.color==std::optional(Color{255,99,71}));
    CHECK(box.generatedText[0].color==std::optional(Color{218,165,32}));
    CHECK(box.generatedText[0].background==std::optional(Color{240,255,240}));
    CHECK(style.resolve(3).placeholder==std::optional(Color{119,136,153}));
    CHECK(style.resolve(5).markerColor==std::optional(Color{100,149,237}));
    style.attributeFlag(6,"visible",true);style.attributeFlag(6,"modal",true);
    CHECK(style.resolve(6).backdropColor==std::optional(Color{255,240,245}));
    using RT=ladybyte::core::RichText;using Tag=ladybyte::core::InlineTag;
    auto rich=RT::mark(Tag::Span,RT::text("Rich"),{{"style","color:Orchid;background-color:PapayaWhip"}});
    style.richText(7,&rich);auto runs=rich.runs(true,style.richResolver(7,{16.f,false,false},rich));
    CHECK(!runs.empty());
    CHECK(runs[0].style.foreground==(ladybyte::core::InlineColor{218,112,214,255}));
    CHECK(runs[0].style.background==(ladybyte::core::InlineColor{255,239,213,255}));
    style.inlineStyle(2,R"(color:r\65 beccapurple;background-color:#\31 234;border-color:CURRENT\63 olor)");
    CHECK(style.resolve(2).foreground==std::optional(Color{102,51,153}));
    CHECK(style.resolve(2).background==std::optional(Color{17,34,51,68}));
    CHECK(style.resolve(2).frame.sides[0].currentColor);
    CHECK(throws([&]{style.inlineStyle(2,"color:alice/**/blue");}));
  }

  void cssPlainZeroTextProjection() {
    using LH=ladybyte::core::LineHeight;using Kind=LH::Kind;
    using detail::plainZeroTextSize;
    CHECK(!plainZeroTextSize({},LH{Kind::Length,20},false,"text"));
    CHECK(!plainZeroTextSize(16,LH{Kind::Length,20},false,"text"));
    CHECK(!plainZeroTextSize(0,LH{Kind::Length,20},true,"mixed rich"));
    CHECK(plainZeroTextSize(0,{},false,"水😀")==Size{});
    CHECK(plainZeroTextSize(0,LH{Kind::Normal,0},false,"line")==Size{});
    CHECK(plainZeroTextSize(0,LH{Kind::Factor,2},false,"line")==Size{});
    CHECK(plainZeroTextSize(0,LH{Kind::Length,20},false,"")==Size{});
    CHECK(plainZeroTextSize(0,LH{Kind::Length,20},false,"word")==(Size{0,20}));
    CHECK(plainZeroTextSize(0,LH{Kind::Length,20},false,"one\ntwo")==(Size{0,40}));
    CHECK(plainZeroTextSize(0,LH{Kind::Length,20},false,"\ntwo","one\r","\n")==(Size{0,60}));
    CHECK(plainZeroTextSize(0,LH{Kind::Length,12},false,"one\xe2\x80\xa8two\xe2\x80\xa9three")==(Size{0,36}));
    CHECK(plainZeroTextSize(0,LH{Kind::Length,20},false,"","prefix","suffix")==(Size{0,20}));
  }

  void cssRichZeroAppleProjection() {
    using RT=ladybyte::core::RichText;using Tag=ladybyte::core::InlineTag;
    using LH=ladybyte::core::LineHeight;using Kind=LH::Kind;
    using detail::richRunFontSize;using detail::uniformZeroRichTextSize;
    ios_detail::StyleTree style([](const std::string&) {
      return R"css(:root{font-size:0;line-height:20px}
        P::before{content:"prefix"}
      )css";
    },{},{ "app://math-rich-zero.css" });
    style.add(1,Type::Panel,16);style.add(2,Type::P,16);style.place(2,1);
    auto span=[](std::string value,RT child) {return RT::mark(Tag::Span,std::move(child),{{"style",std::move(value)}});};
    auto rich=RT::join(RT::text("plain "),span("font-size:0",RT::text("水😀\nsecond")));
    style.richText(2,&rich);
    auto initial=style.richInitial(2);CHECK(initial.fontSize==0);
    auto runs=detail::decorateRichRuns(rich.runs(true,style.richResolver(2,{16.f,false,false},rich),initial),
      style.resolve(2).generatedText,initial);
    CHECK(!runs.empty());
    for(const auto& run:runs)CHECK(richRunFontSize(0,run.style)==0);
    CHECK(uniformZeroRichTextSize(0,LH{Kind::Length,20},runs)==(Size{0,40}));
    rich=RT::join(RT::text("plain "),span("font-size:12px",RT::mark(Tag::Small,RT::text("shown"))));
    style.richText(2,&rich);
    runs=rich.runs(true,style.richResolver(2,{16.f,false,false},rich),initial);
    CHECK(runs.size()==2);CHECK(richRunFontSize(0,runs[0].style)==0);
    CHECK(std::abs(*richRunFontSize(0,runs[1].style)-9.96f)<.001f);
    CHECK(!uniformZeroRichTextSize(0,LH{Kind::Length,20},runs));
    CHECK(!uniformZeroRichTextSize(16,LH{Kind::Length,20},runs));
    ladybyte::core::InlineStyle relative;relative.scale=.75f;
    CHECK(richRunFontSize(20,relative)==15);
    relative.fontSize=0;CHECK(richRunFontSize(20,relative)==0);
    relative.fontSize=2;CHECK(richRunFontSize(0,relative)==2);
    relative.fontSize=-1;CHECK(!richRunFontSize(0,relative));
    std::vector<RT::Run> linked{{"link",{.link=1,.fontSize=0}}};
    CHECK(!uniformZeroRichTextSize(0,{},linked));
    linked[0].style.link=0;linked[0].style.lineHeight=LH{Kind::Length,30};
    CHECK(!uniformZeroRichTextSize(0,LH{Kind::Length,20},linked));
    style.inlineStyle(2,"font-size:16px");CHECK(!style.richInitial(2).fontSize);
  }

  void cssZeroFontSizes() {
    ios_detail::StyleTree style([](const std::string&) {
      return R"css(:root{font-size:16px}
        #card{font-size:calc(NaN * 1px);width:2ch;padding:1lh}
        #label{font-size:200%;line-height:2lh}
        #restored{font-size:1rem}
      )css";
    },{},{ "app://math-zero-font.css" });
    style.setFontMetricLookup([](int,const ios_detail::BasicCssStyle&,float size){
      CHECK(size>0);
      return detail::FontMetricReferences{size*.5f,size*.75f,size*.5f,size,size*1.25f};
    });
    style.add(1,Type::Panel,16);style.add(2,Type::Panel,16);style.add(3,Type::Label,16);style.add(4,Type::P,16);
    style.place(2,1);style.place(3,2);style.place(4,2);
    style.identity(2,"card");style.identity(3,"label");style.identity(4,"restored");
    auto card=style.resolve(2);CHECK(card.fontSize==0&&card.width==0&&card.resolvedPadding().top==0);
    CHECK(style.resolve(3).fontSize==0&&style.resolve(4).fontSize==16);
    using RT=ladybyte::core::RichText;using Tag=ladybyte::core::InlineTag;
    auto span=[](std::string value,RT child) {return RT::mark(Tag::Span,std::move(child),{{"style",std::move(value)}});};
    style.inlineStyle(4,"font-size:0");
    auto rich=span("font-size:12px",span("font-size:200%",RT::text("restored")));
    style.richText(4,&rich);
    auto runs=rich.runs(true,style.richResolver(4,{16.f,false,false},rich));
    CHECK(!runs.empty()&&runs[0].style.fontSize==24);
    style.inlineStyle(2,"font-size:calc(-infinity * 1px)");CHECK(style.resolve(3).fontSize==0);
    style.inlineStyle(2,"font-size:10px");CHECK(style.resolve(3).fontSize==20);
  }

  void cssComputedLineHeights() {
    using Kind=ladybyte::text::LineHeight::Kind;
    ios_detail::StyleTree style([](const std::string&) {
      return R"css(:root {font-size:20px;line-height:1.5}
        Panel#card {font-size:30px;width:4lh;padding-top:1rlh}
        Panel#card::before {content:"";width:2rlh;height:1lh}
        Button {font-size:1lh}
      )css";
    },{},{ "app://line-metrics.css" });
    style.setFontMetricLookup([](int,const ios_detail::BasicCssStyle&,float size){
      return detail::FontMetricReferences{size*.5f,size*.75f,size*.5f,size,size*1.25f};
    });
    style.add(1,Type::Panel,16);style.add(2,Type::Panel,16);style.add(3,Type::Button,16);
    style.place(2,1);style.place(3,2);style.identity(2,"card");
    auto card=style.resolve(2);
    CHECK(card.lineHeight==(ladybyte::text::LineHeight{Kind::Factor,1.5f}));
    CHECK(card.width==180&&card.resolvedPadding().top==30);
    CHECK(card.generatedText[0].limits.min==(Size{60,45}));
    CHECK(style.resolve(3).fontSize==45);
    style.inlineStyle(1,"line-height:125%");
    CHECK(style.resolve(2).width==100&&style.resolve(3).fontSize==25);
    style.inlineStyle(2,"line-height:2lh");
    CHECK(style.resolve(2).width==200&&style.resolve(3).fontSize==50);
    style.inlineStyle(1,"line-height:2rlh");
    CHECK(style.resolve(1).lineHeight==(ladybyte::text::LineHeight{Kind::Length,40}));
    style.inlineStyle(2,"line-height:normal;width:2lh");
    CHECK(style.resolve(2).width==75);
    style.add(4,Type::P);style.place(4,2);
    auto rich=ladybyte::core::RichText::mark(ladybyte::core::InlineTag::Span,ladybyte::core::RichText::text("Metric"),
      {{"style","font-size:2rlh"}});
    style.richText(4,&rich);
    auto runs=rich.runs(true,style.richResolver(4,{30.f,false,false},rich));
    CHECK(!runs.empty()&&std::abs(runs.front().style.scale-80.f/30.f)<.001f);
    using LH=ladybyte::core::LineHeight;
    using RT=ladybyte::core::RichText;
    using Tag=ladybyte::core::InlineTag;
    auto span=[](std::string value,RT child) {return RT::mark(Tag::Span,std::move(child),{{"style",std::move(value)}});};
    rich=span("line-height:2;font-size:30px",span("font-size:1lh",RT::text("factor")));
    style.richText(4,&rich);
    runs=rich.runs(true,style.richResolver(4,{30.f,false,false},rich));
    CHECK(!runs.empty()&&runs.front().style.scale==2.f);
    CHECK(runs.front().style.lineHeight==(LH{Kind::Factor,2}));
    rich=span("font-size:40px;line-height:125%",span("font-size:1rlh",RT::text("absolute")));
    style.richText(4,&rich);
    runs=rich.runs(true,style.richResolver(4,{30.f,false,false},rich));
    CHECK(std::abs(runs.front().style.scale-40.f/30.f)<.001f);
    CHECK(runs.front().style.lineHeight==(LH{Kind::Length,50}));
    rich=span("line-height:2",span("line-height:normal",RT::text("normal")));
    style.richText(4,&rich);
    runs=rich.runs(true,style.richResolver(4,{30.f,false,false},rich));
    CHECK(runs.front().style.lineHeight==LH{});
    rich=span("font-size:calc(infinity * 1px);line-height:calc(infinity)",RT::text("bounded"));
    style.richText(4,&rich);
    runs=rich.runs(true,style.richResolver(4,{30.f,false,false},rich));
    CHECK(std::abs(runs.front().style.scale-1024.f/30.f)<.001f);
    CHECK(runs.front().style.lineHeight==(LH{Kind::Factor,256}));

  }

  void cssMeasuredFontUnits() {
    // Portable contract: a host provider supplies the actual selected
    // font's measurements. Values make local/root/parent mistakes visible.
    ios_detail::StyleTree style([](const std::string&) {
      return R"css(:root {font-size:20px;font-family:base}
        Panel#card {font-family:wide;font-size:30px;width:5ch;padding:1ex 1cap 1ic 1rch}
        Panel#card::before {content:"";width:2rch;height:1rcap}
        Button {font-size:2ch;font-family:base;width:3ch}
      )css";
    },{},{ "app://font-metrics.css" });
    style.setFontMetricLookup([](int,const ios_detail::BasicCssStyle& face,float size) {
      auto wide=face.family=="wide";
      return detail::FontMetricReferences{size*.5f,size*.75f,size*(wide?.8f:.5f),size};
    });
    style.add(1,Type::Panel,16);style.add(2,Type::Panel,16);style.add(3,Type::Button,16);
    style.place(2,1);style.place(3,2);style.identity(2,"card");
    auto card=style.resolve(2),button=style.resolve(3);
    CHECK(card.width==120);CHECK(card.resolvedPadding()==(Insets{10,15,22.5f,30}));
    CHECK(card.generatedText[0].limits.min==(Size{20,15}));
    CHECK(button.fontSize==48&&button.width==72);
    style.inlineStyle(1,"font-size:3rch"); // root font-size uses its initial 16px face
    style.inlineStyle(2,"font-family:base");
    card=style.resolve(2);button=style.resolve(3);
    CHECK(card.width==75&&card.resolvedPadding().left==12);
    CHECK(card.generatedText[0].limits.min==(Size{24,18}));
    CHECK(button.fontSize==30&&button.width==45);
    style.add(4,Type::P);style.place(4,2);
    auto rich=ladybyte::core::RichText::mark(ladybyte::core::InlineTag::Span,ladybyte::core::RichText::text("Metric"),
      {{"style","font-size:2rch"}});
    style.richText(4,&rich);
    auto runs=rich.runs(true,style.richResolver(4,{30.f,false,false},rich));
    CHECK(!runs.empty()&&std::abs(runs.front().style.scale-.8f)<.001f);
  }

  void cssViewportLengths() {
    ios_detail::StyleTree style([](const std::string&) {
      return R"css(:root {font-size:2vw;--p:1vmin}
        Panel#card {width:50vi;height:30vb;padding:var(--p);gap:1vmax}
        Panel#card::before {content:"";width:20vw;height:5vh}
        Button {font-size:3vmin;width:25vw;margin:1vh 2vw;border-radius:1vw}
      )css";
    },{},{ "app://viewport.css" });
    style.add(1,Type::Panel);style.add(2,Type::Panel);style.add(3,Type::Button);
    style.place(2,1);style.place(3,2);style.identity(2,"card");
    CHECK(style.viewport({800,600}));
    auto card=style.resolve(2),button=style.resolve(3);
    CHECK(card.fontSize==16);CHECK(card.width==400&&card.height==180);
    CHECK(card.resolvedPadding()==(Insets{6,6,6,6}));
    CHECK(card.gap==8);CHECK(button.fontSize==18&&button.width==200);
    CHECK(button.resolvedMargin()==(Insets{16,6,16,6}));
    CHECK(card.generatedText[0].limits.min==(Size{160,30}));
    CHECK(!style.viewport({800,600}));
    CHECK(style.viewport({600,800}));
    card=style.resolve(2);button=style.resolve(3);
    CHECK(card.fontSize==12&&card.width==300&&card.height==240);
    CHECK(button.width==150&&button.resolvedMargin()==(Insets{12,8,12,8}));
    CHECK(card.generatedText[0].limits.min==(Size{120,40}));
    style.direction(0,Direction::RightToLeft);CHECK(style.resolve(2).width==300);
  }

  void cssViewportVariants() {
    ios_detail::StyleTree style([](const std::string&) {
      return R"css(:root {font-size:2lvw}
        Panel#card {width:50dvw;height:30svh;padding:1dvmin;gap:1lvmax}
        Panel#card::before {content:"";width:20svi;height:5dvb}
        Button {font-size:3lvmin;margin:1vh 2dvw}
      )css";
    },{},{ "app://viewport-variants.css" });
    style.add(1,Type::Panel);style.add(2,Type::Panel);style.add(3,Type::Button);
    style.place(2,1);style.place(3,2);style.identity(2,"card");
    CHECK(style.viewportUnits({{700,500},{800,700},{750,600}}));
    auto card=style.resolve(2),button=style.resolve(3);
    CHECK(card.fontSize==16&&card.width==375&&card.height==150);
    CHECK(card.resolvedPadding()==(Insets{6,6,6,6}));
    CHECK(card.gap==8);CHECK(button.fontSize==21);
    CHECK(button.resolvedMargin()==(Insets{15,7,15,7}));
    CHECK(card.generatedText[0].limits.min==(Size{140,30}));
    CHECK(style.viewportUnits({{700,500},{800,700},{800,550}}));
    card=style.resolve(2);button=style.resolve(3);
    CHECK(card.width==400&&card.height==150);
    CHECK(card.resolvedPadding()==(Insets{5.5f,5.5f,5.5f,5.5f}));
    CHECK(card.generatedText[0].limits.min==(Size{140,27.5f}));
    CHECK(style.viewport({800,600}));
    card=style.resolve(2);
    CHECK(card.width==400&&card.height==180);
    CHECK(card.generatedText[0].limits.min==(Size{160,30}));
    CHECK(style.viewportUnits({{},{800,600},{800,600}}));
    card=style.resolve(2);CHECK(!card.height&&card.generatedText[0].limits.max.width==unbounded);
  }

  void cssEnvironmentInsets() {
    ios_detail::StyleTree style([](const std::string&) {
      return R"css(:root {--edge:env(safe-area-inset-top,12px)}
        #card {width:200px;padding:var(--edge) env(safe-area-inset-right,5px)
          env(safe-area-inset-bottom,5px) env(safe-area-inset-left,5px)}
        Panel#card::before {content:"";width:env(safe-area-inset-top,3px);height:5px}
        Button {font-size:env(unknown,var(--edge));width:20px;width:env(unknown)}
      )css";
    },{},{ "app://env.css" });
    style.add(1,Type::Panel);style.add(2,Type::Panel);style.add(3,Type::Button);
    style.place(2,1);style.place(3,2);style.identity(2,"card");
    CHECK(style.resolve(2).resolvedPadding()==(Insets{5,12,5,5}));
    CHECK(style.viewport({500,400},Insets{0,24,12,8}));
    auto card=style.resolve(2),button=style.resolve(3);
    CHECK(card.resolvedPadding()==(Insets{0,24,12,8}));
    CHECK(card.generatedText[0].limits.min.width==24);
    CHECK(button.fontSize==24&&!button.width);
    CHECK(!style.viewport({500,400},Insets{0,24,12,8}));
    CHECK(style.viewport({500,400},Insets{15,18,4,0}));
    style.direction(0,Direction::RightToLeft);
    CHECK(style.resolve(2).resolvedPadding()==(Insets{15,18,4,0}));
    CHECK(style.resolve(2).generatedText[0].limits.min.width==18);
    CHECK(style.resolve(3).fontSize==18);
    style.add(4,Type::P);style.place(4,2);
    auto rich=ladybyte::core::RichText::mark(ladybyte::core::InlineTag::Span,ladybyte::core::RichText::text("Environment"),
      {{"style","font-size:env(safe-area-inset-top,12px)"}});
    style.richText(4,&rich);
    auto runs=rich.runs(true,style.richResolver(4,{20.f,false,false},rich));
    CHECK(!runs.empty()&&std::abs(runs.front().style.scale-.9f)<.001f);
  }

  void cssPercentageRadius() {
    using namespace ladybyte::ui;
    ios_detail::StyleTree style([](const std::string&) {
      return R"css(@layer first,second;
        @layer first {#box {--r:50%;border-radius:var(--r)}}
        @layer second {#box {border-radius:8px;border-radius:revert-layer}}
        #child {border-radius:inherit}
      )css";
    },{},{ "app://radius.css" });
    style.add(1,Type::Panel);style.identity(1,"box");
    style.add(2,Type::Panel);style.identity(2,"child");style.place(2,1);
    auto corners=detail::resolveCornerRadii(style.resolve(1).frame,{200,80});
    CHECK(corners[0]==(detail::CornerRadius{100,40}));
    CHECK(corners[1]==corners[0]&&corners[2]==corners[0]&&corners[3]==corners[0]);
    CHECK(detail::resolveCornerRadii(style.resolve(2).frame,{80,200})[0]==(detail::CornerRadius{40,100}));
    CHECK(ios_detail::uniformBorder(style.resolve(1)).cornerShape.has_value());
    style.inlineStyle(1,"border-radius:25% 10px / 10% 20px; direction:rtl; border-start-start-radius:20% 5px");
    corners=detail::resolveCornerRadii(style.resolve(1).frame,{200,100});
    CHECK(corners[0]==(detail::CornerRadius{50,10}));
    CHECK(corners[1]==(detail::CornerRadius{40,5}));
    CHECK(corners[2]==(detail::CornerRadius{50,10}));
    CHECK(corners[3]==(detail::CornerRadius{10,20}));
    style.inlineStyle(1,"border-radius:80% / 100%");
    corners=detail::resolveCornerRadii(style.resolve(1).frame,{200,100});
    CHECK(corners[0]==(detail::CornerRadius{80,50}));
    style.inlineStyle(1,"border-radius:3px");
    CHECK(!ios_detail::uniformBorder(style.resolve(1)).cornerShape);
    CHECK(ios_detail::uniformBorder(style.resolve(1)).radius==3);
    CHECK(throws([&]{style.inlineStyle(1,"border-radius:10% / -5%");}));
    CHECK(throws([&]{style.inlineStyle(1,"border-radius:10% /");}));
  }

  void cssMixedCornerMath() {
    ios_detail::StyleTree style([](const std::string&) {
      return R"css(:root{font-size:20px}
        @layer base,theme;
        @layer base {#box {border-radius:calc(50% - 4px)}}
        @layer theme {#box {border-radius:4px;border-radius:revert-layer}}
        Panel#box::before {content:"";width:50%;height:80px;border-radius:calc(25% + .5em) / calc(25% + 4px)}
      )css";
    },{},{ "app://radius-math.css" });
    style.add(1,Type::Panel,16);style.identity(1,"box");
    auto box=style.resolve(1);
    CHECK(ios_detail::uniformBorder(box).cornerShape.has_value());
    CHECK(detail::resolveCornerRadii(box.frame,{200,80})[0]==(detail::CornerRadius{96,36}));
    CHECK(detail::resolveCornerRadii(box.frame,{80,200})[0]==(detail::CornerRadius{36,96}));
    CHECK(box.generatedText[0].cornerShape.has_value());
    CHECK(detail::resolveCornerRadii(*box.generatedText[0].cornerShape,{200,80})[0]==(detail::CornerRadius{60,24}));
    style.inlineStyle(1,"font-size:24px;direction:rtl;border-start-start-radius:calc(50% - 2px) 0px");
    box=style.resolve(1);CHECK(detail::resolveCornerRadii(box.frame,{200,80})[1]==detail::CornerRadius{});
    CHECK(detail::resolveCornerRadii(*box.generatedText[0].cornerShape,{200,80})[0]==(detail::CornerRadius{62,24}));
    style.inlineStyle(1,"border-radius:calc(50% + 10px) / min(60%,calc(50% + 4px))");
    CHECK(detail::resolveCornerRadii(style.resolve(1).frame,{200,80})[0]==(detail::CornerRadius{100,40}));
    style.inlineStyle(1,"border-radius:3px");box=style.resolve(1);
    CHECK(!ios_detail::uniformBorder(box).cornerShape);
    CHECK(ios_detail::uniformBorder(box).radius==3);
    CHECK(throws([&]{style.inlineStyle(1,"border-radius:calc(50% * 2px)");}));
  }

  void cssPercentageSpacing() {
    using namespace ladybyte::ui;using namespace ladybyte::ui::appkit_detail;
    ios_detail::StyleTree style([](const std::string&) {
      return R"css(:root {padding:0px}
        @layer base,theme;
        @layer base {#panel {width:60%;height:50%;padding:5% 2.5%;gap:10%} #leaf{padding:10%;margin:5%}}
        @layer theme {#leaf {padding-inline-start:11px;padding-inline-start:revert-layer}}
        #leaf{direction:rtl;width:50%;height:60px}
      )css";
    },{},{"app://percent-edges.css"});
    style.add(1,Type::Panel);style.add(2,Type::Panel);style.add(3,Type::Label);
    style.place(2,1);style.place(3,2);style.identity(2,"panel");style.identity(3,"leaf");
    const SizeReference viewport{400.f,500.f};
    auto p=style.resolve(2);
    auto limits=p.resolvedConstraints({},viewport);
    CHECK(limits.min==(Size{240,250}));
    auto padding=p.resolvedPadding({},viewport);
    CHECK(padding==(Insets{10,20,10,20}));
    auto ref=detail::definiteContentReference(limits,{{},{400,500}},padding);
    CHECK(ref.width==220 && ref.height==210);
    CHECK(p.resolvedGap(0,ref,Orientation::Vertical)==21);
    CHECK(p.resolvedGap(0,ref,Orientation::Horizontal)==22);
    auto leaf=style.resolve(3);
    CHECK(leaf.resolvedPadding({},ref)==(Insets{22,22,22,22}));
    CHECK(leaf.resolvedMargin({},ref)==(Insets{11,11,11,11}));
    CHECK(leaf.resolvedPadding({}, {})==Insets{});
    CHECK(p.resolvedGap(8,{},Orientation::Vertical)==0);
    Box b;b.limits=leaf.resolvedConstraints({},ref);
    auto frames=stackFrames({StackItem{{110,60},leaf.resolvedMargin({},ref),b,true},
      StackItem{{30,30},{},{},true}},{220,210},Orientation::Vertical,p.resolvedGap(0,ref,Orientation::Vertical));
    CHECK(frames.size()==2 && frames[1].y==103);
    style.inlineStyle(3,"padding:1em 5%;font-size:20px;--edge:2%;padding-inline-start:var(--edge);margin:5%");
    leaf=style.resolve(3);
    CHECK(leaf.resolvedPadding({}, {200.f,80.f})==(Insets{10,20,4,20}));
    CHECK(leaf.resolvedMargin({}, {200.f,{}})==(Insets{10,10,10,10}));
    CHECK(throws([&]{style.inlineStyle(3,"padding:-1%");}));
    style.inlineStyle(3,"padding:unset;margin:0px");
    leaf=style.resolve(3);CHECK(!leaf.spacingPercentages.any());
    CHECK(leaf.resolvedPadding({},ref)==Insets{} && leaf.resolvedMargin({},ref)==Insets{});
  }

  void cssMixedLengthSpacing() {
    using namespace ladybyte::ui::appkit_detail;
    ios_detail::StyleTree style([](const std::string&) {
      return R"css(:root{font-size:20px}
        #panel{width:60%;height:50%;padding:calc(5% + 5px) calc(2.5% + 10px);gap:calc(10% + 2px)}
        @layer base,theme;
        @layer base {#leaf{width:50%;height:60px;padding:calc(10% + .1em);margin:calc(5% + 3px)}}
        @layer theme {#leaf{padding-inline-start:2px;padding-inline-start:revert-layer}}
        Panel#panel::before{content:"";width:50%;height:60px;padding:calc(10% + 3px)}
      )css";
    },{},{ "app://mixed-spacing.css" });
    style.add(1,Type::Panel,16);style.add(2,Type::Panel,16);style.add(3,Type::Label,16);
    style.place(2,1);style.place(3,2);style.identity(2,"panel");style.identity(3,"leaf");
    const SizeReference viewport{400.f,500.f};
    auto p=style.resolve(2);
    auto limits=p.resolvedConstraints({},viewport);
    auto padding=p.resolvedPadding({},viewport);
    CHECK(padding==(Insets{20,25,20,25}));
    auto ref=detail::definiteContentReference(limits,{{},{400,500}},padding);
    CHECK(ref.width==200&&ref.height==200);
    CHECK(p.resolvedGap(0,ref,Orientation::Vertical)==22&&p.resolvedGap(0,ref,Orientation::Horizontal)==22);
    CHECK(p.resolvedGap(0,{},Orientation::Vertical)==0);
    CHECK(p.generatedText[0].resolvedPadding(ref)==(Insets{23,23,23,23}));
    auto leaf=style.resolve(3);CHECK(leaf.resolvedPadding({},ref)==(Insets{22,22,22,22}));
    CHECK(leaf.resolvedMargin({},ref)==(Insets{13,13,13,13}));
    CHECK(leaf.resolvedPadding({}, {})==Insets{});
    Box b;b.limits=leaf.resolvedConstraints({},ref);
    auto frames=stackFrames({StackItem{{100,60},leaf.resolvedMargin({},ref),b,true},StackItem{{30,30},{},{},true}},
      {200,200},Orientation::Vertical,p.resolvedGap(0,ref,Orientation::Vertical));
    CHECK(frames.size()==2&&frames[1].y==108);
    style.inlineStyle(3,"direction:rtl;padding-inline-start:max(10px,calc(5% + 1px));margin:0px");
    leaf=style.resolve(3);CHECK(leaf.resolvedPadding({},ref).right==11);
    CHECK(!leaf.spacingPercentages.marginMath[0]);
    style.inlineStyle(3,"padding:unset;margin:0px");CHECK(!style.resolve(3).spacingPercentages.any());
  }

  void cssPercentageDimensions() {
    using namespace ladybyte::ui;using namespace ladybyte::ui::appkit_detail;
    ios_detail::StyleTree style([](const std::string&) {
      return R"css(:root {padding:10px}
        @layer base,theme;
        @layer base {#parent {width:50%;height:50%;padding:10px}}
        @layer theme {#parent {width:75%;width:revert-layer}}
        Label {inline-size:var(--amount,50%);block-size:50%;min-inline-size:20%;max-block-size:80%})css";
    },{},{"app://percent.css"});
    style.add(1,Type::Panel);style.add(2,Type::Panel);style.add(3,Type::Label);
    style.place(2,1);style.place(3,2);style.identity(2,"parent");
    auto parent=style.resolve(2);
    CHECK(parent.percentages.width==.5f && !parent.width);
    auto limits=parent.resolvedConstraints({}, {380.f,260.f});
    CHECK(limits.min==(Size{190,130}) && limits.max==limits.min);
    auto content=detail::definiteContentReference(limits,{{},{380,260}},parent.resolvedPadding());
    CHECK(content.width==170 && content.height==110);
    auto child=style.resolve(3);
    auto bounds=child.resolvedConstraints({},content);
    CHECK(bounds.min==(Size{85,55}) && bounds.max==bounds.min);
    Box b;b.limits=bounds;
    auto frames=stackFrames({StackItem{{85,55},{},b,true}},{170,110},Orientation::Vertical,0);
    CHECK(frames.size()==1 && frames[0].width==85 && frames[0].height==55);
    limits=parent.resolvedConstraints({}, {580.f,340.f});
    content=detail::definiteContentReference(limits,{{},{580,340}},parent.resolvedPadding());
    CHECK(child.resolvedConstraints({},content).min==(Size{135,75}));
    const auto indefinite=detail::definiteContentReference({},{{},{400,280}},{});
    CHECK(!indefinite.width&&!indefinite.height);
    CHECK(child.resolvedConstraints({}, {170.f,{}}).max.height==unbounded);
    style.inlineStyle(3,"inline-size:10px;min-inline-size:40%;height:100px;max-height:50%");
    bounds=style.resolve(3).resolvedConstraints({}, {180.f,80.f});
    CHECK(bounds.min==(Size{72,40}) && bounds.max==bounds.min);
    CHECK(throws([&]{style.inlineStyle(3,"width:-1%");}));
    style.inlineStyle(3,"width:40px");CHECK(!style.resolve(3).percentages.width);
    style.inlineStyle(3,"width:var(--missing);height:0%");
    CHECK(!style.resolve(3).percentages.width && style.resolve(3).percentages.height==0.f);
    CHECK(style.resolve(3).resolvedConstraints({}, {180.f,80.f}).min.height==0);
    style.inlineStyle(3,"width:inherit");
    CHECK(style.resolve(3).percentages.width==.5f);
  }

  void cssFontRelativeLengths() {
    using namespace ladybyte::ui;using ladybyte::core::RichText;using ladybyte::core::InlineTag;
    ios_detail::StyleTree style([](const std::string&) {
      return R"css(:root {font-size:2rem;padding:1rem}
        @layer base,theme;
        @layer base {#card{font-size:1.5em}}
        @layer theme {#card {font-size:2em;font-size:revert-layer}}
        #card {width:10rem;height:6em;padding:1em .5rem;gap:.5em;--radius:.5rem;
               border:.1em solid red;border-radius:var(--radius);outline-offset:-.25em;
               direction:rtl;margin-inline-start:.5em}
        #card > Label {font-size:80%;padding:1rem}
        Panel#card::before {content:"";padding:.25em;width:2rem;border-radius:.25rem}
        P {font-size:20px} strong {font-size:1.5em}
        .important {font-size:var(--size) !important;--size:2em})css";
    },{},{"app://relative.css"},8.f);
    style.add(1,Type::Panel,8.f);style.add(2,Type::Panel);style.add(3,Type::Label,13.f);
    style.add(4,Type::P);style.place(2,1);style.place(3,2);style.place(4,2);style.identity(2,"card");
    CHECK(style.resolve(1).fontSize==16 && style.resolve(1).resolvedPadding().left==16);
    auto card=style.resolve(2);
    CHECK(card.fontSize==24 && card.width==160 && card.height==144);
    CHECK(card.padding==(Insets{8,24,8,24}) && card.gap==12);
    CHECK(std::abs(ios_detail::uniformBorder(card).width-2.4f)<.001f);
    CHECK(card.frame.offset==-6 && card.resolvedMargin().right==12);
    CHECK(card.generatedText[0].padding.left==6 && card.generatedText[0].limits.min.width==32);
    CHECK(std::abs(*style.resolve(3).fontSize-19.2f)<.001f);
    style.inlineStyle(1,"font-size:20px");card=style.resolve(2);
    CHECK(card.fontSize==30 && card.width==200 && card.height==180);
    CHECK(card.padding==(Insets{10,30,10,30}) && card.generatedText[0].limits.min.width==40);
    style.classes(2,"important");style.inlineStyle(2,"font-size:.5rem");
    CHECK(style.resolve(2).fontSize==40 && style.resolve(2).gap==20);
    style.classes(2,"");style.inlineStyle(2,"all:unset;padding:1em");
    CHECK(style.resolve(2).fontSize==20 && style.resolve(2).resolvedPadding().left==20);
    CHECK(throws([&]{style.inlineStyle(2,"width:-50%");}));
    CHECK(style.resolve(2).resolvedPadding().left==20);
    style.inlineStyle(2,"");
    auto rich=RichText::mark(InlineTag::Strong,
      RichText::mark(InlineTag::Span,RichText::text("Word"),{{"style","font-size:80%"}}));
    style.richText(4,&rich);
    auto runs=rich.runs(true,style.richResolver(4,{20.f,false,false},rich));
    CHECK(!runs.empty() && std::abs(runs.front().style.scale-1.2f)<.001f);
    rich=RichText::mark(InlineTag::Span,RichText::text("Word"),{{"style","font-size:1.5rem"}});
    style.richText(4,&rich);runs=rich.runs(true,style.richResolver(4,{20.f,false,false},rich));
    CHECK(!runs.empty() && std::abs(runs.front().style.scale-1.5f)<.001f);
    style.inlineStyle(1,"font-size:24px");
    runs=rich.runs(true,style.richResolver(4,{20.f,false,false},rich));
    CHECK(!runs.empty() && std::abs(runs.front().style.scale-1.8f)<.001f);
  }

  void cssProjection() {
    using namespace ladybyte::ui::ios_detail;
    using ladybyte::ui::Color;
    std::map<std::string,std::string> files{

      {"app://styles/base.css", R"(:root { color: #1b1717; font-size: 15px; }
        panel { gap: 8px; padding: 4px; }
        button { color: blue; }
      )"},
      {"app://styles/component.css", R"(.inner { color: green; font-weight: bold; }
        button { width: 120px; }
      )"},
      {"app://styles/cycle.css", R"(@import "cycle.css";)"},
      {"app://styles/unsafe.css", R"(@import "https://example.com/file.css";)"},
      {"app://styles/invalid.css", "button { width: -2px; }"}
    };
    // Valid hex, including alpha and short forms, is parsed by the extracted
    // native evaluator, not by a second UIKit-specific CSS grammar.
    files["app://styles/main.css"] = R"(@import "base.css";
      button { color: red; padding: 1px 2px 3px 4px; background: #EDEBDD; }
      .hot { color: #810100; }
      #choice { color: #630000; border: 1px solid currentColor; border-radius: 6px; }
      @media (prefers-color-scheme: dark) { button { color: white; } }
      button:hover { color: blue; }
      .background { background-image: url(app://images/a.png); --theme: red; }
    )";
    // The existing browser packager uses app:// and builtin:// resource URIs.
    std::vector<std::string> warnings;
    StyleTree style([&](const std::string& uri) { return files.at(uri); },
      [&](const std::string& warning) { warnings.push_back(warning); }, {"app://styles/main.css"});
    style.add(1, Type::Panel);
    style.add(2, Type::Button);
    style.add(3, Type::Label);
    style.place(2, 1);
    style.place(3, 1);
    CHECK(style.resolve(1).gap == 8);
    CHECK(style.resolve(1).padding == (Insets{4,4,4,4}));
    CHECK(style.resolve(3).foreground == (Color{27,23,23}));
    CHECK(!style.resolve(3).padding && style.resolve(3).fontSize == 15);
    CHECK(style.resolve(2).foreground == (Color{255,0,0}));
    CHECK(style.resolve(2).background == (Color{237,235,221}));
    CHECK(style.resolve(2).padding == (Insets{4,1,2,3}));
    style.classes(2, "hot inner");
    CHECK(style.resolve(2).foreground == (Color{129,1,0}));
    style.identity(2, "choice");
    auto resolved = style.resolve(2);
    CHECK(resolved.foreground == (Color{99,0,0}));
    auto border = uniformBorder(resolved);
    CHECK(border.width == 1 && border.radius == 6 && border.color == resolved.foreground && !border.mixedSides);
    style.inlineStyle(2, "color:#fff8; margin:4px 2px; width:150px; font-size:19px;");
    resolved = style.resolve(2);
    CHECK(resolved.foreground == (Color{255,255,255,136}));
    CHECK(resolved.width == 150 && resolved.fontSize == 19 && resolved.margin == (Insets{2,4,2,4}));
    CHECK(uniformBorder(resolved).color == resolved.foreground);
    style.inlineStyle(2, "width:1in; height:6pc; padding:3pt; font-size:12pt; border:1.5pt solid red");
    const auto physical=style.resolve(2);
    CHECK(physical.width == 96 && physical.height == 96 && physical.fontSize == 16);
    CHECK(physical.padding == (Insets{4,4,4,4}));
    CHECK(uniformBorder(physical).width == 2);
    CHECK(throws([&] { style.inlineStyle(2, "width:-50%"); }));
    CHECK(style.resolve(2) == physical);
    style.inlineStyle(2, "color:#fff8; margin:4px 2px; width:150px; font-size:19px;");
    CHECK(throws([&] { style.inlineStyle(2, "width:-1px"); }));
    CHECK(style.resolve(2) == resolved);
    CHECK(throws([&] { style.validateInline("color:red;} button {color:blue"); }));
    style.inlineStyle(2, "");
    CHECK(style.resolve(2).foreground == (Color{99,0,0}) && !style.resolve(2).width);
    style.boundary(1, true);
    style.scoped(1, "app://styles/component.css");
    CHECK(style.resolve(2).width == 120 && style.resolve(2).bold == true);
    style.boundary(2, true);
    CHECK(!style.resolve(2).width && !style.resolve(2).bold);
    style.boundary(2, false);
    CHECK(style.resolve(2).width == 120);
    style.inlineStyle(2, "border:2px dashed red; border-radius:2px 4px; outline:1px solid blue");
    border = uniformBorder(style.resolve(2));
    CHECK(border.mixedSides && border.mixedCorners && border.outline);
    style.inlineStyle(2, "border: none; border-radius:0");
    CHECK(uniformBorder(style.resolve(2)).width == 0);
    CHECK(!style.global("app://styles/main.css"));
    CHECK(throws([&] { style.global("app://styles/cycle.css"); }));
    CHECK(throws([&] { style.global("app://styles/unsafe.css"); }));
    CHECK(throws([&] { style.global("app://styles/invalid.css"); }));
    CHECK(!warnings.empty()); // Unsupported image warns; unprovided media preference is nonmatching, not an unsupported rule.
    style.reset();
    style.add(4, Type::Label);
    CHECK(style.resolve(4).foreground == (Color{27,23,23}));
    CHECK(!style.resolve(4).width);
  }

  void cssSelectorLists() {
    using namespace ladybyte::ui::ios_detail;
    using namespace ladybyte::ui;
    const auto list=detail::parseSelector("Button.hot, #save");
    CHECK(list.matchingRank(Type::Button,"other",{"hot"},false)==(detail::Specificity{0,1,1}));
    CHECK(list.matchingRank(Type::Button,"save",{"hot"},false)==(detail::Specificity{1,0,0}));
    CHECK(!list.matches(Type::Label,"other",{"hot"},false));
    const auto chain=detail::parseSelector("Button.hot:focus:focus-visible");
    State state;state.focused=true;state.focusVisible=true;
    CHECK(chain.matchingRank(Type::Button,"",{"hot"},false,state)==(detail::Specificity{0,3,1}));
    CHECK(!chain.matches(Type::Button,"",{"hot"},false));
    const auto inlineList=detail::parseSelector("strong.word, span.word#key");
    CHECK(inlineList.matchingInlineRank(ladybyte::core::InlineTag::Span,"key",{"word"})==(detail::Specificity{1,1,1}));
    CHECK(!inlineList.matchesInline(ladybyte::core::InlineTag::Span,"other",{"word"}));
    StyleTree style([](const std::string&) { return
      "Button.hot, #missing {color:red;} .hot.active {color:green;} "
      "#save {background-color:blue;} .hot.hot.hot.hot.hot.hot.hot.hot.hot.hot.hot {background-color:red;} "
      "Button#save.hot,#missing2 {padding:7px;} #save {padding:4px;}";}, {}, {"app://selectors.css"});
    style.add(1,Type::Panel);style.add(2,Type::Button);style.place(2,1);
    style.identity(2,"save");style.classes(2,"hot active");
    auto result=style.resolve(2);
    CHECK(result.foreground==(Color{0,128,0}));
    CHECK(result.background==(Color{0,0,255}));
    CHECK(result.resolvedPadding().left==7);
    style.boundary(2,true);
    style.scopedInline(2,"#save,Button.hot {color:blue;}");
    CHECK(style.resolve(2).foreground==(Color{0,0,255}));
    style.identity(2,"another");
    CHECK(style.resolve(2).foreground==(Color{0,128,0}));
    style.classes(2,"hot");
    CHECK(style.resolve(2).foreground==(Color{0,0,255}));
    CHECK(throws([]{detail::parseSelector("Button,");}));
    CHECK(throws([]{detail::parseSelector("Button > + .hot");}));
  }

  void cssTreeSelectorMatching() {
    using namespace ladybyte::ui::detail;
    SelectorNode root{.type=Type::Panel,.id="root",.root=true};
    SelectorNode scope{.type=Type::Panel,.classes={"scope"},.parent=&root};
    SelectorNode first{.type=Type::Button,.classes={"trigger"},.parent=&scope};
    SelectorNode middle{.type=Type::Label,.parent=&scope,.previousSibling=&first};
    SelectorNode panel{.type=Type::Panel,.parent=&scope,.previousSibling=&middle};
    SelectorNode button{.type=Type::Button,.id="save",.classes={"hot"},.parent=&panel};
    SelectorNode span{.inlineTag=ladybyte::core::InlineTag::Span,.classes={"mark"},.parent=&button};
    SelectorLookup lookup=[](SelectorKey key){return *static_cast<const SelectorNode*>(key);};
    auto match=[&](std::string_view selector, SelectorKey target, SelectorKey boundary=nullptr){
      return parseSelector(selector).matchingTreeRank(target,lookup,boundary);
    };
    CHECK(match("Panel.scope Button.hot",&button)==Specificity({0,2,2}));
    CHECK(!match("Panel.scope > Button.hot",&button));
    CHECK(match(".scope > Panel > Button#save",&button)==Specificity({1,1,2}));
    CHECK(match("Button.trigger + Label",&middle)==Specificity({0,1,2}));
    CHECK(!match("Button.trigger + Panel",&panel));
    CHECK(match("Button.trigger ~ Panel > Button",&button)==Specificity({0,1,3}));
    CHECK(match("Panel.scope > Panel Button > span.mark",&span)==Specificity({0,2,4}));
    // Backtrack to an earlier matching ancestor when the nearest
    // candidate cannot satisfy the child selector on its left.
    SelectorNode far{.type=Type::Panel,.classes={"candidate"},.parent=&scope};
    SelectorNode intervening{.type=Type::Panel,.parent=&far};
    SelectorNode near{.type=Type::Panel,.classes={"candidate"},.parent=&intervening};
    SelectorNode leaf{.type=Type::Button,.parent=&near};
    CHECK(match(".scope > .candidate Button",&leaf)==Specificity({0,2,1}));
    CHECK(!match(".scope > .candidate > Button",&leaf));
    CHECK(!match("#root Button",&leaf,&scope));

    CHECK(!match("#root Button",&button,&scope));
    CHECK(match(":scope Button",&button,&scope)==Specificity({0,1,1}));
    // Standard @scope anchors :scope independently of the component's
    // retained traversal boundary; explicit ancestors may precede it.
    CHECK(parseSelector("#root :scope Button").matchingScopedTreeRank(&button,lookup,&panel)==Specificity({1,1,1}));
    CHECK(!parseSelector("#root :scope Button").matchingScopedTreeRank(&button,lookup,&panel,&scope));
    CHECK(parseSelector(".scope :scope Button").matchingScopedTreeRank(&button,lookup,&panel,&scope)==Specificity({0,2,1}));
    CHECK(parseSelector(":scope").matchingScopedTreeRank(&span,lookup,&span)==Specificity({0,1,0}));
    CHECK(!parseSelector(":scope").matchingScopedTreeRank(&span,lookup,&button));
    CHECK(match("#missing Button, .scope Button.hot",&button)==Specificity({0,2,1}));
    CHECK(match("#root Button, .scope Button.hot",&button)==Specificity({1,0,1}));
    CHECK(!match("Button.trigger + Label",&panel));
    panel.previousSibling=&first;
    CHECK(match("Button.trigger + Panel",&panel));
    CHECK(!match("Button.trigger + Label",&panel));
    for (auto invalid: {"> Button", "Button >", "Button + + Panel", "Button,,Label", "Button||Label", "Button/**/Label", "Button:has(>)"}) {
      bool rejected=false;try{(void)parseSelector(invalid);}catch(const std::invalid_argument&){rejected=true;}CHECK(rejected);
    }
  }

  void cssTreeStyleProjection() {
    using namespace ladybyte;
    ios_detail::StyleTree style([](const std::string&) {
      return "Panel.group > Button {padding:7px;} Panel.group Button {color:blue;}"
             ".trigger + Label {background:red;} .trigger ~ Panel > Button {margin:4px;}"
             "Panel.group > p strong + span.word {color:#123456;font-size:30px;}";
    }, {}, {"app://selectors.css"});
    style.add(1,Type::Panel);style.identity(1,"outer");
    style.add(2,Type::Panel);style.classes(2,"group");style.place(2,1,0);
    style.add(3,Type::Button);style.classes(3,"trigger");style.place(3,2,0);
    style.add(4,Type::Label);style.place(4,2,1);
    style.add(5,Type::Panel);style.place(5,2,2);
    style.add(6,Type::Button);style.identity(6,"target");style.place(6,5,0);
    CHECK(style.resolve(3).resolvedPadding().left==7);
    CHECK(style.resolve(4).background==(Color{255,0,0}));
    CHECK(style.resolve(6).resolvedMargin().left==4);
    CHECK(style.requiresSiblingRefresh());
    style.boundary(2,true);
    style.scopedInline(2,":scope Button {border-radius:12px;} #outer #target {color:red;}");
    CHECK(style.resolve(6).frame.corners[0]==12.f);
    CHECK(style.resolve(6).foreground==(Color{0,0,255}));
    style.classes(3,"other");CHECK(!style.resolve(4).background);
    CHECK(style.resolve(6).resolvedMargin().left==0);
    style.classes(3,"trigger");style.place(3,2,2);
    CHECK(!style.resolve(4).background);
    CHECK(style.resolve(6).resolvedMargin().left==0);
    style.place(3,2,0);CHECK(style.resolve(4).background==(Color{255,0,0}));
    style.remove(3);CHECK(!style.resolve(4).background);
    style.add(7,Type::P);style.place(7,2,2);
    using core::RichText;using core::InlineTag;
    const auto rich=RichText::join(RichText::mark(InlineTag::Strong,RichText::text("prior")),
      " text ",RichText::mark(InlineTag::Span,RichText::text("target"),{{"class","word"}}));
    const auto runs=rich.runs(true,style.richResolver(7,{14.f,false,false},rich));
    CHECK(runs.back().style.foreground==(core::InlineColor{0x12,0x34,0x56,255}));
    CHECK(runs.back().style.scale==30.f/14.f);
  }

  void cssStructuralSelectors() {
    using namespace ladybyte;
    using namespace detail;
    SelectorNode node{.type=Type::Button,.structure={3,4,2,1,true}};
    SelectorLookup lookup=[](SelectorKey key){return *static_cast<const SelectorNode*>(key);};
    auto match=[&](std::string_view selector){return parseSelector(selector).matchingTreeRank(&node,lookup);};
    for(auto selector: {"Button:nth-child(odd)","Button:nth-child(2n+1)","Button:nth-child(+n - 2)",
        "Button:nth-child(-n + 3)","Button:nth-child(3)","Button:nth-last-child(even)",
        "Button:nth-of-type(2)","Button:nth-last-of-type(1)","Button:last-of-type","Button:empty",
        "Button:nth-child(n/**/+1)","Button:nth-child(+/**/n)","Button:nth-child(2\\6e-1)","Button:nth-child(\\6f dd)","Button:nth-child(2N - 1)","Button:nth-child(n - 2147483648)"})
      CHECK(match(selector));
    for(auto selector: {"Button:first-child","Button:last-child","Button:only-child","Button:only-of-type",
        "Button:first-of-type","Button:nth-child(0)","Button:nth-child(-1)","Button:nth-child(-n+2)",
        "Button:nth-last-child(odd)","Button:nth-of-type(3)","Button:nth-child(3n+1)"})
      CHECK(!match(selector));
    for(auto selector: {"Button:nth-child()","Button:nth-child(n + -1)","Button:nth-child(2 n)",
        "Button:nth-child(2/**/n)","Button:nth-child(1.0)","Button:nth-child(1e2)","Button:nth-child(+-1)",
        "Button:nth-child(n 1)","Button:nth-child(2147483648)","Button:nth-of-type(odd of .x)",
        "Button:first-child()","Button:empty(1)","Button:nth-child(2n+1","Button:nth-child (2n+1)","Button:nth-child(+/**/2)","Button:nth-child(\\32 n)","Button:nth-child(n\\2b 1)"})
      CHECK(throws([&]{parseSelector(selector);}));
    CHECK(match("Button:nth-child(3),#absent")==Specificity({0,1,1}));
    node.structure.empty=false;CHECK(!match("Button:empty"));

    ios_detail::StyleTree style([](const std::string&) {
      return "Panel > Button:nth-of-type(2) {color:red;} Panel > :nth-child(2) {padding:8px;}"
        "Panel > Button:last-child {margin:9px;} Label:empty {background:blue;}"
        "Panel.empty-parent:empty + Label {color:green;} p > strong + span:nth-child(2) {color:#123456;}";
    },{},{"app://structural.css"});
    style.add(1,Type::Panel);style.add(2,Type::Button);style.place(2,1,0);
    style.add(3,Type::Label);style.place(3,1,1);
    style.add(4,Type::Button);style.place(4,1,2);
    CHECK(style.resolve(4).foreground==(Color{255,0,0}));
    CHECK(style.resolve(3).resolvedPadding().left==8);
    CHECK(style.resolve(4).resolvedMargin().left==9);
    CHECK(style.resolve(3).background==(Color{0,0,255}));
    style.authoredText(3,true);CHECK(!style.resolve(3).background);
    style.place(4,1,0);CHECK(style.resolve(2).foreground==(Color{255,0,0}));
    CHECK(style.resolve(2).resolvedPadding().left==8);
    style.remove(4);CHECK(!style.resolve(2).foreground);
    style.add(5,Type::Panel);style.classes(5,"empty-parent");style.place(5,1,0);
    style.add(6,Type::Label);style.place(6,1,1);
    CHECK(style.resolve(6).foreground==(Color{0,128,0}));
    style.add(7,Type::Label);style.place(7,5,0);
    CHECK(!style.resolve(6).foreground);
    style.remove(7);CHECK(style.resolve(6).foreground==(Color{0,128,0}));
    style.add(8,Type::P);style.place(8,1,3);
    auto rich=core::RichText::join(core::RichText::mark(core::InlineTag::Strong,core::RichText::text("A")),
      " text ",core::RichText::mark(core::InlineTag::Span,core::RichText::text("B")));
    auto runs=rich.runs(true,style.richResolver(8,{14.f,false,false},rich));
    CHECK(runs.back().style.foreground==(core::InlineColor{0x12,0x34,0x56,255}));
  }

  void cssOpenSelectors() {
    using namespace ladybyte::ui;
    ios_detail::StyleTree style([](const std::string&) {
      return "ComboBox:open {border-radius:11px;} ComboBox:open + Label {padding:19px;}"
             "Select:open {border-radius:13px;} Details:open {padding:7px;}"
             "Popup:popover-open {padding:12px;} Popup:open {padding:99px;}"
             "Dialog:open {padding:17px;} Dialog[open] {border-radius:21px;}"
             "Dialog:modal {border-radius:23px;} Portal:popover-open {padding:99px;}";
    },{},{"app://open-state.css"});
    style.add(1,Type::Panel);style.add(2,Type::ComboBox);style.add(3,Type::Label);
    style.add(4,Type::Select);style.add(5,Type::Details);style.add(6,Type::Popup);
    style.add(7,Type::Dialog);style.add(8,Type::Portal);
    for(int id=2;id<=5;++id)style.place(id,1,id-2);
    style.place(6,5,0);style.place(7,1,4);style.place(8,1,5);
    style.attributeFlag(6,"visible",false);style.attributeFlag(7,"visible",false);
    CHECK(style.requiresControlStateRefresh());
    CHECK(style.resolve(2).frame.corners[0]!=11);
    CHECK(style.resolve(5).resolvedPadding().left!=7);
    CHECK(style.resolve(6).resolvedPadding().left!=12);
    CHECK(style.resolve(7).resolvedPadding().left!=17);
    CHECK(style.resolve(8).resolvedPadding().left!=99);
    style.attributeFlag(2,"pickerOpen",true);
    CHECK(style.resolve(2).frame.corners[0]==11);
    CHECK(style.resolve(3).resolvedPadding().left==19);
    style.attributeFlag(1,"enabled",false);
    CHECK(style.resolve(2).frame.corners[0]!=11);
    style.attributeFlag(2,"pickerOpen",false);style.attributeFlag(1,"enabled",true);
    CHECK(style.resolve(3).resolvedPadding().left!=19);
    style.attributeFlag(4,"pickerOpen",true);CHECK(style.resolve(4).frame.corners[0]==13);
    style.attributeFlag(4,"pickerOpen",false);CHECK(style.resolve(4).frame.corners[0]!=13);
    style.attributeFlag(5,"open",true);CHECK(style.resolve(5).resolvedPadding().left==7);
    style.attributeFlag(6,"visible",true);CHECK(style.resolve(6).resolvedPadding().left==12);
    style.attributeFlag(5,"open",false);CHECK(style.resolve(6).resolvedPadding().left!=12);
    style.attributeFlag(6,"visible",false);
    style.attributeFlag(7,"visible",true);CHECK(style.resolve(7).resolvedPadding().left==17);
    CHECK(style.resolve(7).frame.corners[0]==21);
    style.attributeFlag(7,"modal",true);CHECK(style.resolve(7).frame.corners[0]==23);
    style.attributeFlag(7,"visible",false);CHECK(style.resolve(7).resolvedPadding().left!=17);
    CHECK(style.resolve(7).frame.corners[0]!=23);
  }

  void cssValiditySelectors() {
    using namespace ladybyte::ui;
    ios_detail::StyleTree style([](const std::string&) {
      return "TextInput:valid {padding:7px;} TextInput:invalid {padding:9px;}"
             "TextInput:invalid + Label {padding:17px;} Panel:has(> TextInput:invalid) {padding:19px;}"
             "Label:valid, Label:invalid {border-radius:99px;}";
    },{},{ "app://validity.css"});
    style.add(1,Type::Panel);style.add(2,Type::TextInput);style.add(3,Type::Label);
    style.place(2,1,0);style.place(3,1,1);
    CHECK(style.resolve(2).resolvedPadding().left==7);
    CHECK(style.editorState(2,"validationState","",static_cast<int>(ValidationState::Invalid)));
    CHECK(style.resolve(2).resolvedPadding().left==9);
    CHECK(style.resolve(3).resolvedPadding().left==17);
    CHECK(style.resolve(1).resolvedPadding().left==19);
    CHECK(style.resolve(3).frame.corners[0]!=99);
    style.attributeFlag(1,"enabled",false);
    CHECK(style.resolve(2).resolvedPadding().left!=9);
    CHECK(style.resolve(2).resolvedPadding().left!=7);
    style.attributeFlag(1,"enabled",true);
    style.editorState(2,"readOnly","",1);
    CHECK(style.resolve(2).resolvedPadding().left!=9);
    style.editorState(2,"readOnly","",0);
    CHECK(style.resolve(2).resolvedPadding().left==9);
    style.editorState(2,"validationState","",static_cast<int>(ValidationState::Unknown));
    CHECK(style.resolve(2).resolvedPadding().left!=9);
    CHECK(style.resolve(2).resolvedPadding().left!=7);
    ios_detail::StyleTree aggregate([](const std::string&) {
      return "Form:valid {padding:7px;} Form:invalid {padding:9px;}"
             "Fieldset:valid {border-radius:11px;} Fieldset:invalid {border-radius:13px;}";
    },{},{"app://aggregate.css"});
    aggregate.add(1,Type::Panel);aggregate.add(2,Type::Form);aggregate.add(3,Type::Fieldset);
    aggregate.add(4,Type::TextInput);aggregate.add(5,Type::TextArea);
    aggregate.place(2,1);aggregate.place(3,2);aggregate.place(4,3);aggregate.place(5,2);
    CHECK(aggregate.requiresSiblingRefresh()&&aggregate.requiresFunctionalRefresh());
    aggregate.editorState(4,"validationState","",static_cast<int>(ValidationState::Invalid));
    CHECK(aggregate.resolve(2).resolvedPadding().left==9);
    CHECK(aggregate.resolve(3).frame.corners[0]==13);
    aggregate.editorState(5,"validationState","",static_cast<int>(ValidationState::Unknown));
    CHECK(aggregate.resolve(2).resolvedPadding().left==9);
    aggregate.attributeFlag(3,"enabled",false);
    CHECK(aggregate.resolve(3).frame.corners[0]==11);
    CHECK(aggregate.resolve(2).resolvedPadding().left!=9);
    CHECK(aggregate.resolve(2).resolvedPadding().left!=7);
    aggregate.attributeFlag(3,"enabled",true);
    aggregate.place(4,1);
    CHECK(aggregate.resolve(3).frame.corners[0]==11);
    aggregate.editorState(5,"validationState","",static_cast<int>(ValidationState::Valid));
    CHECK(aggregate.resolve(2).resolvedPadding().left==7);
    aggregate.place(4,3);
    CHECK(aggregate.resolve(2).resolvedPadding().left==9);
    aggregate.remove(4);
    CHECK(aggregate.resolve(2).resolvedPadding().left==7);
    Context context;
    auto& root=context.createElement<Panel>();
    auto& input=root.createElement<TextInput>();input.setId("validity-field");
    auto projected=[&]{return views.at(named("validity-field")).numbers.at("validationState");};
    CHECK(projected()==static_cast<int>(ValidationState::Valid));
    input.setRequired(true);
    CHECK(projected()==static_cast<int>(ValidationState::Invalid));
    input.setInputKind(InputKind::Email);
    input.setValue("learner@example.org");
    CHECK(projected()==static_cast<int>(ValidationState::Valid));
    input.setMaxLength(2);
    CHECK(projected()==static_cast<int>(ValidationState::Invalid));
    input.setMaxLength(0);
    int calls=0;bool allowed=false;
    input.setValidator([&](std::string_view){++calls;return allowed;});
    CHECK(calls==0);
    CHECK(projected()==static_cast<int>(ValidationState::Unknown));
    CHECK(!input.checkValidity());
    CHECK(calls==1);
    CHECK(projected()==static_cast<int>(ValidationState::Invalid));
    allowed=true;
    auto id=named("validity-field");
    views.at(id).editorText="next@example.org";
    portable_detail::handleEvent(id,4,0);
    CHECK(calls==2);
    CHECK(projected()==static_cast<int>(ValidationState::Valid));
    input.setValue("bad");
    CHECK(projected()==static_cast<int>(ValidationState::Invalid));
    CHECK(calls==2);
    input.setValue("other@example.org");
    CHECK(projected()==static_cast<int>(ValidationState::Unknown));
    CHECK(input.checkValidity()&&calls==3);
    CHECK(projected()==static_cast<int>(ValidationState::Valid));
  }

  void cssUserValiditySelectors() {
    using namespace ladybyte::ui;
    ios_detail::StyleTree style([](const std::string&) {
      return "TextInput:user-valid {padding:7px;} TextInput:user-invalid {padding:9px;}"
             "Panel:has(> TextInput:user-invalid) {padding:19px;}";
    },{},{"app://user-validity.css"});
    style.add(1,Type::Panel);style.add(2,Type::TextInput);style.place(2,1);
    style.editorState(2,"validationState","",static_cast<int>(ValidationState::Invalid));
    CHECK(style.resolve(2).resolvedPadding().left!=9);
    style.editorState(2,"validationInteracted","",1);
    CHECK(style.resolve(2).resolvedPadding().left==9);
    CHECK(style.resolve(1).resolvedPadding().left==19);
    style.editorState(2,"validationState","",static_cast<int>(ValidationState::Valid));
    CHECK(style.resolve(2).resolvedPadding().left==7);
    style.attributeFlag(1,"enabled",false);
    CHECK(style.resolve(2).resolvedPadding().left!=7);
    style.attributeFlag(1,"enabled",true);
    style.editorState(2,"readOnly","",1);
    CHECK(style.resolve(2).resolvedPadding().left!=7);
    style.editorState(2,"readOnly","",0);
    style.editorState(2,"validationInteracted","",0);
    CHECK(style.resolve(2).resolvedPadding().left!=7);
    Context context;
    auto& form=context.createElement<Form>();
    auto& input=form.createElement<TextInput>();input.setId("user-validity");
    auto& area=form.createElement<TextArea>();area.setId("user-area");
    input.setRequired(true);area.setRequired(true);
    int id=named("user-validity"),aid=named("user-area");
    auto touched=[&](int handle){return views.at(handle).numbers.at("validationInteracted")!=0;};
    CHECK(!touched(id)&&!touched(aid));
    CHECK(!input.checkValidity());
    CHECK(!touched(id));
    CHECK(!form.submit());
    CHECK(touched(id)&&touched(aid));
    input.setValue("silent");
    CHECK(touched(id));
    form.reset();
    CHECK(!touched(id)&&!touched(aid));
    views.at(id).editorText="committed";
    portable_detail::handleEvent(id,4,0);
    CHECK(touched(id)&&!touched(aid));
    form.reset();
    CHECK(!touched(id));
    portable_detail::handleEvent(id,5,0);
    CHECK(touched(id)&&touched(aid));
  }

  void cssFormChoiceSelectors() {
    using namespace ladybyte::ui;
    ios_detail::StyleTree style([](const std::string&) {
      return "Button:default {padding:17px;} RadioButton:indeterminate {padding:19px;} Panel:has(> RadioButton:indeterminate) {border-radius:23px;}";
    },{},{ "app://form-choice.css" });
    style.add(1,Type::Form);style.add(2,Type::Panel);style.add(3,Type::Button);style.add(4,Type::Button);
    style.place(2,1);style.place(3,2);style.place(4,1);
    style.buttonRole(3,ButtonRole::Submit);style.buttonRole(4,ButtonRole::Submit);
    CHECK(style.resolve(3).resolvedPadding().left==17);
    CHECK(style.resolve(4).resolvedPadding().left!=17);
    style.attributeFlag(3,"enabled",false);CHECK(style.resolve(3).resolvedPadding().left==17);
    style.place(4,1,0);CHECK(style.resolve(4).resolvedPadding().left==17);
    style.buttonRole(4,ButtonRole::Action);CHECK(style.resolve(3).resolvedPadding().left==17);
    style.add(5,Type::Panel);style.add(6,Type::RadioButton);style.add(7,Type::RadioButton);style.add(8,Type::RadioButton);
    style.place(6,5);style.place(7,5);style.place(8,5);
    style.radioGroup(6,"one");style.radioGroup(7,"one");style.radioGroup(8,"two");
    CHECK(style.resolve(6).resolvedPadding().left==19);
    CHECK(style.resolve(5).frame.corners[0]==23);
    style.attributeFlag(6,"checked",true);
    CHECK(style.resolve(7).resolvedPadding().left!=19);
    CHECK(style.resolve(8).resolvedPadding().left==19);
    style.radioGroup(6,"two");CHECK(style.resolve(7).resolvedPadding().left==19);CHECK(style.resolve(8).resolvedPadding().left!=19);
    style.remove(6);CHECK(style.resolve(8).resolvedPadding().left==19);
  }

  void cssMixedCheckbox() {
    ios_detail::StyleTree style([](const std::string&) {
      return "CheckBox:indeterminate {padding:19px;} CheckBox[checked]:indeterminate {padding:29px;} CheckBox:checked:indeterminate {padding:99px;}"
             "Panel:has(> CheckBox:indeterminate) {border-radius:23px;} Switch:indeterminate {padding:99px;}";
    },{},{"app://mixed.css"});
    style.add(1,Type::Panel);style.add(2,Type::CheckBox);style.add(3,Type::Switch);
    style.place(2,1);style.place(3,1);
    CHECK(style.attributeFlag(2,"indeterminate",true));
    CHECK(style.resolve(2).resolvedPadding().left==19);CHECK(style.resolve(1).frame.corners[0]==23);
    style.attributeFlag(2,"checked",true);CHECK(style.resolve(2).resolvedPadding().left==29);
    CHECK(style.resolve(3).resolvedPadding().left!=99);
    style.attributeFlag(2,"indeterminate",false);CHECK(style.resolve(2).resolvedPadding().left!=19);
    CHECK(style.resolve(1).frame.corners[0]!=23);
  }

  void cssDefaultCheckedness() {
    ios_detail::StyleTree style([](const std::string&) {
      return "CheckBox:default {padding:17px;} CheckBox:default:checked {padding:23px;} "
        "RadioButton:default {padding:19px;} Panel:has(> RadioButton:default:checked) {border-radius:27px;} Switch:default {padding:99px;}";
    },{},{"app://defaults.css"});
    style.add(1,Type::Panel);style.add(2,Type::CheckBox);style.add(3,Type::RadioButton);style.add(4,Type::Switch);
    style.place(2,1);style.place(3,1);style.place(4,1);
    style.attributeFlag(2,"defaultChecked",true);style.attributeFlag(2,"checked",true);
    CHECK(style.resolve(2).resolvedPadding().left==23);
    style.attributeFlag(2,"checked",false);CHECK(style.resolve(2).resolvedPadding().left==17);
    style.attributeFlag(2,"indeterminate",true);CHECK(style.resolve(2).resolvedPadding().left==17);
    style.attributeFlag(2,"defaultChecked",false);CHECK(style.resolve(2).resolvedPadding().left!=17);
    style.attributeFlag(3,"defaultChecked",true);CHECK(style.resolve(3).resolvedPadding().left==19);
    style.attributeFlag(3,"checked",true);CHECK(style.resolve(1).frame.corners[0]==27);
    style.attributeFlag(3,"defaultChecked",false);CHECK(style.resolve(1).frame.corners[0]!=27);
    CHECK(style.resolve(4).resolvedPadding().left!=99);
    Context context;auto& panel=context.createElement<Panel>();
    auto& check=panel.createElement<CheckBox>("Default",true);check.setId("default-check");
    auto& radio=panel.createElement<RadioButton>("Default",true);radio.setId("default-radio");
    auto cid=named("default-check"),rid=named("default-radio");
    CHECK(views.at(cid).numbers.at("defaultChecked")==1&&views.at(rid).numbers.at("defaultChecked")==1);
    portable_detail::handleEvent(cid,0,0);
    CHECK(!check.checked()&&check.defaultChecked()&&views.at(cid).numbers.at("defaultChecked")==1);
    radio.setChecked(false);CHECK(radio.defaultChecked()&&views.at(rid).numbers.at("defaultChecked")==1);
    radio.setDefaultChecked(false);
    CHECK(!radio.checked()&&!radio.defaultChecked()&&views.at(rid).numbers.at("defaultChecked")==0);
  }

  void cssGeneratedPlainText() {
    ios_detail::StyleTree style([](const std::string&) {
      return "Panel {--prefix:'Open ';} Label::before {content:var(--prefix);color:#006600;} "
        "Label::after {content:' close';} Label:empty::before {content:'Empty';} "
        "Label:empty {border-radius:17px;}";
    },{},{"app://generated.css"});
    style.add(1,Type::Panel);style.add(2,Type::Label);style.add(3,Type::Panel);
    style.place(2,1);style.place(3,1);
    auto result=style.resolve(2);
    CHECK(result.generatedText[0].text=="Empty");
    CHECK(result.generatedText[1].text==" close");
    CHECK(result.generatedText[0].color==std::optional(ladybyte::graphics::Color{0,102,0}));
    CHECK(result.frame.corners[0]==17);
    style.authoredText(2,true);
    CHECK(style.resolve(2).generatedText[0].text=="Open ");
    CHECK(style.resolve(3).generatedText[0].text.empty());
    // Declare the boundary first; boundary changes replace previous sheets.
    style.boundary(2,true);
    style.scopedInline(2,"Label::after {content:none;}");
    CHECK(style.resolve(2).generatedText[1].text.empty());
    auto rich=ladybyte::core::RichText::text("authored rich");
    style.richText(2,&rich);
    CHECK(style.resolve(2).generatedText[0].text=="Open ");
    style.richText(2,nullptr);CHECK(style.resolve(2).generatedText[0].text=="Open ");
    CHECK(throws([&]{style.scopedInline(2,"Label::before {content:counter(x);}");}));
    CHECK(throws([&]{style.scopedInline(2,"CheckBox::before {content:'pending';}");}));
  }

  void cssGeneratedButtonCaption() {
    using namespace ladybyte::ui;
    ios_detail::StyleTree style([](const std::string&) {
      return "Button::before {content:'[ ';color:#116655} Button::after {content:' ✓'} "
        "Button.changed::before {content:'Review: '} Button.clear::before,Button.clear::after {content:none} "
        "Button:empty {border-radius:17px} Panel > Button:only-child {padding:7px}";
    },{},{ "app://generated-button.css" });
    style.add(1,Type::Panel);style.add(2,Type::Button);style.place(2,1);
    auto result=style.resolve(2);
    CHECK(result.generatedText[0].text=="[ ");
    CHECK(result.generatedText[0].color==std::optional(ladybyte::graphics::Color{0x11,0x66,0x55}));
    CHECK(result.generatedText[1].text==" ✓");
    CHECK(result.frame.corners[0]==17);
    CHECK(result.resolvedPadding().left==7);
    style.authoredText(2,true);
    CHECK(style.resolve(2).frame.corners[0]!=17);
    style.classes(2,"changed");
    CHECK(style.resolve(2).generatedText[0].text=="Review: ");
    style.classes(2,"clear");
    CHECK(!style.resolve(2).generatedText[0].present);
    CHECK(!style.resolve(2).generatedText[1].present);
    CHECK(style.resolve(2).resolvedPadding().left==7);
    CHECK(throws([&]{style.scopedInline(2,"Button::before {content:'x';width:10px;}");}));
  }

  void cssPlaceholderColor() {
    using namespace ladybyte::ui;
    using ladybyte::graphics::Color;
    ios_detail::StyleTree style([](const std::string&) {
      return "Panel {--hint:#116655} TextInput,TextArea {color:#123456;placeholder-color:#778899} "
        "TextInput::placeholder {color:var(--hint)} TextArea::placeholder {color:#806020} "
        "TextInput:placeholder-shown::placeholder {color:#992233} "
        "TextInput.active::placeholder {color:currentColor} TextInput.invalid::placeholder {color:var(--missing)}";
    },{},{ "app://placeholder.css" });
    style.add(1,Type::Panel);style.add(2,Type::TextInput);style.add(3,Type::TextArea);style.place(2,1);style.place(3,1);
    style.editorState(2,"placeholder","Username",0);
    CHECK(style.resolve(2).placeholder==std::optional(Color{0x99,0x22,0x33}));
    CHECK(style.resolve(2).foreground==std::optional(Color{0x12,0x34,0x56}));
    CHECK(!style.resolve(2).placeholderFromText);
    CHECK(style.resolve(3).placeholder==std::optional(Color{0x80,0x60,0x20}));
    style.editorState(2,"displayedEmpty","",0);
    CHECK(style.resolve(2).placeholder==std::optional(Color{0x11,0x66,0x55}));
    style.classes(2,"active");
    CHECK(style.resolve(2).placeholderFromText);
    CHECK(!style.resolve(2).placeholder);
    CHECK(style.resolve(2).foreground==std::optional(Color{0x12,0x34,0x56}));
    style.classes(2,"invalid");CHECK(style.resolve(2).placeholderFromText);
    style.classes(2,"");CHECK(!style.resolve(2).placeholderFromText);
    style.boundary(3,true);style.scopedInline(3,":scope::placeholder {color:#123987}");
    CHECK(style.resolve(3).placeholder==std::optional(Color{0x12,0x39,0x87}));
    CHECK(style.resolve(2).placeholder==std::optional(Color{0x11,0x66,0x55}));
    CHECK(throws([&]{style.scopedInline(3,"TextArea::placeholder {content:'x'}");}));
    CHECK(throws([&]{style.scopedInline(3,"Label::placeholder {color:red}");}));
  }

  void cssListMarkerColor() {
    using namespace ladybyte::ui;using ladybyte::graphics::Color;
    ios_detail::StyleTree style([](const std::string&) {
      return "Ol {--ink:#116655;list-style-type:decimal;color:#123456} "
        "Li::marker {color:var(--ink)} Li:first-child::marker {color:#992233} "
        "Li.active::marker {color:currentColor} Li.invalid::marker {color:var(--missing)}";
    },{},{ "app://marker.css" });
    style.add(1,Type::Ol);style.add(2,Type::Li);style.add(3,Type::Li);style.add(4,Type::Label);
    style.place(2,1,0);style.place(3,1,1);style.place(4,2,0);
    CHECK(style.resolve(2).markerColor==std::optional(Color{0x99,0x22,0x33}));
    CHECK(style.resolve(3).markerColor==std::optional(Color{0x11,0x66,0x55}));
    CHECK(style.resolve(4).foreground==std::optional(Color{0x12,0x34,0x56}));
    CHECK(!style.resolve(4).markerColor);
    style.place(3,1,0);
    CHECK(style.resolve(3).markerColor==std::optional(Color{0x99,0x22,0x33}));
    CHECK(style.resolve(2).markerColor==std::optional(Color{0x11,0x66,0x55}));
    style.classes(2,"active");CHECK(!style.resolve(2).markerColor);
    style.classes(2,"invalid");CHECK(!style.resolve(2).markerColor);
    style.classes(2,"");CHECK(style.resolve(2).markerColor==std::optional(Color{0x11,0x66,0x55}));
    style.boundary(2,true);style.scopedInline(2,":scope::marker {color:#123987}");
    CHECK(style.resolve(2).markerColor==std::optional(Color{0x12,0x39,0x87}));
    CHECK(style.resolve(3).markerColor==std::optional(Color{0x99,0x22,0x33}));
    CHECK(throws([&]{style.scopedInline(2,"Li::marker {content:'x'}");}));
  }

  void cssModalBackdrop() {
    using namespace ladybyte::ui;using ladybyte::graphics::Color;
    ios_detail::StyleTree style([](const std::string&) {
      return "Panel {--scrim:red} Dialog {background-color:#edebdd} "
        "Dialog:modal::backdrop {--scrim:#12345680;background-color:var(--scrim)} "
        "Dialog#second:modal::backdrop {background-color:#81010055} "
        "Dialog.clear::backdrop {background-color:transparent}";
    },{},{ "app://backdrop.css" });
    style.add(1,Type::Panel);style.add(2,Type::Dialog);style.add(3,Type::Dialog);style.place(2,1);style.place(3,1);
    style.identity(3,"second");
    CHECK(!style.resolve(2).backdropColor);
    style.attributeFlag(2,"visible",true);style.attributeFlag(2,"modal",true);
    CHECK(style.resolve(2).backdropColor==std::optional(Color{0x12,0x34,0x56,0x80}));
    CHECK(style.resolve(2).background==std::optional(Color{0xed,0xeb,0xdd}));
    CHECK(!style.resolve(3).backdropColor);
    style.attributeFlag(3,"visible",true);style.attributeFlag(3,"modal",true);
    CHECK(style.resolve(3).backdropColor==std::optional(Color{0x81,1,0,0x55}));
    style.classes(2,"clear");
    CHECK(style.resolve(2).backdropColor==std::optional(Color{0,0,0,0}));
    style.classes(2,"");style.attributeFlag(2,"visible",false);
    CHECK(!style.resolve(2).backdropColor);
    style.boundary(3,true);style.scopedInline(3,":scope::backdrop {background-color:#abcdef}");
    CHECK(style.resolve(3).backdropColor==std::optional(Color{0x81,1,0,0x55}));
    style.scopedInline(3,":scope#second:modal::backdrop {background-color:#abcdef}");
    CHECK(style.resolve(3).backdropColor==std::optional(Color{0xab,0xcd,0xef}));
    CHECK(throws([&]{style.scopedInline(3,"Dialog::backdrop {width:20px}");}));
    CHECK(throws([&]{style.scopedInline(3,"Popup::backdrop {background-color:red}");}));
  }

  void cssImportantPriority() {
    using namespace ladybyte::ui;using ladybyte::graphics::Color;
    using ladybyte::core::RichText;using ladybyte::core::InlineTag;using ladybyte::core::InlineColor;
    ios_detail::StyleTree style([](const std::string&) {
      return "Panel {color:green !important} Label {color:blue} "
        "Button {color:#116655 !important;padding:8px !important;direction:rtl !important;border:2px solid red !important} "
        "#target {color:#123456;padding-left:99px;direction:ltr;border-left-color:blue} "
        "#target.hot {color:#992233 !important;padding-inline-start:13px !important} "
        "Button::before {content:'A' !important;color:red !important} #target::before {content:'B';color:blue} "
        "Strong {color:#116655 !important} Strong#word {color:blue}";
    },{},{ "app://important.css" });
    style.add(1,Type::Panel);style.add(2,Type::Button);style.add(3,Type::Label);style.add(4,Type::P);
    style.place(2,1);style.place(3,1);style.place(4,1);style.identity(2,"target");
    style.inlineStyle(2,"color:#810100;padding-left:77px;direction:ltr");
    auto result=style.resolve(2);
    CHECK(result.foreground==std::optional(Color{0x11,0x66,0x55}));
    CHECK(result.resolvedPadding().left==8&&result.resolvedPadding().right==8);
    CHECK(result.direction==Direction::RightToLeft);
    CHECK(result.frame.sides[0].color==std::optional(Color{255,0,0}));
    CHECK(result.generatedText[0].text=="A");CHECK(result.generatedText[0].color==std::optional(Color{255,0,0}));
    CHECK(style.resolve(3).foreground==std::optional(Color{0,0,255}));
    style.classes(2,"hot");result=style.resolve(2);
    CHECK(result.foreground==std::optional(Color{0x99,0x22,0x33}));
    CHECK(result.resolvedPadding().left==8&&result.resolvedPadding().right==13);
    style.boundary(2,true);style.scopedInline(2,":scope#target.hot {color:#345678 !important}");
    CHECK(style.resolve(2).foreground==std::optional(Color{0x34,0x56,0x78}));
    style.inlineStyle(2,"color:#abcdef !important;padding-left:17px !important;direction:ltr !important;border-left-color:#123456 !important");
    result=style.resolve(2);
    CHECK(result.foreground==std::optional(Color{0xab,0xcd,0xef}));
    CHECK(result.direction==Direction::LeftToRight);
    CHECK(result.resolvedPadding().left==17&&result.resolvedPadding().right==8);
    CHECK(result.frame.sides[3].color==std::optional(Color{0x12,0x34,0x56}));
    style.inlineStyle(2,"color:var(--missing) !important;color:red");
    CHECK(style.resolve(2).foreground==std::optional(Color{0,128,0}));
    auto rich=RichText::mark(InlineTag::Strong,RichText::text("Word"),{{"id","word"},{"style","color:red"}});
    style.richText(4,&rich);
    auto runs=rich.runs(true,style.richResolver(4,{14.f,false,false},rich));
    CHECK(!runs.empty());
    CHECK(runs.front().style.foreground==std::optional(InlineColor{0x11,0x66,0x55,255}));
    auto local=RichText::mark(InlineTag::Strong,RichText::text("Word"),{{"id","word"},{"style","color:red !important;color:blue"}});
    style.richText(4,&local);runs=local.runs(true,style.richResolver(4,{14.f,false,false},local));
    CHECK(runs.front().style.foreground==std::optional(InlineColor{255,0,0,255}));
  }

  void cssPseudoLayerRollback() {
    using namespace ladybyte::ui;using ladybyte::graphics::Color;
    using ladybyte::core::RichText;using ladybyte::core::InlineTag;using ladybyte::core::InlineColor;
    ios_detail::StyleTree style([](const std::string&) {return R"css(
      @layer early,mid,late;
      @layer early {
        TextInput::placeholder {--hint:green;color:var(--hint)}
        Li::marker {color:green}
        Dialog:modal::backdrop {background-color:green}
        Panel#box::before {content:'Early';padding:8px;background-color:green}
        Strong {--ink:green;color:var(--ink)}
      }
      @layer mid {
        TextInput::placeholder {--hint:red!important;--hint:revert-layer!important;color:revert-layer!important}
        Li::marker {color:red;color:revert-layer!important}
        Dialog:modal::backdrop {background-color:revert-layer!important}
        Panel#box::before {content:'Mid';content:revert-layer;padding:12px;padding-left:revert-layer;background-color:red;background-color:revert-layer}
        Strong {--ink:red!important;--ink:revert-layer!important;color:revert-layer!important}
      }
      @layer late {
        TextInput::placeholder {--hint:red!important;color:red!important}
        Li::marker {color:red!important}
        Dialog:modal::backdrop {background-color:red!important}
        Strong {--ink:red!important;color:red!important}
      }
    )css";},{},{"app://pseudo-layer-rollback.css"});
    style.add(1,Type::Panel);style.add(2,Type::TextInput);style.add(3,Type::Li);
    style.add(4,Type::Dialog);style.add(5,Type::Panel);style.add(6,Type::P);
    for(int id=2;id<=6;++id)style.place(id,1);
    style.identity(5,"box");style.attributeFlag(4,"visible",true);style.attributeFlag(4,"modal",true);
    CHECK(style.resolve(2).placeholder==std::optional(Color{0,128,0}));
    CHECK(style.resolve(3).markerColor==std::optional(Color{0,128,0}));
    CHECK(style.resolve(4).backdropColor==std::optional(Color{0,128,0}));
    auto box=style.resolve(5).generatedText[0];
    CHECK(box.present&&box.text=="Early");
    CHECK(box.padding.left==8&&box.padding.right==12);
    CHECK(box.background==std::optional(Color{0,128,0}));
    auto rich=RichText::mark(InlineTag::Strong,RichText::text("Word"),{{"style","color:white!important;color:revert-layer!important"}});
    style.richText(6,&rich);
    auto runs=rich.runs(true,style.richResolver(6,{14.f,false,false},rich));
    CHECK(!runs.empty());
    CHECK(runs.front().style.foreground==std::optional(InlineColor{0,128,0,255}));
  }

  void cssLayerRollback() {
    using namespace ladybyte::ui;using ladybyte::graphics::Color;
    ios_detail::StyleTree style([](const std::string&) {return R"css(
      @layer early,mid,late;
      @layer early {
        Button#target {color:green;background-color:green;padding:8px;--ink:green;direction:rtl}
        Button#all {color:green;width:80px;height:40px;padding:8px}
        Button#native {padding:90px;padding:revert-layer}
      }
      @layer mid {
        Button#target {color:red;color:revert-layer;background-color:red!important;background-color:revert-layer!important;
          padding:12px;padding-inline-start:var(--missing,revert-layer);direction:ltr;direction:revert-layer;
          --ink:red!important;--ink:revert-layer!important}
        Button#all {color:red;width:99px;height:99px;padding:99px;all:revert-layer}
      }
      @layer late {Button#target {background-color:red!important;--ink:blue!important}}
      Button#target {border:2px solid red;border-color:var(--ink)}
    )css";},{},{"app://rollback.css"});
    style.add(1,Type::Panel);style.add(2,Type::Button);style.add(3,Type::Button);style.add(4,Type::Button);
    for(int id=2;id<=4;++id)style.place(id,1);
    style.identity(2,"target");style.identity(3,"all");style.identity(4,"native");
    auto result=style.resolve(2);
    CHECK(result.foreground==std::optional(Color{0,128,0}));
    CHECK(result.background==std::optional(Color{0,128,0}));
    CHECK(result.frame.sides[0].color==std::optional(Color{0,128,0}));
    CHECK(result.direction==Direction::RightToLeft);
    CHECK(result.resolvedPadding().left==12 && result.resolvedPadding().right==8);
    auto all=style.resolve(3);
    CHECK(all.foreground==std::optional(Color{0,128,0}));
    CHECK(all.width==80 && all.height==40 && all.resolvedPadding().left==8);
    CHECK(!style.resolve(4).padding);
    style.inlineStyle(2,"color:blue;color:revert-layer;background-color:white!important;background-color:revert-layer!important");
    CHECK(style.resolve(2).foreground==std::optional(Color{0,128,0}));
    CHECK(style.resolve(2).background==std::optional(Color{0,128,0}));
    style.inlineStyle(2,"--ink:red!important;--ink:revert-layer!important");
    CHECK(style.resolve(2).frame.sides[0].color==std::optional(Color{0,128,0}));
    style.inlineStyle(2,"background-color:blue!important");
    CHECK(style.resolve(2).background==std::optional(Color{0,0,255}));
    style.inlineStyle(2,"background-color:blue!important;background-color:revert-layer!important");
    CHECK(style.resolve(2).background==std::optional(Color{0,128,0}));
  }

  void cssNestedRules() {
    using namespace ladybyte::ui;using ladybyte::graphics::Color;
    const auto source=R"css(@layer reset,theme;
      Panel.group,#unmatched { > Button {color:blue} }
      .group > Button {color:red}
      Button#mixed {padding:2px; & {padding:4px} padding:8px;}
      Panel.group { @layer theme { > Label {background-color:blue} } }
      @layer reset { Panel.group > Label {background-color:red} }
      Label::before {content:'X'}
      Label, Label::before {color:red; & {color:green}}
    )css";
    ios_detail::StyleTree style([&](const std::string&){return source;},{},{"app://nested.css"});
    style.add(1,Type::Panel);style.classes(1,"group");
    style.add(2,Type::Button);style.identity(2,"mixed");style.place(2,1);
    style.add(3,Type::Label);style.place(3,1);
    CHECK(style.resolve(2).foreground==std::optional(Color{0,0,255}));
    CHECK(style.resolve(2).resolvedPadding().left==8);
    CHECK(style.resolve(3).background==std::optional(Color{0,0,255}));
    CHECK(style.resolve(3).foreground==std::optional(Color{0,128,0}));
    CHECK(style.resolve(3).generatedText[0].color==std::optional(Color{255,0,0}));
    style.boundary(1,true);
    style.scopedInline(1,":scope { > Button {margin:11px} }");
    CHECK(style.resolve(2).resolvedMargin().left==11);
  }

  void cssLayeredImports() {
    using namespace ladybyte::ui;using ladybyte::graphics::Color;
    std::map<std::string,std::string> files{
      {"app://styles/main.css",R"css(@layer reset,theme;
        @import "theme.css" layer(theme);
        @import "reset.css" layer(reset);
        @import "anon.css" layer;
        @import "theme.css" layer(theme);
        @layer theme {Button {padding-left:revert-layer}}
      )css"},
      {"app://styles/theme.css","@import 'nested.css' layer(inner);Button {color:blue;padding:7px;background-color:blue!important}"},
      {"app://styles/nested.css","Button {margin:3px}"},
      {"app://styles/reset.css","Button#target {color:red;padding:99px;background-color:red!important}"},
      {"app://styles/anon.css","Button {background-color:white!important}"}
    };
    ios_detail::StyleTree style([&](const std::string& uri){return files.at(uri);},{},{"app://styles/main.css"});
    style.add(1,Type::Button);style.identity(1,"target");
    auto result=style.resolve(1);
    CHECK(result.foreground==std::optional(Color{0,0,255}));
    CHECK(result.background==std::optional(Color{255,0,0}));
    CHECK(result.resolvedPadding().left==99 && result.resolvedPadding().right==7);
  }

  void cssNativeLayers() {
    using namespace ladybyte::ui;using ladybyte::graphics::Color;
    using ladybyte::core::RichText;using ladybyte::core::InlineTag;using ladybyte::core::InlineColor;
    std::map<std::string,std::string> files{
      {"app://base.css",R"css(
        @layer reset, theme;
        @layer theme {
          Button {color:blue;background-color:blue !important;--ink:blue !important;padding:7px;direction:ltr}
          Button::before {content:'Theme';color:blue !important}
          Strong {color:blue !important}
        }
        @layer reset {
          Button#target {color:red;background-color:red !important;--ink:green !important;padding:99px;direction:rtl}
          Button::before {content:'Reset';color:red !important}
          Strong#word {color:red !important}
        }
        Button {border:2px solid red;border-color:var(--ink,black)}
        Button.unlayered {color:#654321}
        Button#target::before {content:'Plain'}
      )css"},
      {"app://more.css","@layer theme {Button {color:#123456}}"},
      {"app://scope.css","@layer reset {Button#target {background-color:#abcdef !important}} @layer theme {Button#target {color:#334455}}"}
    };
    ios_detail::StyleTree style([&](const std::string& uri){return files.at(uri);},{},{"app://base.css"});
    style.add(1,Type::Panel);style.add(2,Type::Panel);style.add(3,Type::Button);
    style.add(4,Type::Button);style.add(5,Type::P);
    style.place(2,1);style.place(3,2);style.place(4,1);style.place(5,2);style.identity(3,"target");
    auto result=style.resolve(3);
    CHECK(result.foreground==std::optional(Color{0,0,255}));
    CHECK(result.background==std::optional(Color{255,0,0}));
    CHECK(result.frame.sides[0].color==std::optional(Color{0,128,0}));
    CHECK(result.resolvedPadding().left==7 && result.direction==Direction::LeftToRight);
    CHECK(result.generatedText[0].text=="Plain");
    CHECK(result.generatedText[0].color==std::optional(Color{255,0,0}));
    auto rich=RichText::mark(InlineTag::Strong,RichText::text("Word"),{{"id","word"}});
    style.richText(5,&rich);
    auto runs=rich.runs(true,style.richResolver(5,{14.f,false,false},rich));
    CHECK(!runs.empty());
    CHECK(runs.front().style.foreground==std::optional(InlineColor{255,0,0,255}));
    style.global("app://more.css");CHECK(style.resolve(3).foreground==std::optional(Color{0x12,0x34,0x56}));
    style.boundary(2,true);style.scoped(2,"app://scope.css");
    CHECK(style.resolve(3).foreground==std::optional(Color{0x33,0x44,0x55}));
    CHECK(style.resolve(3).background==std::optional(Color{0xab,0xcd,0xef}));
    CHECK(style.resolve(4).foreground==std::optional(Color{0x12,0x34,0x56}));
    style.classes(3,"unlayered");CHECK(style.resolve(3).foreground==std::optional(Color{0x65,0x43,0x21}));
    style.inlineStyle(3,"color:green;background-color:white");
    CHECK(style.resolve(3).foreground==std::optional(Color{0,128,0}));
    CHECK(style.resolve(3).background==std::optional(Color{0xab,0xcd,0xef}));
    style.inlineStyle(3,"background-color:white !important");
    CHECK(style.resolve(3).background==std::optional(Color{255,255,255}));
    style.inlineStyle(3,"");style.classes(3,"");style.boundary(2,false);
    CHECK(style.resolve(3).background==std::optional(Color{255,0,0}));
  }

  void cssAllReset() {
    using namespace ladybyte::ui;using ladybyte::graphics::Color;
    ios_detail::StyleTree style([](const std::string&) {
      return "Panel {color:green;--ink:#123456;padding:19px;direction:ltr} "
        "Button {color:red;background-color:red;padding:8px;width:80px;direction:rtl;border:2px solid red;--ink:#654321} "
        "#target.reset {all:unset !important;color:var(--ink) !important;padding-right:13px !important}";
    },{},{ "app://all.css" });
    style.add(1,Type::Panel);style.add(2,Type::Button);style.place(2,1);style.identity(2,"target");
    style.inlineStyle(2,"color:blue;padding-left:99px");style.classes(2,"reset");
    auto result=style.resolve(2);
    CHECK(result.foreground==std::optional(Color{0x65,0x43,0x21}));
    CHECK(result.background==std::optional(Color{0,0,0,0}));
    CHECK(result.resolvedPadding().left==0 && result.resolvedPadding().right==13);
    CHECK(!result.width && result.direction==Direction::RightToLeft);
    style.classes(2,"");style.inlineStyle(2,"all:inherit");
    CHECK(style.resolve(2).resolvedPadding().left==19);
    CHECK(style.resolve(2).foreground==std::optional(Color{0,128,0}));
    CHECK(style.resolve(2).direction==Direction::RightToLeft);
    style.inlineStyle(2,"all:revert");result=style.resolve(2);
    CHECK(!result.padding && !result.background && !result.widthSet);
    CHECK(result.foreground==std::optional(Color{0,128,0}));
    CHECK(result.direction==Direction::RightToLeft);
    style.inlineStyle(2,"all:var(--missing,initial);color:var(--ink)");
    CHECK(style.resolve(2).foreground==std::optional(Color{0x65,0x43,0x21}));
    CHECK(style.resolve(2).resolvedPadding().left==0);
    style.inlineStyle(2,"all:var(--missing,red)");
    CHECK(style.resolve(2).foreground==std::optional(Color{0,128,0}));
    CHECK(throws([&]{style.inlineStyle(2,"all:garbage");}));
  }

  void cssPseudoOriginInheritance() {
    using namespace ladybyte::ui;using ladybyte::graphics::Color;
    ios_detail::StyleTree style([](const std::string&) {
      return "Panel#target {padding:11px;background-color:#123456;width:80px;height:40px;border-radius:9px} "
        "Panel#target::before {content:'Before';padding:inherit;padding-right:4px;background-color:INHERIT; "
        "width:inherit;height:var(--missing,inherit);border-radius:inherit} "
        "Panel#target::after {content:'After';content:inherit} "
        "Dialog {background-color:red} Dialog:modal::backdrop {background-color:inherit}";
    },{},{ "app://pseudo-inherit.css" });
    style.add(1,Type::Panel);style.add(2,Type::Panel);style.add(3,Type::Dialog);
    style.place(2,1);style.place(3,1);style.identity(2,"target");
    auto box=style.resolve(2).generatedText[0];
    CHECK(box.present && box.padding.left==11 && box.padding.right==4);
    CHECK(box.background==std::optional(Color{0x12,0x34,0x56}));
    CHECK(box.limits.min.width==80 && box.limits.max.width==80);
    CHECK(box.limits.min.height==40 && box.limits.max.height==40);
    CHECK(box.radius==9 && !style.resolve(2).generatedText[1].present);
    style.inlineStyle(2,"padding-left:21px;width:auto;background-color:transparent;border-radius:13px");
    box=style.resolve(2).generatedText[0];
    CHECK(box.padding.left==21 && box.padding.right==4);
    CHECK(box.background==std::optional(Color{0,0,0,0}));
    CHECK(box.limits.max.width==unbounded && box.radius==13);
    style.attributeFlag(3,"visible",true);style.attributeFlag(3,"modal",true);
    CHECK(style.resolve(3).backdropColor==std::optional(Color{255,0,0}));
  }

  void cssFunctionalColors() {
    using namespace ladybyte::ui;using ladybyte::graphics::Color;
    ios_detail::StyleTree style([](const std::string&) {
      return R"css(
        #functional {color:rgb(calc(100 + 1em / 1px) 0 0);font-size:20px;
          background:rgba(50%,20%,0%,50%);border:2px solid hsl(120 100% 50%);
          outline:1px solid rgb(calc(10vw / 1px) 0 0);--r:90}
        #functional.large {font-size:30px;--r:120}
        Panel#functional::before {content:"";width:20px;height:8px;
          color:rgb(calc(100 + 1em / 1px) 0 0);background-color:rgb(var(--r) 5 10 / 25%)}
        TextInput::placeholder {color:hsl(calc(1em / 1px * 6) 100% 50%)}
        Li::marker {color:rgba(12, 34, 56, .5)}
        Dialog {font-size:20px}
        Dialog:modal::backdrop {background-color:rgb(calc(1em / 1px) 20 30 / 50%)}
        Panel#functional.gamut::before {color:oklch(90% .35 0);background-color:color(display-p3 1 1 0)}
        #functional.gamut TextInput::placeholder {color:oklch(80% .35 30)}
        #functional.gamut Li::marker {color:color(display-p3 1 0 0)}
        Dialog.gamut:modal::backdrop {background-color:oklch(80% .35 30 / 40%)}
      )css";
    },{},{ "app://functional-colors.css" });
    style.add(1,Type::Panel);style.add(2,Type::Panel);style.identity(2,"functional");style.place(2,1);
    style.add(3,Type::TextInput);style.place(3,2);style.add(4,Type::Li);style.place(4,2);
    style.add(5,Type::P);style.place(5,2);style.add(6,Type::Dialog);style.place(6,1);
    style.viewport({400,360},{});
    auto panel=style.resolve(2);
    CHECK(panel.foreground==std::optional(Color{120,0,0}));
    CHECK(panel.background==std::optional(Color{128,51,0,128}));
    CHECK(panel.frame.sides[0].color==std::optional(Color{0,255,0}));
    CHECK(panel.frame.outline.color==std::optional(Color{40,0,0}));
    CHECK(panel.generatedText[0].color==std::optional(Color{120,0,0}));
    CHECK(panel.generatedText[0].background==std::optional(Color{90,5,10,64}));
    CHECK(style.resolve(3).placeholder==std::optional(Color{0,255,0}));
    CHECK(style.resolve(4).markerColor==std::optional(Color{12,34,56,128}));
    using RT=ladybyte::core::RichText;using Tag=ladybyte::core::InlineTag;
    auto rich=RT::mark(Tag::Span,RT::text("Calculated"),
      {{"style","color:rgb(calc(100 + 1em / 1px) 20 30);background-color:hsl(.5turn 100 50 / calc(1em / 100px));font-size:24px"}});
    style.richText(5,&rich);
    auto runs=rich.runs(true,style.richResolver(5,{20.f,false,false},rich));
    CHECK(runs.size()==1);
    CHECK((runs[0].style.foreground==ladybyte::core::InlineColor{124,20,30,255}));
    CHECK((runs[0].style.background==ladybyte::core::InlineColor{0,255,255,61}));
    style.classes(2,"large");style.viewport({600,360},{});
    panel=style.resolve(2);
    CHECK(panel.foreground==std::optional(Color{130,0,0}));
    CHECK(panel.frame.outline.color==std::optional(Color{60,0,0}));
    CHECK(panel.generatedText[0].background==std::optional(Color{120,5,10,64}));
    CHECK(style.resolve(3).placeholder==std::optional(Color{0,255,255}));
    style.attributeFlag(6,"visible",true);style.attributeFlag(6,"modal",true);
    CHECK(style.resolve(6).backdropColor==std::optional(Color{20,20,30,128}));
    style.inlineStyle(2,"color:hsl(240 100% 50%);background:currentColor");
    CHECK(style.resolve(2).background==std::optional(Color{0,0,255}));
    CHECK(throws([&]{style.inlineStyle(2,"background-color:rgb(10%, 20, 30%)");}));
    style.inlineStyle(2,"color:hwb(150 20% 10%);background:currentColor;border:2px solid hwb(45 40% 80%)");
    panel=style.resolve(2);
    CHECK(panel.foreground==std::optional(Color{51,230,140}));
    CHECK(panel.background==std::optional(Color{51,230,140}));
    CHECK(panel.frame.sides[0].color==std::optional(Color{85,85,85}));
    CHECK(throws([&]{style.inlineStyle(2,"color:hwb(0,0%,0%)");}));
    style.inlineStyle(2,"color:lab(44.35772% 36.0479 -58.9859);background:currentColor;border:2px solid oklab(.5 0 0)");
    panel=style.resolve(2);
    CHECK(panel.foreground==std::optional(Color{118,84,205}));
    CHECK(panel.background==std::optional(Color{118,84,205}));
    CHECK(panel.frame.sides[0].color==std::optional(Color{99,99,99}));
    style.inlineStyle(2,"color:oklch(.5443237 .1791460857 -67.6348536deg);background:lch(50 0 0 / 50%)");
    panel=style.resolve(2);
    CHECK(panel.foreground==std::optional(Color{118,84,205}));
    CHECK(panel.background==std::optional(Color{119,119,119,128}));
    CHECK(throws([&]{style.inlineStyle(2,"color:lab(50,0,0)");}));
    style.inlineStyle(2,"color:color(xyz-d50 .2004941 .140872 .4470838);background:currentColor;border:2px solid color(rec2020 .5 .5 .5)");
    panel=style.resolve(2);
    CHECK(panel.foreground==std::optional(Color{118,84,205}));
    CHECK(panel.background==std::optional(Color{118,84,205}));
    CHECK(panel.frame.sides[0].color==std::optional(Color{120,120,120}));
    style.inlineStyle(2,"color:color(display-p3 .6 .6 .6);background:color(srgb-linear .5 .5 .5 / 50%)");
    panel=style.resolve(2);
    CHECK(panel.foreground==std::optional(Color{153,153,153}));
    CHECK(panel.background==std::optional(Color{188,188,188,128}));
    CHECK(throws([&]{style.inlineStyle(2,"color:color(srgb 0,0,0)");}));
    style.inlineStyle(2,"color:oklch(80% .35 30);background:currentColor;border:2px solid oklch(90% .35 0 / 50%)");
    panel=style.resolve(2);
    CHECK(panel.foreground==std::optional(Color{255,154,136}));
    CHECK(panel.background==std::optional(Color{255,154,136}));
    CHECK(panel.frame.sides[0].color==std::optional(Color{255,200,220,128}));
    style.inlineStyle(2,"color:color(display-p3 1 0 0);background:color(display-p3 1 1 0)");
    panel=style.resolve(2);
    CHECK(panel.foreground==std::optional(Color{255,11,12}));
    CHECK(panel.background==std::optional(Color{254,255,0}));
    style.classes(2,"gamut");panel=style.resolve(2);
    CHECK(panel.generatedText[0].color==std::optional(Color{255,200,220}));
    CHECK(panel.generatedText[0].background==std::optional(Color{254,255,0}));
    CHECK(style.resolve(3).placeholder==std::optional(Color{255,154,136}));
    CHECK(style.resolve(4).markerColor==std::optional(Color{255,11,12}));
    auto wideRich=RT::mark(Tag::Span,RT::text("Wide color"),
      {{"style","color:oklch(80% .35 30);background-color:color(display-p3 1 1 0)"}});
    style.richText(5,&wideRich);
    auto wideRuns=wideRich.runs(true,style.richResolver(5,{20.f,false,false},wideRich));
    CHECK(wideRuns.size()==1);
    CHECK((wideRuns[0].style.foreground==ladybyte::core::InlineColor{255,154,136,255}));
    CHECK((wideRuns[0].style.background==ladybyte::core::InlineColor{254,255,0,255}));
    style.classes(6,"gamut");
    CHECK(style.resolve(6).backdropColor==std::optional(Color{255,154,136,102}));
  }

  void cssSystemColors() {
    using namespace ladybyte::ui;using ladybyte::graphics::Color;
    using C=detail::SystemColor;
    auto light=materialTokens("light"),dark=materialTokens("dark");
    ios_detail::StyleTree style([](const std::string&) {
      return R"css(
        #sys {color:CanvasText;background-color:Canvas;border:2px solid ButtonBorder;color-scheme:dark;--ink:AccentColor}
        #sys.light {color-scheme:light}
        #child {color-scheme:light;color:currentColor;background-color:inherit;border-color:inherit}
        #child.own {color:CanvasText;background-color:currentColor}
        Panel#sys::before {content:"";background-color:var(--ink);color:AccentColorText;width:10px;height:8px}
        TextInput::placeholder {color:FieldText}
        Li::marker {color:LinkText}
        Dialog {color-scheme:dark}
        Dialog:modal::backdrop {color:AccentColor;background-color:currentColor}
      )css";
    },{},{ "app://system-colors.css" });
    style.setThemeTokens(light,light,dark);
    style.add(1,Type::Panel);style.add(2,Type::Panel);style.identity(2,"sys");style.place(2,1);
    style.add(3,Type::Panel);style.identity(3,"child");style.place(3,2);
    style.add(4,Type::TextInput);style.place(4,2);style.add(5,Type::Li);style.place(5,2);
    style.add(6,Type::Dialog);style.place(6,1);
    style.add(7,Type::P);style.place(7,2);
    auto parent=style.resolve(2),child=style.resolve(3);
    CHECK(parent.foreground==std::optional(dark.onSurface));
    CHECK(parent.background==std::optional(dark.surface));
    CHECK(parent.frame.sides[0].color==std::optional(dark.outline));
    CHECK(parent.foregroundComputedSystem==C::CanvasText);
    CHECK(parent.backgroundComputedSystem==C::Canvas);
    CHECK(parent.frame.sides[0].computedSystem==C::ButtonBorder);
    CHECK(child.foregroundComputedSystem==C::CanvasText);
    CHECK(child.backgroundComputedSystem==C::Canvas);
    CHECK(child.frame.sides[0].computedSystem==C::ButtonBorder);
    CHECK(child.foregroundInherits);
    CHECK(child.foreground==std::optional(dark.onSurface));
    CHECK(child.background==std::optional(dark.surface));
    CHECK(child.frame.sides[0].color==std::optional(dark.outline));
    CHECK(parent.generatedText[0].background==std::optional(dark.primary));
    CHECK(parent.generatedText[0].color==std::optional(dark.onPrimary));
    CHECK(style.resolve(4).placeholder==std::optional(dark.onSurface));
    CHECK(style.resolve(5).markerColor==std::optional(dark.primary));
    using RT=ladybyte::core::RichText;using Tag=ladybyte::core::InlineTag;
    auto rich=RT::mark(Tag::Span,RT::text("Mark"),{{"style","color:MarkText;background-color:Mark"}});
    style.richText(7,&rich);
    auto runs=rich.runs(true,style.richResolver(7,{16.f,false,false},rich));
    CHECK(runs.size()==1);
    CHECK(runs[0].style.foreground==detail::inlineColor(dark.onSecondaryContainer));
    CHECK(runs[0].style.background==detail::inlineColor(dark.secondaryContainer));
    style.classes(3,"own");CHECK(style.resolve(3).background==std::optional(light.onSurface));
    CHECK(style.resolve(3).foregroundComputedSystem==C::CanvasText);
    CHECK(!style.resolve(3).foregroundInherits);
    CHECK(!style.resolve(3).backgroundComputedSystem); // currentColor is not an explicit system keyword
    style.inlineStyle(3,"color:red;background:blue;border-color:green");
    CHECK(!style.resolve(3).foregroundComputedSystem);
    CHECK(!style.resolve(3).backgroundComputedSystem);
    CHECK(!style.resolve(3).frame.sides[0].computedSystem);
    style.inlineStyle(3,"");
    style.classes(2,"light");CHECK(style.resolve(2).background==std::optional(light.surface));
    style.attributeFlag(6,"visible",true);style.attributeFlag(6,"modal",true);
    CHECK(style.resolve(6).backdropColor==std::optional(dark.primary));
    style.setThemeTokens(std::nullopt);
    // Simulated actual host palette lookup: independent of widget type
    // and inherited as concrete color, not recalculated against child scheme.
    style.setSystemColorLookup([&](int, C role,const ios_detail::BasicCssStyle& appearance)->std::optional<Color> {
      const auto& palette=appearance.colorScheme&&appearance.colorScheme->usedDark(false).value_or(false)?dark:light;
      return detail::themeSystemColor(palette,role);
    });
    style.classes(2,"");style.classes(3,"");
    CHECK(style.resolve(2).foreground==std::optional(dark.onSurface));
    CHECK(style.resolve(3).foreground==std::optional(dark.onSurface));
    CHECK(style.resolve(6).backdropColor==std::optional(dark.primary));
    style.inlineStyle(2,"color:InfoText;background:Window;outline:1px solid WindowFrame");
    CHECK(style.resolve(2).foreground==std::optional(dark.onSurface));
    CHECK(style.resolve(2).background==std::optional(dark.surface));
    CHECK(style.resolve(2).frame.outline.color==std::optional(dark.outline));
  }

  void cssRegisteredPrimitiveStyles() {
    using namespace ladybyte::ui;
    ios_detail::StyleTree style([](const std::string&) {
      return R"CSS(
        @property --len {syntax:"<length>";inherits:true;initial-value:5px;}
        @property --n {syntax:"<number>";inherits:false;initial-value:6;}
        @property --cycle {syntax:"<length>";inherits:false;initial-value:3px;}
        :root {font-size:20px;--len:2em;--n:9;}
        #inherited {font-size:40px;width:var(--len);height:calc(var(--n)*1px);}
        #invalid {font-size:40px;--len:bad;--n:bad;width:var(--len);height:calc(var(--n)*1px);}
        #cyclic {--cycle:2em;font-size:var(--cycle);width:var(--cycle);height:20px}
        #winner {--cycle:2em;font-size:var(--cycle);font-size:30px;width:var(--cycle);height:20px}
      )CSS";
    },{},{"app://property.css"});
    style.add(1,Type::Panel);
    style.add(2,Type::Panel);style.identity(2,"inherited");style.place(2,1);
    style.add(3,Type::Panel);style.identity(3,"invalid");style.place(3,1);
    style.add(4,Type::Panel);style.identity(4,"cyclic");style.place(4,1);
    style.add(5,Type::Panel);style.identity(5,"winner");style.place(5,1);
    auto inherited=style.resolve(2);CHECK(inherited.fontSize==40.f);CHECK(inherited.width==40.f);CHECK(inherited.height==6.f);
    auto invalid=style.resolve(3);CHECK(invalid.width==40.f);CHECK(invalid.height==6.f);
    auto cyclic=style.resolve(4);CHECK(cyclic.fontSize==20.f);CHECK(cyclic.width==3.f);
    auto winner=style.resolve(5);CHECK(winner.fontSize==30.f);CHECK(winner.width==60.f);
    CHECK(throws([&]{style.scoped(3,"app://property.css");}));
  }

  void cssNativeSupportsCascade() {
    using namespace ladybyte;using graphics::Color;
    std::vector<std::string> warnings;
    ios_detail::StyleTree style([](const std::string&){return R"CSS(
      @supports (background-image:url(unavailable.png)) {
        @layer high;
        @layer broken,other {UnknownWidget{unknown:bad}}
        @property --future {syntax:"<transform-list>";inherits:false;initial-value:translateX(0px)}
        #target{background-image:url(unavailable.png);unknown:bad}
      }
      @layer low{#target{color:red}} @layer high{#target{color:blue}}
      @supports (color:red) and selector(Panel > Label) {
        @media (width >= 700px) {
          @property --supported-size{syntax:"<length>";inherits:false;initial-value:21px}
          #target{padding:9px}
          #target::before{content:"Active";color:orange}
          #supports-rich Span{font-size:23px;color:green}
        }
      }
      #supports-rich Span{font-size:17px;color:blue}
      @supports (color:red){@media (width >= 700px){#supports-rich Span{font-size:23px;color:green}}}
      @supports selector(:is(Label,:unknown)){#target{unknown:bad}}
      @supports not (background-image:url(a.png)){#target{width:var(--supported-size,15px);height:30px}}
    )CSS";},[&](const std::string& warning){warnings.push_back(warning);},{"app://supports.css"});
    style.add(1,Type::Panel);style.identity(1,"target");
    style.add(2,Type::P);style.identity(2,"supports-rich");style.place(2,1);
    auto rich=core::RichText::mark(core::InlineTag::Span,core::RichText::text("Rich"));
    style.richText(2,&rich);
    auto runs=[&]{return rich.runs(true,style.richResolver(2,{16.f,false,false},rich),style.richInitial(2));};
    style.viewport({800,600});auto wide=style.resolve(1);
    CHECK(wide.foreground==(Color{0,0,255}));CHECK(wide.width==21.f);
    CHECK(wide.padding&&wide.padding->left==9.f);CHECK(wide.generatedText[0].text=="Active");
    CHECK(runs().front().style.scale==23.f/16.f);
    style.viewport({600,800});auto narrow=style.resolve(1);
    CHECK(narrow.foreground==(Color{0,0,255}));CHECK(narrow.width==15.f);
    CHECK(!narrow.padding||narrow.padding->left!=9.f);CHECK(!narrow.generatedText[0].present);
    CHECK(runs().front().style.scale==17.f/16.f);
    style.viewport({800,600});CHECK(style.resolve(1).width==21.f);CHECK(warnings.empty());
  }

  void cssFeatureImports() {
    using namespace ladybyte;using graphics::Color;
    std::vector<std::string> loaded;
    ios_detail::StyleTree style([&](const std::string& uri)->std::string{
      loaded.push_back(uri);
      if(uri=="app://main.css")return R"CSS(
        @import "absent.css" layer(low) supports(display:grid);
        @import "active.css" layer(high) supports((color:red) and selector(Panel)) (width >= 700px);
        @layer low{#target{color:red}} @layer high{#target{color:blue}}
        #target{width:var(--import-size,15px);height:30px}
      )CSS";
      if(uri=="app://active.css")return R"CSS(
        #target{padding:9px}
        @property --import-size{syntax:"<length>";inherits:false;initial-value:21px}
      )CSS";
      throw std::invalid_argument("Unexpected unsupported import");
    },{},{"app://main.css"});
    style.add(1,Type::Panel);style.identity(1,"target");
    CHECK(loaded.size()==2);
    style.viewport({800,600});auto wide=style.resolve(1);
    CHECK(wide.foreground==(Color{255,0,0}));CHECK(wide.width==21.f);
    CHECK(wide.padding&&wide.padding->left==9.f);
    style.viewport({600,800});auto narrow=style.resolve(1);
    CHECK(narrow.foreground==(Color{0,0,255}));CHECK(narrow.width==15.f);
    style.viewport({800,600});CHECK(style.resolve(1).width==21.f);
    CHECK(loaded.size()==2);
  }

  void cssFeatureQueryCapabilities() {
    using namespace ladybyte;
    auto env=detail::basicSupportsEnvironment();
    const std::pair<std::string_view,bool> cases[]={
      {"(color: red)",true},{"(width:calc(100% - 2rem))",true},{"(width:2ch)",true},
      {"(padding-inline:1em 2em)",true},{"(font-weight:bold)",true},{"(font-weight:500)",false},
      {"(font-family:Open Sans)",true},{"(font-family:Inter, serif)",false},
      {"(font-family:123px)",false},{"(color:var(--missing))",true},{"(color:var())",false},
      {"(--Case:)",true},{"(--Case:var())",false},{"(unknown:var(--missing))",false},
      {"(width:env(safe-area-inset-left,2px))",true},{"(width:env())",false},
      {"(display:grid)",false},{"(background-image:url(relative.png))",false},
      {"(overflow:auto)",false},{"(scrollbar-width:thin)",false},{"(transition-duration:2s)",false},
      {"(border-image: none)",false},{"(color:revert-layer)",true},
      {"selector(Panel:has(> Label))",true},{"selector(:is(Label,Button))",true},
      {"selector(:is(Label,:unknown))",false},{"selector(:nth-child(2 of :is(Label,:unknown)))",false},
      {"selector(Label,Button)",false},{"selector(UnknownWidget)",false},
      {"selector(Panel:dir(other))",false},{"selector(TextInput::placeholder)",true},
      {"selector(Label::placeholder)",false},{"selector(Strong::before)",false},
      {"not ((display:grid) or selector(:unknown))",true}
    };
    for(auto [query,want]:cases) {
      if(css::matchesSupportsCondition(query,env)!=want)
        throw std::runtime_error("Portable CSS feature query mismatch: "+std::string(query));
    }
    CHECK(detail::parseSelector(":is(Label,:unknown)").arms.size()==1);
  }

  void cssConditionalPackageImport() {
    using namespace ladybyte::ui;using ladybyte::graphics::Color;
    std::map<std::string,std::string> files{
      {"app://styles/main.css",R"CSS(
        @import "parts/responsive.css" layer(high) (width >= 700px);
        @layer low{#target{color:red}} @layer high{#target{color:blue}}
        #target{width:var(--import-size,15px);height:30px}
      )CSS"},
      {"app://styles/parts/responsive.css",R"CSS(
        #target{padding:9px}
        @property --import-size{syntax:"<length>";inherits:false;initial-value:21px}
      )CSS"}
    };
    ios_detail::StyleTree style([&](const std::string& uri){return files.at(uri);},{},{"app://styles/main.css"});
    style.add(1,Type::Panel);style.identity(1,"target");
    style.viewport({800,600});auto wide=style.resolve(1);
    CHECK(wide.foreground==(Color{255,0,0}));CHECK(wide.width==21.f);
    CHECK(wide.padding&&wide.padding->left==9.f);
    style.viewport({600,800});auto narrow=style.resolve(1);
    CHECK(narrow.foreground==(Color{0,0,255}));CHECK(narrow.width==15.f);
    CHECK(!narrow.padding||narrow.padding->left!=9.f);
    style.viewport({800,600});CHECK(style.resolve(1).width==21.f);
  }

  void cssRuntimeMediaGroups() {
    using namespace ladybyte::ui;using ladybyte::graphics::Color;
    const auto head=document::makeHead(document::Style(R"CSS(
      Label{color:black}
      @media (width >= 700px){@property --head-media{syntax:"<length>";inherits:false;initial-value:28px}}
      @media (width < 700px){@property --head-media{syntax:"<length>";inherits:false;initial-value:14px}}
      #head-child{width:var(--head-media);height:30px}
    )CSS"));
    ios_detail::StyleTree style([](const std::string&){return "";},{},{});
    style.add(1,Type::Panel);style.add(2,Type::Panel);style.identity(2,"head-child");style.place(2,1);
    style.add(3,Type::Panel);style.place(3,1);style.boundary(3,true);
    style.add(4,Type::Label);style.place(4,3);
    style.add(5,Type::Label);style.place(5,1);
    style.setDocumentStyles(head.styles());
    CHECK(style.scopedInline(3,R"CSS(
      @media (width >= 700px){:scope{padding:9px;& > Label{color:red}}}
      @media (width < 700px){:scope{padding:3px;& > Label{color:blue}}}
    )CSS"));
    style.viewport({800,600});
    CHECK(style.resolve(2).width==28.f);
    CHECK(style.resolve(3).padding&&style.resolve(3).padding->left==9.f);
    CHECK(style.resolve(4).foreground==(Color{255,0,0}));
    CHECK(style.resolve(5).foreground==(Color{0,0,0}));
    style.viewport({600,800});
    CHECK(style.resolve(2).width==14.f);
    CHECK(style.resolve(3).padding&&style.resolve(3).padding->left==3.f);
    CHECK(style.resolve(4).foreground==(Color{0,0,255}));
    CHECK(style.resolve(5).foreground==(Color{0,0,0}));
    CHECK(throws([&]{style.setDocumentStyles({{false,"@media (width>0px){@import 'bad.css';}"}});}));
    CHECK(style.resolve(2).width==14.f);
    CHECK(throws([&]{style.scopedInline(3,"@media (width>0px){@property --x{syntax:\"*\";inherits:false}}");}));
    CHECK(throws([&]{style.scopedInline(3,"@media (width>0px){@layer a{Label{color:red}}}");}));
    style.viewport({800,600});CHECK(style.resolve(2).width==28.f);
  }

  void cssRuntimeSupportsGroups() {
    using namespace ladybyte::ui;using ladybyte::graphics::Color;
    const auto head=document::makeHead(document::Style(R"CSS(
      Label{color:black}
      @supports (ladybyte-unknown-feature:yes){@layer high;#head-child{invalid:bad}}
      @layer low{#head-child{color:red}} @layer high{#head-child{color:blue}}
      @supports (color:red) and selector(Panel) {
        @media (width >= 700px){@property --head-feature{syntax:"<length>";inherits:false;initial-value:28px}}
        @media (width < 700px){@property --head-feature{syntax:"<length>";inherits:false;initial-value:14px}}
      }
      #head-child{width:var(--head-feature,5px);height:30px}
    )CSS"));
    ios_detail::StyleTree style([](const std::string&){return "";},{},{});
    style.add(1,Type::Panel);style.add(2,Type::Panel);style.identity(2,"head-child");style.place(2,1);
    style.add(3,Type::Panel);style.place(3,1);style.boundary(3,true);
    style.add(4,Type::Label);style.place(4,3);
    style.add(5,Type::Label);style.place(5,1);
    style.setDocumentStyles(head.styles());
    CHECK(style.scopedInline(3,R"CSS(
      @supports (ladybyte-unknown-feature:yes){:scope{padding:99px}}
      @supports (color:red){
        @media (width >= 700px){:scope{padding:9px;& > Label{color:red}}}
        @media (width < 700px){:scope{padding:3px;& > Label{color:blue}}}
      }
    )CSS"));
    style.viewport({800,600});CHECK(style.resolve(2).width==28.f);CHECK(style.resolve(2).foreground==(Color{0,0,255}));
    CHECK(style.resolve(3).padding&&style.resolve(3).padding->left==9.f);
    CHECK(style.resolve(4).foreground==(Color{255,0,0}));CHECK(style.resolve(5).foreground==(Color{0,0,0}));
    style.viewport({600,800});CHECK(style.resolve(2).width==14.f);CHECK(style.resolve(3).padding&&style.resolve(3).padding->left==3.f);
    CHECK(style.resolve(4).foreground==(Color{0,0,255}));CHECK(style.resolve(5).foreground==(Color{0,0,0}));
    for(auto invalid:{"@supports (ladybyte-unknown-feature:yes){@import 'bad.css';}",
        "@supports (background-image:url(missing.png)){Label{color:red}}",
        "@supports (ladybyte-unknown-feature:yes){Label{background:u/**/rl(x)}}",
        "@supports-x (color:red){Label{color:red}}"})
      CHECK(throws([&]{style.setDocumentStyles({{false,invalid}});}));
    CHECK(style.resolve(2).width==14.f);
    CHECK(throws([&]{style.scopedInline(3,"@supports (ladybyte-unknown-feature:yes){@property --x{syntax:\"*\";inherits:false}}");}));
    CHECK(throws([&]{style.scopedInline(3,"@supports (ladybyte-unknown-feature:yes){@layer a{Label{color:red}}}");}));
    style.viewport({800,600});CHECK(style.resolve(2).width==28.f);
  }

  void cssMediaHostPreferences() {
    using namespace ladybyte::ui;using ladybyte::graphics::Color;
    ios_detail::StyleTree style([](const std::string&) { return R"CSS(
      @property --dpi {syntax:"<length>";inherits:false;initial-value:11px}
      @media (min-resolution:2dppx){
        @property --dpi {syntax:"<length>";inherits:false;initial-value:22px}
        #preferences{padding:8px}
      }
      @media (prefers-color-scheme:light){#preferences{color:green}}
      @media (prefers-color-scheme:dark){#preferences{color:red}}
      #preferences{width:var(--dpi);height:30px}
    )CSS"; },{},{ "app://preferences.css" });
    // No density callback cost in a document without media queries.
    ios_detail::StyleTree quiet([](const std::string&){return "Panel{color:red}";},{},{"app://quiet.css"});
    int densityCalls=0;quiet.setMediaResolutionLookup([&]()->std::optional<double>{++densityCalls;return 2;});
    quiet.add(1,Type::Panel);quiet.viewport({800,600});(void)quiet.resolve(1);
    CHECK(densityCalls==0);
    bool dark=false;double density=1;
    style.setPreferredDarkLookup([&]{return dark;});
    style.setMediaResolutionLookup([&]()->std::optional<double>{return density;});
    // An app-selected dark theme is not a system media preference.
    auto light=materialTokens("light"),forcedDark=materialTokens("dark");
    style.setThemeTokens(forcedDark,light,forcedDark);
    style.add(1,Type::Panel);style.add(2,Type::Panel);style.identity(2,"preferences");style.place(2,1);
    CHECK(style.viewport({800,600}));
    auto initial=style.resolve(2);CHECK(initial.width==11.f);CHECK(initial.foreground==(Color{0,128,0}));
    // A prior widget resolve must not consume the full-tree host-change
    // notification for the bridge when the logical viewport is unchanged.
    dark=true;density=2;
    auto changed=style.resolve(2);CHECK(changed.width==22.f);CHECK(changed.foreground==(Color{255,0,0}));
    CHECK(changed.padding&&changed.padding->left==8.f);
    CHECK(style.viewport({800,600}));CHECK(!style.viewport({800,600}));
    style.setThemeTokens(light,light,forcedDark);
    CHECK(style.resolve(2).foreground==(Color{255,0,0}));
    dark=false;density=1;
    CHECK(style.viewport({800,600}));
    CHECK(style.resolve(2).width==11.f);
    CHECK(style.resolve(2).foreground==(Color{0,128,0}));
  }

  void cssReducedMotionHostPreference() {
    using namespace ladybyte::ui;using ladybyte::graphics::Color;
    using RT=ladybyte::core::RichText;using Tag=ladybyte::core::InlineTag;
    ios_detail::StyleTree style([](const std::string&) { return R"CSS(
    @property --motion-size {syntax:"<length>";inherits:false;initial-value:13px}
    #motion {width:var(--motion-size);height:40px}
    @media (prefers-reduced-motion:reduce) {
      @layer high,low;
      @property --motion-size {syntax:"<length>";inherits:false;initial-value:39px}
      #motion {padding:8px}
      #motion-rich Span {font-size:23px;color:red}
      Panel#motion::before {content:"";width:12px;height:7px;background-color:green}
    }
    @layer low{#motion{color:red}} @layer high{#motion{color:blue}}
    @media (prefers-reduced-motion:no-preference) {
      @property --motion-size {syntax:"<length>";inherits:false;initial-value:27px}
      #motion-rich Span {font-size:17px;color:blue}
    }
    @media not (prefers-reduced-motion) {#motion{padding:3px}}
    )CSS"; },{},{ "app://motion.css" });
    ios_detail::StyleTree quiet([](const std::string&){return "Panel{color:red}";},{},{"app://quiet.css"});
    int calls=0;quiet.setReducedMotionLookup([&]()->std::optional<bool>{++calls;return true;});
    quiet.add(1,Type::Panel);quiet.viewport({800,600});(void)quiet.resolve(1);
    CHECK(!quiet.refreshMediaEnvironment());CHECK(calls==0);
    std::optional<bool> reduce;
    style.setReducedMotionLookup([&]{return reduce;});
    style.add(1,Type::Panel);style.add(2,Type::Panel);style.identity(2,"motion");style.place(2,1);
    style.add(3,Type::P);style.identity(3,"motion-rich");style.place(3,1);
    auto rich=RT::mark(Tag::Span,RT::text("Motion"));style.richText(3,&rich);
    auto runs=[&]{return rich.runs(true,style.richResolver(3,{16.f,false,false},rich),style.richInitial(3));};
    CHECK(style.viewport({800,600}));
    auto unknown=style.resolve(2);CHECK(unknown.width==13.f);CHECK(!unknown.padding||unknown.padding->left==0.f);
    CHECK(!unknown.generatedText[0].present);
    reduce=false;CHECK(style.refreshMediaEnvironment());CHECK(!style.refreshMediaEnvironment());
    auto normal=style.resolve(2);CHECK(normal.width==27.f);CHECK(normal.padding&&normal.padding->left==3.f);
    CHECK(normal.foreground==(Color{0,0,255}));CHECK(runs()[0].style.scale==17.f/16.f);
    reduce=true;
    // Resolving a widget first must not consume the full-tree notification.
    auto reduced=style.resolve(2);CHECK(reduced.width==39.f);CHECK(reduced.padding&&reduced.padding->left==8.f);
    CHECK(reduced.foreground==(Color{255,0,0}));CHECK(reduced.generatedText[0].width==12.f);
    CHECK(runs()[0].style.scale==23.f/16.f);
    CHECK(style.refreshMediaEnvironment());CHECK(!style.refreshMediaEnvironment());
    reduce=false;CHECK(style.viewport({800,600}));CHECK(!style.viewport({800,600}));
    CHECK(style.resolve(2).width==27.f);CHECK(!style.resolve(2).generatedText[0].present);
    reduce.reset();CHECK(style.refreshMediaEnvironment());CHECK(!style.refreshMediaEnvironment());
    CHECK(style.resolve(2).width==13.f);
    CHECK(!style.resolve(2).padding||style.resolve(2).padding->left==0.f);
  }

  void cssInputHostCapabilities() {
    using namespace ladybyte::ui;using ladybyte::graphics::Color;using P= ladybyte::css::MediaPointer;
    using RT=ladybyte::core::RichText;using Tag=ladybyte::core::InlineTag;
    ios_detail::StyleTree style([](const std::string&) { return R"CSS(
    @property --input-size {syntax:"<length>";inherits:false;initial-value:13px}
    #input-media {width:var(--input-size);height:40px}
    @media (pointer:coarse) {@property --input-size {syntax:"<length>";inherits:false;initial-value:27px}}
    @media (pointer:fine) {@property --input-size {syntax:"<length>";inherits:false;initial-value:39px}}
    @media (any-pointer:coarse) and (any-pointer:fine) {
      @layer high,low;
      Panel#input-media::before {content:"";width:12px;height:7px;background-color:green}
    }
    @layer low{#input-media{color:red}} @layer high{#input-media{color:blue}}
    @media (hover:hover) {#input-rich Span {font-size:23px;color:red}}
    @media (hover:none) {#input-rich Span {font-size:17px;color:blue}}
    @media (any-hover) {#input-media{padding:8px}}
    @media not (any-hover) {#input-media{padding:3px}}
    )CSS"; },{},{ "app://input-media.css" });
    ios_detail::StyleTree quiet([](const std::string&){return "Panel{color:red}";},{},{"app://quiet.css"});
    int calls=0;quiet.setInputCapabilitiesLookup([&]{++calls;return ladybyte::css::MediaInputCapabilities{.primaryPointer=P::Coarse};});
    quiet.add(1,Type::Panel);quiet.viewport({800,600});(void)quiet.resolve(1);
    CHECK(!quiet.refreshMediaEnvironment());CHECK(calls==0);
    ladybyte::css::MediaInputCapabilities input;
    style.setInputCapabilitiesLookup([&]{return input;});
    style.add(1,Type::Panel);style.add(2,Type::Panel);style.identity(2,"input-media");style.place(2,1);
    style.add(3,Type::P);style.identity(3,"input-rich");style.place(3,1);
    auto rich=RT::mark(Tag::Span,RT::text("Pointer"));style.richText(3,&rich);
    auto runs=[&]{return rich.runs(true,style.richResolver(3,{16.f,false,false},rich),style.richInitial(3));};
    CHECK(style.viewport({800,600}));
    CHECK(style.resolve(2).width==13.f);
    using portable_detail::UIKitInputHost;
    using portable_detail::uiKitInputCapabilities;
    // Mac-hosted iOS/Catalyst or a non-touch idiom must not fabricate a
    // touchscreen even if a possibly emulated mouse is in the inventory.
    CHECK(uiKitInputCapabilities(UIKitInputHost::Unclassified,true)==ladybyte::css::MediaInputCapabilities{});
    input=uiKitInputCapabilities(UIKitInputHost::Touch,false);
    CHECK(input.primaryPointer==P::Coarse);CHECK(input.primaryHover==false);
    CHECK(input.anyCoarse==true);CHECK(!input.anyFine.has_value());CHECK(!input.anyHover.has_value());
    CHECK(style.refreshMediaEnvironment());CHECK(style.resolve(2).width==27.f);
    CHECK(!style.resolve(2).generatedText[0].present);
    CHECK(!style.resolve(2).padding||style.resolve(2).padding->left==0.f);
    CHECK(runs()[0].style.scale==17.f/16.f);
    input=uiKitInputCapabilities(UIKitInputHost::Touch,true);
    auto mixed=style.resolve(2);CHECK(mixed.width==27.f);CHECK(mixed.padding&&mixed.padding->left==8.f);
    CHECK(mixed.foreground==(Color{255,0,0}));CHECK(mixed.generatedText[0].width==12.f);
    CHECK(runs()[0].style.scale==17.f/16.f);
    // Resolving a widget must not consume the full-tree host notification.
    CHECK(style.refreshMediaEnvironment());CHECK(!style.refreshMediaEnvironment());
    // Disconnect: retain the direct-touch primary, remove mouse-positive
    // facts and recascade without a viewport change or a spurious none.
    input=uiKitInputCapabilities(UIKitInputHost::Touch,false);
    CHECK(style.refreshMediaEnvironment());CHECK(!style.refreshMediaEnvironment());
    CHECK(style.resolve(2).width==27.f);
    CHECK(!style.resolve(2).generatedText[0].present);
    CHECK(!style.resolve(2).padding||style.resolve(2).padding->left==0.f);
    CHECK(runs()[0].style.scale==17.f/16.f);
    using portable_detail::MacHidDeviceFacts;
    using portable_detail::MacInputFacts;
    using portable_detail::macPhysicalHidTransport;
    CHECK(macPhysicalHidTransport("USB"));CHECK(macPhysicalHidTransport("SPI"));
    CHECK(macPhysicalHidTransport("Bluetooth"));CHECK(macPhysicalHidTransport("Bluetooth Low Energy"));
    CHECK(!macPhysicalHidTransport("Virtual"));CHECK(!macPhysicalHidTransport(""));
    MacHidDeviceFacts touchScreen{.physicalTransport=true,.usagePairsComplete=true};
    touchScreen.observeUsage(0x0d,0x04);touchScreen.observeUsage(0x01,0x02);
    MacHidDeviceFacts pen{.physicalTransport=true,.usagePairsComplete=true};
    pen.observeUsage(0x0d,0x02);pen.observeUsage(0x01,0x02);
    MacHidDeviceFacts synthetic{.physicalTransport=true,.synthetic=true,.usagePairsComplete=true};
    synthetic.observeUsage(0x01,0x02);
    MacHidDeviceFacts incomplete{.physicalTransport=true};
    incomplete.observeUsage(0x01,0x02);
    MacHidDeviceFacts virtualMouse{.usagePairsComplete=true};
    virtualMouse.observeUsage(0x01,0x02);
    MacInputFacts mac;
    mac.observe(pen);mac.observe(synthetic);mac.observe(incomplete);mac.observe(virtualMouse);
    CHECK(mac.capabilities()==ladybyte::css::MediaInputCapabilities{});
    mac.observe(touchScreen);
    input=mac.capabilities();CHECK(input.anyCoarse==true);
    CHECK(!input.primaryPointer.has_value());CHECK(!input.anyFine.has_value());CHECK(!input.anyHover.has_value());
    CHECK(style.refreshMediaEnvironment());CHECK(style.resolve(2).width==13.f);
    CHECK(!style.resolve(2).generatedText[0].present);
    MacHidDeviceFacts trackpad{.physicalTransport=true,.usagePairsComplete=true};
    trackpad.observeUsage(0x0d,0x05);
    mac.observe(trackpad);
    input=mac.capabilities();
    CHECK(input.primaryPointer==P::Fine);CHECK(input.primaryHover==true);
    CHECK(input.anyCoarse==true);CHECK(input.anyFine==true);CHECK(input.anyHover==true);
    CHECK(style.refreshMediaEnvironment());CHECK(style.resolve(2).width==39.f);
    CHECK(style.resolve(2).generatedText[0].width==12.f);CHECK(runs()[0].style.scale==23.f/16.f);
    // Removal resamples a new inventory, retaining mouse evidence without
    // pretending that an unenumerated Sidecar/pen/touch surface is absent.
    MacHidDeviceFacts mouse{.physicalTransport=true,.usagePairsComplete=true};
    mouse.observeUsage(0x01,0x02);
    MacInputFacts mouseOnly;mouseOnly.observe(mouse);input=mouseOnly.capabilities();
    CHECK(input.primaryPointer==P::Fine);CHECK(input.anyFine==true);
    CHECK(!input.anyCoarse.has_value());
    CHECK(style.refreshMediaEnvironment());CHECK(style.resolve(2).width==39.f);
    CHECK(!style.resolve(2).generatedText[0].present);CHECK(!style.refreshMediaEnvironment());
    input={.primaryPointer=P::Fine,.primaryHover=true,.anyCoarse=false,.anyFine=true,.anyHover=true};
    CHECK(style.refreshMediaEnvironment());CHECK(style.resolve(2).width==39.f);
    CHECK(style.resolve(2).foreground==(Color{0,0,255}));CHECK(!style.resolve(2).generatedText[0].present);
    CHECK(runs()[0].style.scale==23.f/16.f);
    input={.anyCoarse=false,.anyFine=false};
    CHECK(style.viewport({800,600}));CHECK(!style.viewport({800,600}));
    CHECK(style.resolve(2).width==13.f);CHECK(style.resolve(2).padding&&style.resolve(2).padding->left==3.f);
    input={};CHECK(style.refreshMediaEnvironment());CHECK(style.resolve(2).width==13.f);
    CHECK(!style.resolve(2).padding||style.resolve(2).padding->left==0.f);
  }

  void cssForcedColorAdjustment() {
    using namespace ladybyte::ui;using A=detail::ForcedColorAdjust;
    using RT=ladybyte::core::RichText;using Tag=ladybyte::core::InlineTag;
    ios_detail::StyleTree style([](const std::string&) {return R"CSS(
      :root{forced-color-adjust:none}
      @layer base{#child{forced-color-adjust:preserve-parent-color}}
      @layer high{#child{forced-color-adjust:auto;forced-color-adjust:revert-layer}}
      #rich{color:red}
      #inline{forced-color-adjust:var(--mode,auto)}
      Panel#child::before{content:"Visible";forced-color-adjust:initial;color:inherit}
      TextInput#hint::placeholder{forced-color-adjust:none;color:inherit}
      Li#marker::marker{forced-color-adjust:auto;color:blue}
      Dialog#dialog::backdrop{forced-color-adjust:preserve-parent-color;color:inherit;background-color:currentColor}
    )CSS";},{},{"app://adjust.css"});
    style.add(1,Type::Panel);style.add(2,Type::Panel);style.identity(2,"child");style.place(2,1);
    style.add(3,Type::P);style.identity(3,"rich");style.place(3,2);
    style.add(4,Type::TextInput);style.identity(4,"hint");style.place(4,2);
    style.add(5,Type::Li);style.identity(5,"marker");style.place(5,2);
    style.add(6,Type::Dialog);style.identity(6,"dialog");style.place(6,2);
    style.viewport({800,600});
    CHECK(style.resolve(1).forcedColorAdjust==A::None);
    CHECK(style.resolve(2).forcedColorAdjust==A::PreserveParentColor);
    CHECK(style.resolve(3).forcedColorAdjust==A::PreserveParentColor);
    CHECK(style.resolve(3).foreground==(ladybyte::graphics::Color{255,0,0}));
    CHECK(style.resolve(2).generatedText[0].adjustment==A::Auto);
    CHECK(style.resolve(4).placeholderPresentation.adjustment==A::None);
    CHECK(style.resolve(4).placeholderPresentation.inherits);
    CHECK(!style.resolve(5).markerPresentation.adjustment);
    CHECK(style.resolve(6).backdropPresentation.adjustment==A::PreserveParentColor);
    CHECK(style.resolve(6).backdropPresentation.currentColor);
    auto rich=RT::mark(Tag::Span,RT::mark(Tag::Span,RT::text("Inherited"),{{"id","nested"}}),
      {{"id","inline"},{"style","--mode:none;forced-color-adjust:var(--mode)"}});
    style.richText(3,&rich);
    auto colors=std::make_shared<detail::RichColorStates>();
    auto runs=rich.runs(true,style.richResolver(3,{16.f,false,false},rich,colors));
    CHECK(!runs.empty());
    unsigned checked=0;
    for(const auto& [node,state]:*colors)
      if(node->attribute("id")=="nested"||node->attribute("id")=="inline") {
        CHECK(state.forcedColorAdjust==A::None);++checked;
      }
    CHECK(checked==2);
    CHECK(!detail::basicSupportsEnvironment().declaration("forced-color-adjust","none"));
  }

  void cssAppleForcedUsedColors() {
    using namespace ladybyte::ui;using ladybyte::graphics::Color;
    using C=detail::SystemColor;using A=detail::ForcedColorAdjust;
    ios_detail::StyleTree style([](const std::string&) {return R"CSS(
      #root{color:#c8141e;background-color:currentColor}
      #normal{color:inherit;background-color:rgba(20,30,40,.5)}
      #none{forced-color-adjust:none;background:#123456}
      #preserve{forced-color-adjust:preserve-parent-color;color:inherit;background:currentColor}
      #system{forced-color-adjust:none;color:LinkText;background-color:Field}
      #disabled{color:#445566}
      #inherit{color:inherit;background-color:red}
      #system-button{color:LinkText;background-color:red}
      #explicit-fill{background-color:Field}
      #role-parent{color:LinkText}
      #preserve-button{color:inherit;forced-color-adjust:preserve-parent-color;background-color:red}
      #unknown{forced-color-adjust:none}
      #unknown-child{color:inherit;forced-color-adjust:preserve-parent-color}
      @media (forced-colors:active){#root{width:333px}}
    )CSS";},{},{"app://forced-used.css"});
    style.add(1,Type::Panel);style.identity(1,"root");
    style.add(2,Type::Label);style.identity(2,"normal");style.place(2,1);
    style.add(3,Type::Label);style.identity(3,"none");style.place(3,1);
    style.add(4,Type::Label);style.identity(4,"preserve");style.place(4,1);
    style.add(5,Type::Label);style.identity(5,"system");style.place(5,1);
    style.add(6,Type::Panel);
    style.add(7,Type::Button);style.place(7,6);
    style.add(8,Type::TextInput);style.identity(8,"disabled");style.place(8,6);
    style.add(9,Type::Panel);style.identity(9,"unknown");
    style.add(10,Type::Label);style.identity(10,"unknown-child");style.place(10,9);
    style.add(11,Type::Button);style.identity(11,"inherit");style.place(11,1);
    style.add(12,Type::TextInput);style.identity(12,"inherit");style.place(12,1);
    style.add(13,Type::Button);style.identity(13,"system-button");style.place(13,1);
    style.add(14,Type::Button);style.identity(14,"explicit-fill");style.place(14,1);
    style.add(15,Type::Panel);style.identity(15,"role-parent");style.place(15,1);
    style.add(16,Type::Button);style.identity(16,"inherit");style.place(16,15);
    style.add(17,Type::Button);style.identity(17,"preserve-button");style.place(17,1);
    style.viewport({640,480});
    const Color red{200,20,30},canvas{235,240,245},canvasInk{10,20,30},buttonFace{210,220,230},
      buttonInk{40,50,60},field{215,225,235},fieldInk{75,85,95},gray{95,96,98},link{40,90,160};
    style.setSystemColorLookup([](int, C role,const detail::BasicCssStyle&) -> std::optional<Color> {
      if(role==C::LinkText)return Color{7,8,9};
      if(role==C::Field)return Color{100,110,120};
      return std::nullopt;
    });
    const auto inactive=style.resolve(1);
    CHECK(style.resolveUsed(1).style==inactive);CHECK(!style.resolveUsed(1).ink);
    CHECK(style.resolve(5).foreground==(Color{7,8,9}));
    auto palette=std::make_shared<detail::ForcedPalette>();
    CHECK(!style.setForcedPaletteForTesting(palette));
    for(std::size_t n=0;n<detail::ForcedPalette::size;++n)
      palette->set(static_cast<C>(n),Color{static_cast<std::uint8_t>(n+1),31,71});
    palette->set(C::Canvas,canvas);palette->set(C::CanvasText,canvasInk);
    palette->set(C::ButtonFace,buttonFace);palette->set(C::ButtonText,buttonInk);
    palette->set(C::Field,field);palette->set(C::FieldText,fieldInk);palette->set(C::GrayText,gray);palette->set(C::LinkText,link);
    CHECK(style.setForcedPaletteForTesting(palette));
    const auto root=style.resolveUsed(1);
    CHECK(root.style.foreground==canvasInk);CHECK(root.ink->role==C::CanvasText);
    CHECK(root.style.background==canvas);CHECK(root.surface->role==C::Canvas);
    CHECK(!root.style.backgroundCurrentColor);
    CHECK(ios_detail::backgroundPaint(root.style,true,true).scene==canvas);
    CHECK(style.resolve(1)==inactive);CHECK(style.resolve(1).backgroundCurrentColor);
    CHECK(!style.resolve(1).width); // no native forced-colors media activation
    const auto normal=style.resolveUsed(2);
    CHECK(normal.style.foreground==canvasInk);CHECK(normal.style.background==(Color{235,240,245,128}));
    CHECK(normal.style.backgroundValue==style.resolve(2).backgroundValue);
    CHECK(style.resolve(2).foreground==red);
    const auto none=style.resolveUsed(3);
    CHECK(none.style.foreground==red);CHECK(none.style.background==(Color{18,52,86}));
    CHECK(!none.ink->role);
    const auto preserve=style.resolveUsed(4);
    CHECK(preserve.style.foreground==canvasInk);CHECK(preserve.style.background==canvasInk);
    CHECK(preserve.ink->role==C::CanvasText);CHECK(style.resolve(4).foreground==red);
    const auto system=style.resolveUsed(5);
    CHECK(system.style.foreground==link);CHECK(system.style.background==field);
    CHECK(system.ink->role==C::LinkText);CHECK(system.surface->role==C::Field);
    CHECK(style.resolveUsed(6).style.background==canvas);
    CHECK(style.resolveUsed(7).style.foreground==buttonInk);CHECK(style.resolveUsed(7).style.background==buttonFace);
    CHECK(style.resolveUsed(8,{.disabled=true}).style.foreground==gray);
    CHECK(style.resolveUsed(8,{.disabled=true}).style.background==field);
    CHECK(style.resolveUsed(11).style.foreground==buttonInk);CHECK(style.resolveUsed(11).style.background==buttonFace);
    CHECK(style.resolveUsed(11,{.disabled=true}).style.foreground==gray);
    CHECK(style.resolveUsed(11,{.disabled=true}).style.background==buttonFace);
    CHECK(style.resolveUsed(12).style.foreground==fieldInk);CHECK(style.resolveUsed(12).style.background==field);
    CHECK(style.resolveUsed(13).style.foreground==link);CHECK(style.resolveUsed(13).style.background==buttonFace);
    CHECK(style.resolveUsed(14).style.background==field);
    CHECK(style.resolveUsed(16).style.foreground==link);CHECK(style.resolveUsed(16).style.background==buttonFace);
    CHECK(style.resolveUsed(17).style.foreground==canvasInk);CHECK(style.resolveUsed(17).style.background==(Color{255,0,0}));
    CHECK(style.resolve(11).foreground==red);CHECK(style.resolve(11).background==(Color{255,0,0}));
    CHECK(!style.resolveUsed(9).ink);CHECK(!style.resolveUsed(10).ink);
    CHECK(!style.resolveUsed(10).style.foreground);
    auto replacement=std::make_shared<detail::ForcedPalette>(*palette);
    replacement->set(C::CanvasText,Color{12,34,56});
    CHECK(style.setForcedPaletteForTesting(replacement));
    CHECK(style.resolveUsed(2).style.foreground==(Color{12,34,56}));CHECK(style.resolve(2).foreground==red);
    style.setThemeTokens(materialTokens("dark"));
    CHECK(style.resolveUsed(7).style.foreground==buttonInk);
    CHECK(style.setForcedPaletteForTesting({}));
    CHECK(style.resolveUsed(7).style==style.resolve(7));CHECK(!style.resolveUsed(7).ink);
    style.setThemeTokens(std::nullopt);
    CHECK(style.resolveUsed(1).style==inactive);
    CHECK(style.resolve(5).foreground==(Color{7,8,9}));
  }

  void cssAppleForcedFrameAndFocus() {
    using namespace ladybyte::ui;using ladybyte::graphics::Color;
    using namespace ios_detail;using C=detail::SystemColor;
    StyleTree style([](const std::string&) {return R"CSS(
      #root{color:#c8141e;background:rgba(20,30,40,.5)}
      #button{color:inherit;border:3px solid red;border-radius:4px 8px;padding:7px;outline:1px dotted blue}
      #system{border:2px solid LinkText}
      #current{border:2px solid currentColor}
      #mixed{border:2px solid red;border-right-color:blue}
      #opt{forced-color-adjust:none;border:2px solid red;background:blue}
      #plain{color:inherit}
    )CSS";},{},{"app://forced-frame.css"});
    style.add(1,Type::Panel);style.identity(1,"root");
    for(int id=2;id<=7;++id){style.add(id,Type::Button);style.place(id,1);}
    style.identity(2,"button");style.identity(3,"system");style.identity(4,"current");
    style.identity(5,"mixed");style.identity(6,"opt");style.identity(7,"plain");
    style.setSystemColorLookup([](int,C role,const detail::BasicCssStyle&) -> std::optional<Color> {
      if(role==C::LinkText)return Color{7,8,9};return {};
    });
    const auto author=style.resolve(2);
    const auto originalBorder=uniformBorder(author);
    CHECK(!style.requiresFocusRefresh());
    CHECK(style.resolveUsed(2).style==author);
    CHECK(presentationBorder(originalBorder,style.resolveUsed(2))==originalBorder);
    CHECK(!style.resolveUsed(2).focusRing);
    auto palette=std::make_shared<detail::ForcedPalette>();
    for(std::size_t n=0;n<detail::ForcedPalette::size;++n)
      palette->set(static_cast<C>(n),Color{static_cast<std::uint8_t>(n+1),31,71});
    CHECK(style.setForcedPaletteForTesting(palette));CHECK(style.requiresFocusRefresh());
    auto used=style.resolveUsed(2,{},author);
    auto border=presentationBorder(originalBorder,used);
    CHECK(border.color==palette->get(C::ButtonBorder));CHECK(border.width==originalBorder.width);
    CHECK(border.radius==originalBorder.radius);CHECK(border.mixedCorners==originalBorder.mixedCorners);
    CHECK(border.cornerShape==originalBorder.cornerShape);CHECK(border.outline==originalBorder.outline);
    CHECK(used.style.padding==author.padding);CHECK(used.style.frame.outline==author.frame.outline);
    CHECK(style.resolve(2)==author);CHECK(!used.focusRing);
    CHECK(style.resolveUsed(2,{.disabled=true}).style.frame.sides[0].color==palette->get(C::GrayText));
    CHECK(presentationBorder(uniformBorder(style.resolve(3)),style.resolveUsed(3)).color==palette->get(C::LinkText));
    CHECK(presentationBorder(uniformBorder(style.resolve(4)),style.resolveUsed(4)).color==palette->get(C::ButtonText));
    const auto mixed=uniformBorder(style.resolve(5));
    CHECK(mixed.mixedSides);CHECK(presentationBorder(mixed,style.resolveUsed(5)).mixedSides);
    CHECK(presentationBorder(mixed,style.resolveUsed(5)).width==mixed.width);
    CHECK(presentationBorder(uniformBorder(style.resolve(6)),style.resolveUsed(6)).color==(Color{255,0,0}));
    CHECK(style.resolveUsed(7).style.frame==style.resolve(7).frame); // no invented geometry
    auto root=backgroundPaint(style.resolveUsed(1).style,true,true);
    auto canvas=*palette->get(C::Canvas);canvas.alpha=128;
    CHECK(root.scene==canvas);CHECK(!root.surface);CHECK(root.suppressNative);
    CHECK(!backgroundPaint(style.resolveUsed(1).style,true,false).scene);
    CHECK(style.focus(2,true));
    CHECK(style.resolveUsed(2).focusRing==palette->get(C::Highlight));CHECK(style.resolve(2)==author);
    CHECK(!style.resolveUsed(3).focusRing);CHECK(!style.resolveUsed(2,{.disabled=true}).focusRing);
    CHECK(style.focus(2,false));CHECK(!style.resolveUsed(2).focusRing);
    CHECK(style.focus(6,true));CHECK(!style.resolveUsed(6).focusRing);
    CHECK(style.focus(7,true));CHECK(style.resolveUsed(7).focusRing==palette->get(C::Highlight));
    auto replacement=std::make_shared<detail::ForcedPalette>(*palette);
    replacement->set(C::Highlight,Color{4,5,6});
    CHECK(style.setForcedPaletteForTesting(replacement));
    CHECK(style.resolveUsed(7).focusRing==(Color{4,5,6}));
    CHECK(style.setForcedPaletteForTesting({}));
    CHECK(!style.requiresFocusRefresh());CHECK(!style.resolveUsed(7).focusRing);
    CHECK(style.resolveUsed(2).style==author);
    CHECK(presentationBorder(originalBorder,style.resolveUsed(2))==originalBorder);
  }

  void cssAppleForcedControlPaint() {
    using namespace ladybyte::ui;using ladybyte::graphics::Color;
    using namespace ios_detail;using C=detail::SystemColor;
    StyleTree style([](const std::string&) {return R"CSS(
      #root{color:#c8141e}
      #check{color:inherit} #slider{color:LinkText}
      #opt{forced-color-adjust:none;color:red}
      #preserve{forced-color-adjust:preserve-parent-color;color:inherit}
    )CSS";},{},{"app://forced-controls.css"});
    style.add(1,Type::Panel);style.identity(1,"root");
    const Type types[]={Type::CheckBox,Type::RadioButton,Type::Switch,Type::Slider,
      Type::ProgressBar,Type::Meter,Type::CheckBox,Type::Slider,Type::Label};
    const char* names[]={"check","radio","switch","slider","progress","meter","opt","preserve","label"};
    for(int i=0;i<9;++i){style.add(i+2,types[i]);style.identity(i+2,names[i]);style.place(i+2,1);}
    const auto unforced=style.resolve(2);
    CHECK(!style.resolveUsed(2).control);
    auto palette=std::make_shared<detail::ForcedPalette>();
    for(std::size_t n=0;n<detail::ForcedPalette::size;++n)
      palette->set(static_cast<C>(n),Color{static_cast<std::uint8_t>(n+1),31,71});
    const auto highlight=*palette->get(C::Highlight),on=*palette->get(C::HighlightText),
      buttonText=*palette->get(C::ButtonText),buttonFace=*palette->get(C::ButtonFace),
      border=*palette->get(C::ButtonBorder),disabled=*palette->get(C::GrayText);
    CHECK(style.setForcedPaletteForTesting(palette));
    auto check=style.resolveUsed(2);
    CHECK(check.control.has_value());CHECK(check.control->indicator==buttonText);
    CHECK(check.control->active==highlight);CHECK(check.control->track==buttonFace);
    CHECK(check.control->thumb==buttonText);CHECK(check.control->onIndicator==on);
    CHECK(check.style.foreground==buttonText);CHECK(style.resolve(2)==unforced);
    CHECK(style.attributeFlag(2,"checked",true));
    CHECK(style.resolveUsed(2).control->indicator==highlight);
    CHECK(style.resolveUsed(2).control->thumb==on);
    CHECK(style.attributeFlag(2,"checked",false));CHECK(style.attributeFlag(2,"indeterminate",true));
    CHECK(style.resolveUsed(2).control->indicator==highlight);CHECK(style.resolveUsed(2).control->onIndicator==on);
    CHECK(style.attributeFlag(2,"enabled",false));
    CHECK(style.resolveUsed(2).control->indicator==disabled);CHECK(style.resolveUsed(2).control->onIndicator==buttonFace);
    CHECK(style.attributeFlag(2,"enabled",true));
    CHECK(style.resolveUsed(3).control->indicator==buttonText);
    CHECK(style.attributeFlag(3,"checked",true));CHECK(style.resolveUsed(3).control->indicator==highlight);
    CHECK(style.resolveUsed(4).control->thumb==buttonText);
    CHECK(style.attributeFlag(4,"checked",true));CHECK(style.resolveUsed(4).control->thumb==on);
    for(int id=5;id<=7;++id) {
      auto paint=style.resolveUsed(id).control;
      CHECK(paint.has_value());CHECK(paint->active==highlight);CHECK(paint->track==border);CHECK(paint->thumb==highlight);
      CHECK(style.resolveUsed(id,{.disabled=true}).control->active==disabled);
    }
    CHECK(style.resolveUsed(5).style.foreground==palette->get(C::LinkText));
    CHECK(style.attributeFlag(6,"indeterminate",true));CHECK(style.resolveUsed(6).control->active==highlight);
    CHECK(!style.resolveUsed(8).control);CHECK(!style.resolveUsed(9).control);CHECK(!style.resolveUsed(10).control);
    CHECK(style.attributeFlag(1,"enabled",false));
    CHECK(style.resolveUsed(4).control->active==disabled);CHECK(style.resolveUsed(4).control->thumb==buttonFace);
    CHECK(style.resolveUsed(5).control->active==disabled);
    CHECK(style.attributeFlag(1,"enabled",true));
    style.setThemeTokens(materialTokens("dark"));
    const auto themed=style.resolve(4,{.checked=true});
    CHECK(style.resolveUsed(4,{.checked=true}).control->thumb==on);
    CHECK(style.resolveUsed(4,{.checked=true}).style.themeIndicator==themed.themeIndicator);
    CHECK(style.resolve(4,{.checked=true})==themed);
    auto replacement=std::make_shared<detail::ForcedPalette>(*palette);
    replacement->set(C::Highlight,Color{4,5,6});
    CHECK(style.setForcedPaletteForTesting(replacement));
    CHECK(style.resolveUsed(5).control->active==(Color{4,5,6}));
    CHECK(style.resolveUsed(4).control->active==(Color{4,5,6}));
    CHECK(style.setForcedPaletteForTesting({}));
    CHECK(!style.resolveUsed(4).control);CHECK(style.resolveUsed(4,{.checked=true}).style==style.resolve(4,{.checked=true}));
    CHECK(!style.resolveUsed(5).control);
  }

  void cssAppleForcedEditorPaint() {
    using namespace ladybyte::ui;using ladybyte::graphics::Color;
    using namespace ios_detail;using C=detail::SystemColor;
    StyleTree style([](const std::string&) {return R"CSS(
      #root{color:#c8141e}
      #literal::placeholder{color:rgb(10,20,30)}
      #inherit::placeholder{color:inherit}
      #system::placeholder{color:LinkText}
      #off::placeholder{color:inherit;forced-color-adjust:none}
      #preserve::placeholder{color:inherit;forced-color-adjust:preserve-parent-color}
      #host-off{forced-color-adjust:none}
      #host-off::placeholder{color:inherit;forced-color-adjust:initial}
      #host-none{forced-color-adjust:none}
      #system-parent{color:LinkText}
      #system-inherited{color:inherit}
      #system-inherited::placeholder{color:inherit}
      #legacy{placeholder-color:LinkText}
      #unknown{forced-color-adjust:none}
      #unknown::placeholder{forced-color-adjust:auto}
      #literal-off::placeholder{color:#123456;forced-color-adjust:none}
      #layered::placeholder{color:inherit;forced-color-adjust:var(--hint,none)}
      #caret-system{color:LinkText}
    )CSS";},{},{"app://forced-editor.css"});
    style.add(1,Type::Panel);style.identity(1,"root");
    const char* names[]={"default","literal","inherit","system","off","preserve","host-off",
      "host-none","system-parent","system-inherited","legacy","unknown","literal-off","layered","caret-system"};
    for(int i=0;i<15;++i){style.add(i+2,i==8?Type::Panel:i%2?Type::TextArea:Type::TextInput);style.identity(i+2,names[i]);
      if(i!=11)style.place(i+2,i==9?10:1);}
    const Color red{200,20,30};
    auto unforced=style.resolve(2);
    CHECK(!style.resolveUsed(2).editor);CHECK(style.resolveUsed(2).style==unforced);
    auto palette=std::make_shared<detail::ForcedPalette>();
    for(std::size_t n=0;n<detail::ForcedPalette::size;++n)
      palette->set(static_cast<C>(n),Color{static_cast<std::uint8_t>(n+1),31,71});
    const auto gray=*palette->get(C::GrayText),fieldInk=*palette->get(C::FieldText),
      link=*palette->get(C::LinkText),highlight=*palette->get(C::Highlight),
      selected=*palette->get(C::HighlightText);
    CHECK(style.setForcedPaletteForTesting(palette));
    auto editor=style.resolveUsed(2);
    CHECK(editor.style.placeholder==gray);CHECK(editor.editor.has_value());
    CHECK(editor.editor->caret==fieldInk);CHECK(editor.editor->selection==highlight);
    CHECK(editor.editor->selectedText==selected);CHECK(style.resolve(2)==unforced);
    CHECK(style.resolveUsed(3).style.placeholder==gray);CHECK(style.resolve(3).placeholder==(Color{10,20,30}));
    CHECK(style.resolveUsed(4).style.placeholder==gray);CHECK(style.resolve(4).placeholderFromText);
    CHECK(!style.resolveUsed(4).style.placeholderFromText);
    CHECK(style.resolveUsed(5).style.placeholder==link);
    CHECK(style.resolveUsed(6).style.placeholder==red);CHECK(!style.resolveUsed(6).style.placeholderFromText);
    CHECK(style.resolveUsed(7).style.placeholder==fieldInk);
    CHECK(style.resolveUsed(8).style.placeholder==gray);CHECK(!style.resolveUsed(8).editor);
    CHECK(!style.resolveUsed(9).editor);CHECK(style.resolveUsed(9).style.placeholder==style.resolve(9).placeholder);
    CHECK(style.resolveUsed(11).style.placeholder==link);
    CHECK(style.resolveUsed(12).style.placeholder==link);
    CHECK(!style.resolveUsed(13).editor);CHECK(style.resolveUsed(13).style.placeholder==gray);
    CHECK(style.resolveUsed(14).style.placeholder==(Color{18,52,86}));
    CHECK(style.resolveUsed(15).style.placeholder==red);
    CHECK(style.resolveUsed(16).editor->caret==link);
    CHECK(style.resolveUsed(2,{.disabled=true}).editor->caret==gray);
    CHECK(style.resolveUsed(2,{.disabled=true}).editor->selection==highlight);
    CHECK(style.attributeFlag(1,"enabled",false));
    CHECK(style.resolveUsed(2).editor->caret==gray);
    CHECK(style.attributeFlag(1,"enabled",true));
    auto replacement=std::make_shared<detail::ForcedPalette>(*palette);
    replacement->set(C::GrayText,Color{4,5,6});replacement->set(C::Highlight,Color{25,26,27});
    CHECK(style.setForcedPaletteForTesting(replacement));
    CHECK(style.resolveUsed(2).style.placeholder==(Color{4,5,6}));
    CHECK(style.resolveUsed(2).editor->selection==(Color{25,26,27}));
    CHECK(style.resolveUsed(6).style.placeholder==red);
    CHECK(style.setForcedPaletteForTesting({}));
    CHECK(style.resolveUsed(2).style==unforced);CHECK(!style.resolveUsed(2).editor);
    CHECK(style.resolveUsed(4).style.placeholderFromText);
  }

  void cssAppKitFieldEditorPaintOwnership() {
    using namespace ladybyte::ui::appkit_detail;
    FieldEditorPaintSession first,second;
    constexpr auto a=1u,b=2u,secure=3u,editor=10u,secureEditor=11u;
    CHECK(!first.canPaint(a,0,false,true));
    CHECK(!first.canPaint(a,editor,false,true)); // native owner not confirmed
    CHECK(first.canPaint(a,editor,true,true));
    CHECK(!first.canPaint(a,editor,true,false));
    first.begin(a,editor);
    CHECK(first.canPaint(a,editor,true,true));
    first.end(a,editor);
    // AppKit still reports current editor during commit/reentrant styles;
    // a late palette replacement cannot borrow it again.
    CHECK(!first.canPaint(a,editor,true,true));
    CHECK(!first.canPaint(a,secureEditor,false,true)); // unverified observation cannot unblock
    CHECK(!first.canPaint(a,editor,true,true));
    CHECK(second.canPaint(b,editor,true,true)); // distinct confirmed owner
    second.begin(b,editor);
    CHECK(ownsFieldEditorPaint(b,b));CHECK(!ownsFieldEditorPaint(a,b));
    CHECK(!ownsFieldEditorPaint(0,0));CHECK(!ownsFieldEditorPaint(a,0));
    CHECK(!restoreFieldEditorPaint(false,true)); // stale release
    CHECK(!restoreFieldEditorPaint(true,false)); // platform reset a channel
    CHECK(restoreFieldEditorPaint(true,true)); // our value remains
    // Reentrant blur/disable cannot reinstall until a new confirmed edit.
    second.end(b,editor);
    CHECK(!second.canPaint(b,editor,true,false));
    CHECK(!second.canPaint(b,editor,true,true));
    CHECK(!second.canPaint(b,0,false,true));
    CHECK(second.canPaint(b,editor,true,true));
    // Same object can re-enter editing without a detached poll.
    first.begin(a,editor);
    CHECK(first.canPaint(a,editor,true,true));
    first.end(a,editor);
    CHECK(!first.canPaint(a,editor,true,true));
    first.begin(a,editor);
    CHECK(first.canPaint(a,editor,true,true));
    // A native secure-field replacement has a different owner and may
    // retain/reuse the same native editor; never restore the old owner's lease.
    first.end(a,editor);
    CHECK(first.canPaint(secure,editor,true,true));
    CHECK(!ownsFieldEditorPaint(a,secure));CHECK(ownsFieldEditorPaint(secure,secure));
    first.end(secure,editor);
    CHECK(!first.canPaint(secure,editor,true,true));
    CHECK(first.canPaint(secure,secureEditor,true,true));
    CHECK(!first.canPaint(secure,secureEditor,false,true));
    // Color-channel restoration preserves changes to other channel(s).
    for(bool owner:{false,true})for(bool unchanged:{false,true})
      CHECK(restoreFieldEditorPaint(owner,unchanged)==(owner&&unchanged));
  }

  void cssAppleForcedChoicePaint() {
    using namespace ladybyte::ui;using ladybyte::graphics::Color;
    using namespace ios_detail;using C=detail::SystemColor;
    StyleTree style([](const std::string&) {return R"CSS(
      #root{color:#c8141e}
      #combo{color:LinkText;background-color:rgba(1,2,3,.5)}
      #opt{forced-color-adjust:none}
      #preserve{color:inherit;forced-color-adjust:preserve-parent-color}
      #auto{forced-color-adjust:auto}
    )CSS";},{},{"app://forced-choice.css"});
    style.add(1,Type::Panel);style.identity(1,"root");
    style.add(2,Type::ComboBox);style.identity(2,"combo");style.place(2,1);
    style.add(3,Type::Select);style.place(3,1);
    style.add(4,Type::TextInput);style.place(4,1);
    style.add(5,Type::TextArea);style.place(5,1);
    style.add(6,Type::ComboBox);style.identity(6,"opt");style.place(6,1);
    style.add(7,Type::TextInput);style.identity(7,"preserve");style.place(7,1);
    style.add(8,Type::Select);style.identity(8,"auto");style.place(8,6);
    CHECK(!style.resolveUsed(2).choice);CHECK(!style.resolveUsed(4).choice);
    auto palette=std::make_shared<detail::ForcedPalette>();
    for(std::size_t n=0;n<detail::ForcedPalette::size;++n)
      palette->set(static_cast<C>(n),Color{static_cast<std::uint8_t>(n+1),31,71});
    const auto field=*palette->get(C::Field),ink=*palette->get(C::FieldText),
      gray=*palette->get(C::GrayText),highlight=*palette->get(C::Highlight),
      highlightInk=*palette->get(C::HighlightText),buttonBorder=*palette->get(C::ButtonBorder);
    CHECK(style.setForcedPaletteForTesting(palette));
    const auto combo=style.resolveUsed(2);
    CHECK(combo.choice.has_value());CHECK(combo.choice->surface==field);CHECK(combo.choice->ink==ink);
    CHECK(combo.choice->disabledInk==gray);CHECK(combo.choice->highlight==highlight);
    CHECK(combo.choice->highlightInk==highlightInk);CHECK(combo.choice->border==buttonBorder);
    CHECK(combo.style.foreground==palette->get(C::LinkText));
    CHECK(combo.style.background->alpha==128);CHECK(combo.choice->surface.alpha==255);
    CHECK(style.resolveUsed(3).choice==combo.choice);CHECK(style.resolveUsed(4).choice==combo.choice);
    CHECK(!style.resolveUsed(5).choice);CHECK(!style.resolveUsed(6).choice);CHECK(!style.resolveUsed(7).choice);
    CHECK(style.resolveUsed(8).choice==combo.choice);
    PickerProjection projection;
    projection.begin();
    projection.group("Grouped",false);projection.append("First");projection.append("Disabled",true);projection.endGroup();
    projection.group("Disabled group",true);projection.append("Inactive");projection.endGroup();
    for(int i=0;i<25000;++i)projection.append("Item "+std::to_string(i));
    projection.commit(0);
    const auto count=projection.count(),rows=projection.rowCount();
    const auto initial=projection.initialHighlight();
    CHECK(initial==0);CHECK(projection.rowFor(0)==1);
    const auto normal=combo.choice->row(projection.row(1),false);
    CHECK(normal.background==field);CHECK(normal.foreground==ink);CHECK(!normal.highlighted);
    const auto active=combo.choice->row(projection.row(1),true);
    CHECK(active.background==highlight);CHECK(active.foreground==highlightInk);CHECK(active.highlighted);
    for(int row:{0,2,3,4}) {
      auto paint=combo.choice->row(projection.row(row),true);
      CHECK(paint.background==field);CHECK(paint.foreground==gray);CHECK(!paint.highlighted);
    }
    CHECK(projection.advance(initial,1)==3);CHECK(projection.selected()==0);
    projection.select(24999);
    const auto next=projection.initialHighlight();
    const auto lastPaint=combo.choice->row(projection.row(projection.rowFor(next)),true);
    CHECK(lastPaint==active);CHECK(projection.count()==count);CHECK(projection.rowCount()==rows);
    // Replacing a palette only changes paint, without rebuilding option
    // data, changing selected value, highlight, row count or geometry.
    const auto placement=pickerPlacement({0,0,320,640},{14,80,100,44},rows,44);
    auto replacement=std::make_shared<detail::ForcedPalette>(*palette);
    replacement->set(C::Field,Color{4,5,6});replacement->set(C::HighlightText,Color{25,26,27});
    CHECK(style.setForcedPaletteForTesting(replacement));
    const auto changed=style.resolveUsed(2).choice;
    CHECK(changed->surface==(Color{4,5,6}));CHECK(changed->row(projection.row(projection.rowFor(next)),true).foreground==(Color{25,26,27}));
    CHECK(projection.selected()==next);CHECK(projection.count()==count);
    CHECK(pickerPlacement({0,0,320,640},{14,80,100,44},rows,44)==placement);
    CHECK(style.setForcedPaletteForTesting({}));
    CHECK(!style.resolveUsed(2).choice);CHECK(!style.resolveUsed(4).choice);
    CHECK(projection.selected()==next);
  }

  void cssAppleForcedPickerPaint() {
    using namespace ladybyte::ui;using ladybyte::graphics::Color;
    using namespace ios_detail;using C=detail::SystemColor;
    StyleTree style([](const std::string&) {return R"CSS(
      #root{color:#c8141e}
      #spin{width:160px;color:LinkText;background-color:rgba(1,2,3,.5)}
      #off{forced-color-adjust:none}
      #auto{forced-color-adjust:auto}
      #preserve{color:inherit;forced-color-adjust:preserve-parent-color}
    )CSS";},{},{"app://forced-picker.css"});
    style.add(1,Type::Panel);style.identity(1,"root");
    style.add(2,Type::SpinBox);style.identity(2,"spin");style.place(2,1);
    style.add(3,Type::DatePicker);style.place(3,1);
    style.add(4,Type::ColorPicker);style.place(4,1);
    style.add(5,Type::ComboBox);style.place(5,1);
    style.add(6,Type::Panel);style.identity(6,"off");style.place(6,1);
    style.add(7,Type::DatePicker);style.place(7,6);
    style.add(8,Type::SpinBox);style.identity(8,"auto");style.place(8,6);
    style.add(9,Type::ColorPicker);style.identity(9,"preserve");style.place(9,1);
    CHECK(!style.resolveUsed(2).picker);CHECK(!style.resolveUsed(3).picker);CHECK(!style.resolveUsed(4).picker);
    auto palette=std::make_shared<detail::ForcedPalette>();
    for(std::size_t n=0;n<detail::ForcedPalette::size;++n)
      palette->set(static_cast<C>(n),Color{static_cast<std::uint8_t>(n+1),31,71});
    const auto field=*palette->get(C::Field),ink=*palette->get(C::FieldText),
      face=*palette->get(C::ButtonFace),buttonInk=*palette->get(C::ButtonText),
      gray=*palette->get(C::GrayText),highlight=*palette->get(C::Highlight),
      highlightInk=*palette->get(C::HighlightText);
    CHECK(style.setForcedPaletteForTesting(palette));
    const auto spin=style.resolveUsed(2),date=style.resolveUsed(3),well=style.resolveUsed(4);
    CHECK(spin.picker.has_value());CHECK(date.picker==spin.picker);CHECK(well.picker==spin.picker);
    CHECK(!style.resolveUsed(5).picker);CHECK(!style.resolveUsed(7).picker);CHECK(!style.resolveUsed(9).picker);
    CHECK(style.resolveUsed(8).picker==spin.picker);
    CHECK(spin.picker->field==field);CHECK(spin.picker->fieldInk==ink);
    CHECK(spin.picker->button(false)==(ForcedPickerPaint::Button{face,buttonInk}));
    CHECK(spin.picker->button(true)==(ForcedPickerPaint::Button{highlight,highlightInk}));
    CHECK(spin.picker->button(true,false)==(ForcedPickerPaint::Button{face,gray}));
    CHECK(spin.picker->accent()==highlight);
    CHECK(spin.style.foreground==palette->get(C::LinkText));
    CHECK(spin.style.background->alpha==128);CHECK(spin.picker->field.alpha==255);
    CHECK(style.resolve(2).background->alpha==128);
    for(int id:{2,3,4}) {
      auto disabled=style.resolveUsed(id,{.disabled=true});
      CHECK(disabled.picker.has_value());CHECK(disabled.picker->disabled);
      CHECK(disabled.picker->fieldInk==gray);CHECK(disabled.picker->accent()==gray);
      for(bool pressed:{false,true})CHECK(disabled.picker->button(pressed)==(ForcedPickerPaint::Button{face,gray}));
    }
    CHECK(style.attributeFlag(1,"enabled",false));
    for(int id:{2,3,4})CHECK(style.resolveUsed(id).picker->disabled);
    CHECK(style.attributeFlag(1,"enabled",true));
    // A paint revision changes neither the author's geometry nor its
    // cascade. Color picker data is not a palette operand.
    const auto author=style.resolve(2);
    auto replacement=std::make_shared<detail::ForcedPalette>(*palette);
    replacement->set(C::Field,Color{4,5,6});replacement->set(C::Highlight,Color{25,26,27});
    CHECK(style.setForcedPaletteForTesting(replacement));
    CHECK(style.resolveUsed(2).picker->field==(Color{4,5,6}));
    CHECK(style.resolveUsed(3).picker->accent()==(Color{25,26,27}));
    CHECK(style.resolveUsed(4).picker->accent()==(Color{25,26,27}));
    CHECK(style.resolve(2)==author);
    CHECK(style.setForcedPaletteForTesting({}));
    for(int id:{2,3,4,8})CHECK(!style.resolveUsed(id).picker);
  }

  void cssAppleForcedRichPaint() {
    using namespace ladybyte::ui;using ladybyte::graphics::Color;
    using namespace ios_detail;using C=detail::SystemColor;
    using RT=ladybyte::core::RichText;using Tag=ladybyte::core::InlineTag;
    auto span=[](std::string id,std::string css,RT child) {
      return RT::mark(Tag::Span,std::move(child),{{"id",std::move(id)},{"style",std::move(css)}});
    };
    StyleTree style([](const std::string&) {return R"CSS(
      #host{color:#112233;font-size:16px;line-height:1.5}
      #outer{color:rgb(161.25 32 48 / .6);background-color:rgba(240,176,192,.5)}
      #layer{--mode:none}
      @layer base{#layer{forced-color-adjust:var(--mode)}}
      @layer top{#layer{forced-color-adjust:auto;forced-color-adjust:revert-layer}}
      #unknown{forced-color-adjust:auto}
    )CSS";},{},{"app://forced-rich.css"});
    style.add(1,Type::Panel);style.add(2,Type::P);style.identity(2,"host");style.place(2,1);
    style.add(3,Type::P);style.identity(3,"unknown");
    auto rich=RT::join("Plain 😀 ",span("outer","",RT::join("Outer ",
      span("opt","forced-color-adjust:none;background-color:currentColor",RT::text("Opt ")),
      span("preserve","forced-color-adjust:preserve-parent-color;background-color:currentColor",RT::text("Preserve ")),
      span("nested","forced-color-adjust:none;color:#405060",RT::join("Custom ",
        span("reset","forced-color-adjust:auto",RT::text("Reset ")))),
      span("layer","",RT::text("Layer ")))),
      RT::mark(Tag::A,RT::mark(Tag::Strong,RT::text("Link ")),{{"href","#next"},{"id","link"}}),
      RT::mark(Tag::Mark,RT::text("Marked "),{{"id","mark"}}),
      span("system","forced-color-adjust:none;color:FieldText;background-color:Field",RT::text("System ")),
      RT::mark(Tag::Ruby,RT::join(span("rubybase","",RT::text("漢")),
        RT::mark(Tag::Rt,span("reading","forced-color-adjust:none;color:#334455",RT::text("かん"))))));
    style.richText(2,&rich);
    auto render=[&](bool used,std::shared_ptr<detail::RichColorStates> states={}) {
      return rich.runs(true,used?style.richUsedResolver(2,{16.f,false,false},rich,states):
        style.richResolver(2,{16.f,false,false},rich,states),used?style.richUsedInitial(2):style.richInitial(2));
    };
    auto describe=[](const auto& runs) {
      // Ignore segmentation caused by differing paint: every byte must
      // retain the same text, metrics, link ordinal, rise and decorations.
      std::vector<std::pair<char,ladybyte::core::InlineStyle>> bytes;
      auto visit=[&](auto&& self,const auto& row)->void {
        for(auto& run:row) {
          auto fmt=run.style;fmt.foreground.reset();fmt.background.reset();
          for(char c:run.text)bytes.emplace_back(c,fmt);
          if(run.ruby){self(self,run.ruby->base);self(self,run.ruby->annotation);}
        }
      };visit(visit,runs);return bytes;
    };
    CHECK(describe(render(true))==describe(render(false)));
    CHECK(style.richUsedInitial(2)==style.richInitial(2));
    auto palette=std::make_shared<detail::ForcedPalette>();
    for(std::size_t n=0;n<detail::ForcedPalette::size;++n)
      palette->set(static_cast<C>(n),Color{static_cast<std::uint8_t>(n+1),31,71});
    const auto canvas=*palette->get(C::Canvas),ink=*palette->get(C::CanvasText),
      mark=*palette->get(C::Mark),markInk=*palette->get(C::MarkText),
      link=*palette->get(C::LinkText),field=*palette->get(C::Field),
      fieldInk=*palette->get(C::FieldText);
    CHECK(style.setForcedPaletteForTesting(palette));
    auto authorStates=std::make_shared<detail::RichColorStates>(),usedStates=std::make_shared<detail::RichColorStates>();
    auto author=render(false,authorStates),used=render(true,usedStates);
    auto state=[&](const auto& states,std::string_view id)->const detail::RichComputedColors& {
      auto it=std::ranges::find_if(*states,[&](auto& pair){return pair.first->attribute("id")==id;});
      CHECK(it!=states->end());return it->second;
    };
    auto run=[&](const auto& runs,std::string_view part)->const RT::Run& {
      auto it=std::ranges::find_if(runs,[&](auto& r){return r.text.find(part)!=std::string::npos;});
      CHECK(it!=runs.end());return *it;
    };
    CHECK(describe(author)==describe(used));
    CHECK(run(used,"Plain").style.foreground==detail::inlineColor(ink));
    CHECK(run(author,"Plain").style.foreground==std::nullopt);
    CHECK(run(used,"Outer").style.foreground==detail::inlineColor(ink));
    auto half=canvas;half.alpha=128;
    CHECK(run(used,"Outer").style.background==detail::inlineColor(half));
    CHECK(run(used,"Opt").style.foreground==(ladybyte::core::InlineColor{161,32,48,153}));
    CHECK(run(used,"Opt").style.background==run(used,"Opt").style.foreground);
    CHECK(run(used,"Preserve").style.foreground==detail::inlineColor(ink));
    CHECK(run(used,"Preserve").style.background==detail::inlineColor(ink));
    CHECK(run(used,"Custom").style.foreground==(ladybyte::core::InlineColor{64,80,96,255}));
    CHECK(run(used,"Reset").style.foreground==detail::inlineColor(ink));
    CHECK(run(used,"Layer").style.foreground==(ladybyte::core::InlineColor{161,32,48,153}));
    CHECK(run(used,"Link").style.foreground==detail::inlineColor(link));
    CHECK(run(used,"Link").style.link==1);CHECK(run(used,"Link").style.underline);
    CHECK(run(used,"Marked").style.foreground==detail::inlineColor(markInk));
    CHECK(run(used,"Marked").style.background==detail::inlineColor(mark));
    CHECK(run(used,"System").style.foreground==detail::inlineColor(fieldInk));
    CHECK(run(used,"System").style.background==detail::inlineColor(field));
    for(auto id:{"outer","opt","preserve","nested","reset","layer","link","mark","system","rubybase","reading"}) {
      auto& a=state(authorStates,id);auto& u=state(usedStates,id);
      CHECK(a.foreground==u.foreground);CHECK(a.background==u.background);
      CHECK(a.authorForegroundPaint==u.authorForegroundPaint);CHECK(!a.usedInk);
    }
    const auto& ruby=run(used,"漢").ruby;CHECK(bool(ruby));
    CHECK(run(ruby->base,"漢").style.foreground==detail::inlineColor(ink));
    CHECK(run(ruby->annotation,"かん").style.foreground==(ladybyte::core::InlineColor{51,68,85,255}));
    CHECK(style.attributeFlag(1,"enabled",false));
    auto disabled=render(true);
    CHECK(run(disabled,"Plain").style.foreground==detail::inlineColor(*palette->get(C::GrayText)));
    CHECK(run(disabled,"Link").style.foreground==detail::inlineColor(*palette->get(C::GrayText)));
    CHECK(style.attributeFlag(1,"enabled",true));
    auto replacement=std::make_shared<detail::ForcedPalette>(*palette);
    replacement->set(C::CanvasText,Color{4,5,6});replacement->set(C::LinkText,Color{25,26,27});
    CHECK(style.setForcedPaletteForTesting(replacement));
    auto changed=render(true);CHECK(run(changed,"Plain").style.foreground==(ladybyte::core::InlineColor{4,5,6,255}));
    CHECK(run(changed,"Link").style.foreground==(ladybyte::core::InlineColor{25,26,27,255}));
    CHECK(run(changed,"Opt").style.foreground==run(used,"Opt").style.foreground);
    // A native default that cannot be converted to sRGB must stay native
    // inside an opted-out child, rather than becoming arbitrary black.
    auto unknown=span("off","forced-color-adjust:none",RT::text("Unknown"));
    style.richText(3,&unknown);
    auto unknownRuns=unknown.runs(true,style.richUsedResolver(3,{16.f,false,false},unknown),style.richUsedInitial(3));
    CHECK(!unknownRuns[0].style.foreground);
    CHECK(style.setForcedPaletteForTesting({}));
    CHECK(style.richUsedInitial(2)==style.richInitial(2));
    CHECK(describe(render(true))==describe(render(false)));
  }

  void cssAppleForcedPseudoPaint() {
    using namespace ladybyte::ui;using ladybyte::graphics::Color;
    using namespace ios_detail;using C=detail::SystemColor;using A=detail::ForcedColorAdjust;
    StyleTree style([](const std::string&) {return R"CSS(
      #root{color:#112233}
      #box{color:#a12030}
      Panel#box::before{content:"prefix";color:rgba(20,30,40,.5);background-color:rgba(50,60,70,.5);width:45px;padding:4px;border-radius:6px}
      Panel#box::after{content:"";color:inherit;background-color:currentColor;forced-color-adjust:preserve-parent-color;height:16px}
      #off{color:#445566;forced-color-adjust:none}
      Panel#off::before{content:"auto";forced-color-adjust:initial;background-color:#abcdef;color:FieldText}
      Panel#off::after{content:"off";color:inherit;background-color:currentColor}
      #direct{color:#aabbcc}
      Panel#direct::before{content:"none";forced-color-adjust:none;color:inherit;background-color:currentColor}
      Panel#direct::after{content:"explicit";forced-color-adjust:none;color:LinkText;background-color:Field}
      #marker{color:#a12030}
      #marker::marker{color:red;forced-color-adjust:none}
      #markerOff{color:#112233;forced-color-adjust:none}
      #markerOff::marker{color:red;forced-color-adjust:auto}
      #dialog{color:#123456}
      #dialog::backdrop{color:inherit;background-color:currentColor;forced-color-adjust:preserve-parent-color}
      #dialogAuto::backdrop{background-color:rgba(0,0,0,.4)}
      #dialogOff::backdrop{forced-color-adjust:none;background-color:rgba(15,25,35,.4)}
      #dialogSystem::backdrop{color:FieldText;background-color:Field}
      #defaultOff::backdrop{forced-color-adjust:none}
      #unknown{forced-color-adjust:none}
      Panel#unknown::before{content:"direct auto";forced-color-adjust:auto}
      Panel#unknown::after{content:"native"}
    )CSS";},{},{"app://forced-pseudo.css"});
    style.add(1,Type::Panel);style.identity(1,"root");
    const Type types[]={Type::Panel,Type::Panel,Type::Panel,Type::Li,Type::Li,Type::Li,
      Type::Dialog,Type::Dialog,Type::Dialog,Type::Dialog,Type::Dialog,Type::Dialog,Type::Panel};
    const char* names[]={"box","off","direct","marker","markerOff","markerDefault",
      "dialog","dialogAuto","dialogOff","dialogSystem","default","defaultOff","unknown"};
    for(int i=0;i<13;++i) {
      style.add(i+2,types[i]);style.identity(i+2,names[i]);
      if(i!=12)style.place(i+2,1);
    }
    const auto boxAuthor=style.resolve(2);
    CHECK(boxAuthor.generatedText[0].present);CHECK(boxAuthor.generatedText[1].present);
    CHECK(style.resolveUsed(2).style==boxAuthor);
    CHECK(!style.resolveUsed(12).defaultModalBackdrop);
    auto palette=std::make_shared<detail::ForcedPalette>();
    for(std::size_t n=0;n<detail::ForcedPalette::size;++n)
      palette->set(static_cast<C>(n),Color{static_cast<std::uint8_t>(n+1),31,71});
    const auto canvas=*palette->get(C::Canvas),ink=*palette->get(C::CanvasText),
      field=*palette->get(C::Field),fieldInk=*palette->get(C::FieldText),link=*palette->get(C::LinkText);
    auto half=canvas;half.alpha=128;auto scrim=canvas;scrim.alpha=102;
    CHECK(style.setForcedPaletteForTesting(palette));
    const auto box=style.resolveUsed(2);
    auto& prefix=box.style.generatedText[0];auto& suffix=box.style.generatedText[1];
    CHECK(prefix.color==ink);CHECK(prefix.background==half);
    CHECK(prefix.colorValue==boxAuthor.generatedText[0].colorValue);
    CHECK(prefix.backgroundValue==boxAuthor.generatedText[0].backgroundValue);
    CHECK(prefix.text==boxAuthor.generatedText[0].text);CHECK(prefix.width==45.f);
    CHECK(prefix.padding==boxAuthor.generatedText[0].padding);CHECK(prefix.radius==6.f);
    CHECK(prefix.resolvedLimits({300,300})==boxAuthor.generatedText[0].resolvedLimits({300,300}));
    CHECK(suffix.present);CHECK(suffix.text.empty());CHECK(suffix.height==16.f);
    CHECK(suffix.color==ink);CHECK(suffix.background==ink);
    CHECK(style.resolve(2)==boxAuthor);
    auto off=style.resolveUsed(3);
    CHECK(off.style.foreground==(Color{68,85,102}));CHECK(off.style.generatedText[0].color==fieldInk);
    CHECK(off.style.generatedText[0].background==field);
    CHECK(off.style.generatedText[1].color==(Color{68,85,102}));
    CHECK(off.style.generatedText[1].background==(Color{68,85,102}));
    auto direct=style.resolveUsed(4);
    CHECK(direct.style.foreground==ink);
    CHECK(direct.style.generatedText[0].color==(Color{170,187,204}));
    CHECK(direct.style.generatedText[0].background==(Color{170,187,204}));
    CHECK(direct.style.generatedText[1].color==link);CHECK(direct.style.generatedText[1].background==field);
    CHECK(style.resolveUsed(5).style.markerColor==ink);
    CHECK(style.resolveUsed(6).style.markerColor==(Color{255,0,0}));
    CHECK(style.resolveUsed(7).style.markerColor==ink);
    CHECK(!style.resolve(5).markerPresentation.adjustment);
    CHECK(style.resolveUsed(8).style.backdropColor==ink);
    CHECK(style.resolveUsed(9).style.backdropColor==scrim);
    CHECK(style.resolveUsed(10).style.backdropColor==(Color{15,25,35,102}));
    CHECK(style.resolveUsed(11).style.backdropColor==field);
    CHECK(!style.resolveUsed(12).style.backdropColor);
    CHECK(style.resolveUsed(12).defaultModalBackdrop==scrim);
    CHECK(!style.resolveUsed(13).defaultModalBackdrop);
    CHECK(!style.resolveUsed(14).ink);
    CHECK(style.resolveUsed(14).style.generatedText[0].color==ink);
    CHECK(!style.resolveUsed(14).style.generatedText[1].color);
    CHECK(style.resolveUsed(14).generatedNativeInk[1]);
    // Geometry and origin paint do not change, even after palette replacement.
    CHECK(style.attributeFlag(1,"enabled",false));
    CHECK(style.resolveUsed(2).style.generatedText[0].color==palette->get(C::GrayText));
    CHECK(style.resolveUsed(5).style.markerColor==palette->get(C::GrayText));
    CHECK(style.attributeFlag(1,"enabled",true));
    auto replacement=std::make_shared<detail::ForcedPalette>(*palette);
    replacement->set(C::CanvasText,Color{4,5,6});replacement->set(C::Canvas,Color{230,235,240});
    CHECK(style.setForcedPaletteForTesting(replacement));
    CHECK(style.resolveUsed(2).style.generatedText[0].color==(Color{4,5,6}));
    CHECK(style.resolveUsed(5).style.markerColor==(Color{4,5,6}));
    CHECK(style.resolveUsed(9).style.backdropColor==(Color{230,235,240,102}));
    CHECK(style.resolveUsed(12).defaultModalBackdrop==(Color{230,235,240,102}));
    CHECK(style.resolve(2)==boxAuthor);
    CHECK(style.setForcedPaletteForTesting({}));
    CHECK(boxAuthor.generatedText[0].present);CHECK(boxAuthor.generatedText[1].present);
    CHECK(style.resolveUsed(2).style==boxAuthor);CHECK(!style.resolveUsed(12).defaultModalBackdrop);
  }

  void cssAppleForcedScenePaint() {
    using namespace ladybyte::ui;using ladybyte::graphics::Color;
    using namespace ios_detail;using C=detail::SystemColor;
    StyleTree style([](const std::string&) {return R"CSS(
      #root{background-color:rgba(20,30,40,.5);width:100px;height:80px}
      #transparent{background-color:transparent}
      #system{background-color:Field}
      #off{forced-color-adjust:none;background-color:rgba(120,130,140,.4)}
      #preserve{forced-color-adjust:preserve-parent-color;background-color:transparent}
      #child{background-color:rgba(20,30,40,.5)}
      #toolbarOff{forced-color-adjust:none}
      #toolbarTransparent{background-color:transparent}
      Panel#corner::before{content:"";background-color:#ff0000;border-radius:20% / 10%;width:40px;height:20px}
      #canvas{background-color:#123456}
    )CSS";},{},{"app://forced-scene.css"});
    style.add(1,Type::Panel);style.identity(1,"root");
    style.add(2,Type::Panel);style.identity(2,"transparent");
    style.add(3,Type::Panel);style.identity(3,"system");
    style.add(4,Type::Panel);style.identity(4,"off");
    style.add(5,Type::Panel);style.identity(5,"preserve");
    style.add(6,Type::Panel);style.identity(6,"child");style.place(6,1);
    style.add(7,Type::Toolbar);style.place(7,1);
    style.add(8,Type::Toolbar);style.identity(8,"toolbarOff");style.place(8,1);
    style.add(9,Type::Toolbar);style.identity(9,"toolbarTransparent");style.place(9,1);
    style.add(10,Type::Panel);style.identity(10,"corner");style.place(10,1);
    style.add(11,Type::Canvas);style.identity(11,"canvas");style.place(11,1);
    style.add(12,Type::Panel);
    style.viewport({800,600},Insets{18,22,12,16});
    const auto author=style.resolve(1);
    CHECK(!style.forcedSceneCanvas());
    CHECK(usedBackgroundPaint(style.resolveUsed(1),true,true).scene==author.background);
    CHECK(!usedBackgroundPaint(style.resolveUsed(1),true,false).scene);
    CHECK(!usedBackgroundPaint(style.resolveUsed(7),false,true).surface);
    auto palette=std::make_shared<detail::ForcedPalette>();
    for(std::size_t n=0;n<detail::ForcedPalette::size;++n)
      palette->set(static_cast<C>(n),Color{static_cast<std::uint8_t>(n+1),31,71});
    const Color canvas{200,210,220},field{50,100,150};
    palette->set(C::Canvas,canvas);palette->set(C::Field,field);
    CHECK(style.setForcedPaletteForTesting(palette));
    CHECK(style.forcedSceneCanvas()==canvas);
    const auto root=style.resolveUsed(1);
    CHECK(root.sceneCanvas==canvas);CHECK(root.style.background->alpha==128);
    CHECK(root.style.width==100.f);CHECK(root.style.height==80.f);
    auto paint=usedBackgroundPaint(root,true,true);
    CHECK(paint.scene==canvas);CHECK(!paint.surface);CHECK(paint.suppressNative);
    CHECK(usedBackgroundPaint(root,true,false).scene==canvas);
    auto transparent=style.resolveUsed(2);
    CHECK(transparent.style.background->alpha==0);
    CHECK(usedBackgroundPaint(transparent,true,true).scene==canvas);
    CHECK(usedBackgroundPaint(style.resolveUsed(3),true,true).scene==field);
    // Verify one exact source-over operation for a different translucent
    // brush (the byte projection can retain explicit system colors).
    auto mixed=root;mixed.style.background=Color{20,30,40,128};
    CHECK(usedBackgroundPaint(mixed,true,true).scene==(Color{110,120,130,255}));
    CHECK(mixed.style.background==(Color{20,30,40,128}));
    CHECK(!usedBackgroundPaint(mixed,true,true).surface);
    CHECK(usedBackgroundPaint(mixed,false,true).surface==mixed.style.background);
    CHECK(!usedBackgroundPaint(mixed,false,true).scene);
    auto off=style.resolveUsed(4);
    CHECK(!off.sceneCanvas);CHECK(usedBackgroundPaint(off,true,true).scene==(Color{120,130,140,102}));
    CHECK(!usedBackgroundPaint(off,true,false).scene);
    CHECK(!style.resolveUsed(5).sceneCanvas);
    CHECK(usedBackgroundPaint(style.resolveUsed(5),true,true).scene==(Color{0,0,0,0}));
    CHECK(!usedBackgroundPaint(style.resolveUsed(6),false,true).scene);
    CHECK(usedBackgroundPaint(style.resolveUsed(6),false,true).surface->alpha==128);
    CHECK(usedBackgroundPaint(style.resolveUsed(7),false,true).surface==canvas);
    CHECK(usedBackgroundPaint(style.resolveUsed(7),false,true).suppressNative);
    CHECK(!usedBackgroundPaint(style.resolveUsed(8),false,true).surface);
    CHECK(usedBackgroundPaint(style.resolveUsed(9),false,true).surface->alpha==0);
    const auto cornerAuthor=style.resolve(10);
    auto corner=style.resolveUsed(10).style.generatedText[0];
    CHECK(corner.cornerShape.has_value());CHECK(corner.cornerShape==cornerAuthor.generatedText[0].cornerShape);
    CHECK(corner.background==canvas);CHECK(corner.width==40.f);CHECK(corner.height==20.f);
    CHECK(usedBackgroundPaint(style.resolveUsed(11),false,true).surface==canvas);
    CHECK(style.resolve(11).background==(Color{18,52,86}));
    CHECK(usedBackgroundPaint(style.resolveUsed(12),true,true).scene==canvas);
    CHECK(style.viewport({640,480},Insets{0,10,0,0}));
    CHECK(usedBackgroundPaint(style.resolveUsed(1),true,true).scene==canvas);
    CHECK(style.resolve(1).width==author.width);CHECK(style.resolve(1).height==author.height);
    CHECK(style.resolve(10)==cornerAuthor);
    auto changed=std::make_shared<detail::ForcedPalette>(*palette);
    changed->set(C::Canvas,Color{4,5,6});
    CHECK(style.setForcedPaletteForTesting(changed));
    CHECK(style.forcedSceneCanvas()==(Color{4,5,6}));
    CHECK(usedBackgroundPaint(style.resolveUsed(1),true,true).scene==(Color{4,5,6}));
    CHECK(style.resolveUsed(10).style.generatedText[0].background==(Color{4,5,6}));
    CHECK(style.resolve(1)==author);
    CHECK(style.setForcedPaletteForTesting({}));
    CHECK(!style.forcedSceneCanvas());CHECK(!style.resolveUsed(1).sceneCanvas);
    CHECK(usedBackgroundPaint(style.resolveUsed(1),true,true).scene==author.background);
    CHECK(!usedBackgroundPaint(style.resolveUsed(7),false,true).surface);
    CHECK(!usedBackgroundPaint(style.resolveUsed(1),true,false).scene);
  }

  void appleScreenOutputDepth() {
    using namespace ladybyte::ui::portable_detail;
    using Output=ladybyte::css::MediaOutputCapabilities;
    using Model=AppleScreenDepthModel;
    CHECK(AppleScreenDepthFacts{}.capabilities()==Output{});
    CHECK((AppleScreenDepthFacts{Model::DirectRGB,8,24}.capabilities()==Output{8,0,0}));
    // Padding/alpha bits do not change reported component precision.
    CHECK((AppleScreenDepthFacts{Model::DirectRGB,8,32}.capabilities()==Output{8,0,0}));
    CHECK((AppleScreenDepthFacts{Model::DirectRGB,10,32}.capabilities()==Output{10,0,0}));
    CHECK((AppleScreenDepthFacts{Model::DirectRGB,16,64}.capabilities()==Output{16,0,0}));
    CHECK((AppleScreenDepthFacts{Model::DirectGray,1,1}.capabilities()==Output{0,1,0}));
    CHECK((AppleScreenDepthFacts{Model::DirectGray,8,16}.capabilities()==Output{0,8,0}));
    CHECK((AppleScreenDepthFacts{Model::Unknown,8,32}.capabilities()==Output{}));
    CHECK((AppleScreenDepthFacts{Model::Unknown,8,8}.capabilities()==Output{}));
    CHECK((AppleScreenDepthFacts{Model::DirectRGB,8,8}.capabilities()==Output{}));
    CHECK((AppleScreenDepthFacts{Model::DirectRGB,8,23}.capabilities()==Output{}));
    CHECK((AppleScreenDepthFacts{Model::DirectRGB,0,32}.capabilities()==Output{}));
    CHECK((AppleScreenDepthFacts{Model::DirectRGB,-1,32}.capabilities()==Output{}));
    CHECK((AppleScreenDepthFacts{Model::DirectRGB,8,0}.capabilities()==Output{}));
    CHECK((AppleScreenDepthFacts{Model::DirectRGB,8,32,true}.capabilities()==Output{}));
    CHECK((AppleScreenDepthFacts{Model::DirectGray,9,8}.capabilities()==Output{}));
    CHECK((AppleScreenDepthFacts{Model::DirectGray,8,8,true}.capabilities()==Output{}));
    CHECK((AppleScreenDepthFacts{Model::DirectGray,0x100000000LL,0x100000000LL}.capabilities()==Output{}));
  }

  void cssUnknownAppleScreenOutput() {
    using namespace ladybyte::ui;
    ios_detail::StyleTree style([](const std::string&){return R"CSS(
      #out{width:13px;height:17px}
      @media (color){#out{width:27px}}
      @media (color:0){#out{width:39px}}
      @media not (color){#out{width:51px}}
      @media (monochrome){#out{height:33px}}
      @media (monochrome:0){#out{height:44px}}
      @media not (monochrome){#out{height:55px}}
      @media (color-index:0){#out{padding:3px}}
      @media (color-index > 0){#out{padding:9px}}
      @media not (color-index){#out{padding:5px}}
    )CSS";},{},{"app://unknown.css"});
    // No output lookup means unknown depth. Resolution and scale remain
    // effective independently, with no inferred component precision.
    style.setMediaResolutionLookup([]{return std::optional<double>{3};});
    style.add(1,Type::Panel);style.identity(1,"out");
    CHECK(style.viewport({400,800}));auto actual=style.resolve(1);
    CHECK(actual.width==13.f);CHECK(actual.height==17.f);
    CHECK(!actual.padding||actual.padding->left==0.f);
    CHECK(!style.refreshMediaEnvironment());
  }

  void cssNativeRendererColorCeiling() {
    using namespace ladybyte::ui;
    using O=ladybyte::css::MediaOutputCapabilities;
    using A=ladybyte::css::MediaColorCapabilities;
    const auto source=[](const std::string&){return R"CSS(
      #visual{width:13px;height:17px}
      @media (color-gamut:srgb){#visual{width:27px}}
      @media (color-gamut:p3){#visual{width:39px}}
      @media (color-gamut:rec2020){#visual{width:51px}}
      @media (dynamic-range:standard){#visual{height:31px}}
      @media (dynamic-range:high){#visual{height:99px}}
      @media not (color-gamut:p3){#visual{padding:3px}}
      @media not (dynamic-range:high){#visual{margin:5px}}
      @media not (color-gamut){#visual{padding:9px}}
    )CSS";};
    ios_detail::StyleTree style(source,{},{"app://visual.css"});
    O display;
    using namespace portable_detail;
    using G=AppleDisplayGamut;
    CHECK(appleScreenColor(false,true,true)==A{});
    CHECK((appleScreenColor(true)==A{{},{},{},true,{}}));
    CHECK((appleScreenColor(true,true,false)==A{true,false,{},true,{}}));
    CHECK((appleScreenColor(true,true,true)==A{true,true,{},true,{}}));
    CHECK(appleUIKitScreenOutput(false,G::P3)==O{});
    CHECK((appleUIKitScreenOutput(true,G::SRGB)==O{{},{},{},{true,false,{},true,{}}}));
    CHECK((appleUIKitScreenOutput(true,G::P3)==O{{},{},{},{true,true,{},true,{}}}));
    CHECK((appleUIKitScreenOutput(true,G::Unknown)==O{{},{},{},{{},{},{},true,{}}}));
    O macDepth=AppleScreenDepthFacts{AppleScreenDepthModel::DirectRGB,10,32}.capabilities();
    macDepth.visual=appleScreenColor(true,true,true);
    CHECK(macDepth.colorBits==10);CHECK(macDepth.visual.p3==true);
    CHECK(!macDepth.visual.highRange);CHECK(!macDepth.visual.rec2020);
    style.setOutputCapabilitiesLookup([&]{return display;});
    style.add(1,Type::Panel);style.identity(1,"visual");
    CHECK(style.viewport({800,600}));auto bare=style.resolve(1);
    CHECK(bare.width==13.f);CHECK(bare.height==17.f);CHECK(!bare.padding||bare.padding->left==0.f);
    CHECK((detail::nativeCssColorCapabilities()==A{true,false,false,true,false}));
    style.setRendererColorLookup([]{return detail::nativeCssColorCapabilities();});
    CHECK(style.refreshMediaEnvironment());auto sdr=style.resolve(1);
    CHECK(sdr.width==13.f);CHECK(sdr.height==17.f);CHECK(sdr.padding->left==3.f);CHECK(sdr.margin->left==5.f);
    display=appleUIKitScreenOutput(true,G::Unknown);CHECK(style.refreshMediaEnvironment());
    sdr=style.resolve(1);CHECK(sdr.width==13.f);CHECK(sdr.height==31.f);
    display=appleUIKitScreenOutput(true,G::SRGB);CHECK(style.refreshMediaEnvironment());
    sdr=style.resolve(1);CHECK(sdr.width==27.f);CHECK(sdr.height==31.f);
    display=appleUIKitScreenOutput(true,G::P3);CHECK(style.refreshMediaEnvironment());
    sdr=style.resolve(1);CHECK(sdr.width==27.f);CHECK(sdr.height==31.f);
    display.visual={.rec2020=true,.highRange=true};CHECK(style.refreshMediaEnvironment());
    sdr=style.resolve(1);CHECK(sdr.width==27.f);CHECK(sdr.height==31.f);CHECK(sdr.padding->left==3.f);CHECK(sdr.margin->left==5.f);
    display={};CHECK(style.refreshMediaEnvironment());sdr=style.resolve(1);
    CHECK(sdr.width==13.f);CHECK(sdr.height==17.f);CHECK(sdr.padding->left==3.f);
    CHECK(!style.refreshMediaEnvironment());
  }

  void cssEffectiveColorCapabilities() {
    using namespace ladybyte::ui;
    using A=ladybyte::css::MediaColorCapabilities;
    using O=ladybyte::css::MediaOutputCapabilities;
    ios_detail::StyleTree style([](const std::string&){return R"CSS(
      @property --gsize{syntax:"<length>";inherits:false;initial-value:13px}
      #gamut{width:var(--gsize);height:17px}
      @media (color-gamut:srgb){@property --gsize{syntax:"<length>";inherits:false;initial-value:27px}}
      @media (color-gamut:p3){@property --gsize{syntax:"<length>";inherits:false;initial-value:39px}}
      @media (color-gamut:rec2020){@property --gsize{syntax:"<length>";inherits:false;initial-value:51px}}
      @media (dynamic-range:standard){#gamut{padding:3px}}
      @media (dynamic-range:high){#gamut{padding:9px} Panel#gamut::before{content:"";width:12px;height:7px;background-color:green}}
    )CSS";},{},{"app://gamut.css"});
    O display;A renderer;
    style.setOutputCapabilitiesLookup([&]{return display;});
    style.setRendererColorLookup([&]{return renderer;});
    style.add(1,Type::Panel);style.identity(1,"gamut");
    CHECK(style.viewport({800,600}));CHECK(style.resolve(1).width==13.f);
    display.visual={.rec2020=true,.highRange=true};
    CHECK(style.refreshMediaEnvironment());CHECK(style.resolve(1).width==13.f);
    renderer={.srgb=true,.p3=false,.standardRange=true,.highRange=false};
    CHECK(style.resolve(1).width==27.f);CHECK(style.resolve(1).padding->left==3.f);
    CHECK(style.refreshMediaEnvironment());CHECK(!style.refreshMediaEnvironment());
    renderer={.rec2020=true,.highRange=true};CHECK(style.refreshMediaEnvironment());
    auto wide=style.resolve(1);CHECK(wide.width==51.f);CHECK(wide.padding->left==9.f);CHECK(wide.generatedText[0].present);
    display.visual={.p3=true,.rec2020=false,.standardRange=true,.highRange=false};CHECK(style.refreshMediaEnvironment());
    auto limited=style.resolve(1);CHECK(limited.width==39.f);CHECK(limited.padding->left==3.f);CHECK(!limited.generatedText[0].present);
    renderer={};CHECK(style.refreshMediaEnvironment());CHECK(style.resolve(1).width==13.f);
    CHECK(!style.refreshMediaEnvironment());
  }

  void appleDisplayModeProviders() {
    using namespace ladybyte::ui::portable_detail;
    using D=ladybyte::css::MediaDisplayMode;using S=AppleScenePresentation;
    const MacPresentationFacts standalone{true,true,false,false};
    const MacPresentationFacts fullscreen{true,true,false,true};
    CHECK(standalone.mode()==D::Standalone);CHECK(fullscreen.mode()==D::Fullscreen);
    for(bool full:{false,true}) {
      CHECK(!(MacPresentationFacts{false,true,false,full}.mode()));
      CHECK(!(MacPresentationFacts{true,false,false,full}.mode()));
      CHECK(!(MacPresentationFacts{true,true,true,full}.mode()));
    }
    for(auto scene:{S::ForegroundActive,S::ForegroundInactive}) {
      CHECK((UIKitPresentationFacts{true,true,true,scene,false}.mode()==D::Standalone));
      CHECK(!(UIKitPresentationFacts{false,true,true,scene,false}.mode()));
      CHECK(!(UIKitPresentationFacts{true,false,true,scene,false}.mode()));
      CHECK(!(UIKitPresentationFacts{true,true,false,scene,false}.mode()));
      CHECK(!(UIKitPresentationFacts{true,true,true,scene,true}.mode()));
    }
    for(auto scene:{S::Unknown,S::Unattached,S::Background})
      CHECK(!(UIKitPresentationFacts{true,true,true,scene,false}.mode()));
    // Verify independent live lifecycle and exact mode through the same
    // portable style path used by both native Apple bridges.
    using namespace ladybyte::ui;
    ios_detail::StyleTree style([](const std::string&){return R"CSS(
      @property --w{syntax:"<length>";inherits:false;initial-value:13px}
      #mode{width:var(--w);height:17px}
      @media (display-mode:standalone){@property --w{syntax:"<length>";inherits:false;initial-value:27px}}
      @media (display-mode:fullscreen){@property --w{syntax:"<length>";inherits:false;initial-value:39px}
        Panel#mode::before{content:"";width:12px;height:7px;background-color:green}}
      @media not (display-mode:fullscreen){#mode{height:31px}}
    )CSS";},{},{"app://presentation.css"});
    MacPresentationFacts mac=standalone;
    UIKitPresentationFacts ios{true,true,true,S::ForegroundActive,false};
    bool useMac=true;
    style.setDisplayModeLookup([&]{return useMac?mac.mode():ios.mode();});
    style.add(1,Type::Panel);style.identity(1,"mode");
    CHECK(style.viewport({800,600}));CHECK(style.resolve(1).width==27.f);CHECK(style.resolve(1).height==31.f);
    mac=fullscreen;CHECK(style.refreshMediaEnvironment());CHECK(style.resolve(1).width==39.f);
    CHECK(style.resolve(1).generatedText[0].present);CHECK(style.resolve(1).height==17.f);
    mac.miniaturized=true;CHECK(style.refreshMediaEnvironment());CHECK(style.resolve(1).width==13.f);
    CHECK(!style.resolve(1).generatedText[0].present);CHECK(style.resolve(1).height==17.f);
    mac.miniaturized=false;mac.fullscreen=false;CHECK(style.refreshMediaEnvironment());CHECK(style.resolve(1).width==27.f);
    useMac=false;CHECK(!style.refreshMediaEnvironment());CHECK(style.resolve(1).width==27.f);
    ios.scene=S::ForegroundInactive;CHECK(!style.refreshMediaEnvironment());
    ios.scene=S::Background;CHECK(style.refreshMediaEnvironment());CHECK(style.resolve(1).width==13.f);
    ios.scene=S::ForegroundActive;CHECK(style.refreshMediaEnvironment());CHECK(style.resolve(1).width==27.f);
    ios.ambiguousFullscreenRequest=true;CHECK(style.refreshMediaEnvironment());CHECK(style.resolve(1).width==13.f);
    ios.ambiguousFullscreenRequest=false;CHECK(style.refreshMediaEnvironment());CHECK(style.resolve(1).width==27.f);
    ios.attached=false;CHECK(style.refreshMediaEnvironment());CHECK(style.resolve(1).width==13.f);
    CHECK(!style.refreshMediaEnvironment());
  }

  void appleRootOverflowProviders() {
    using namespace ladybyte::ui;using namespace ladybyte::ui::portable_detail;
    using M=AppleRootOverflowModel;using B=ladybyte::css::MediaOverflowBlock;using I=ladybyte::css::MediaOverflowInline;
    for(auto model:{M::Unknown,M::WidthConstrainedScroll,M::FixedSafeArea})
      CHECK((appleRootOverflowCapabilities(model,false)==ladybyte::css::MediaOverflowCapabilities{}));
    CHECK((appleRootOverflowCapabilities(M::Unknown,true)==ladybyte::css::MediaOverflowCapabilities{}));
    CHECK((appleRootOverflowCapabilities(M::WidthConstrainedScroll,true)==ladybyte::css::MediaOverflowCapabilities{B::Scroll,I::None}));
    CHECK((appleRootOverflowCapabilities(M::FixedSafeArea,true)==ladybyte::css::MediaOverflowCapabilities{B::None,I::None}));
    ios_detail::StyleTree style([](const std::string&){return R"CSS(
      @property --w{syntax:"<length>";inherits:false;initial-value:13px}
      #root{width:var(--w);height:17px}
      @media (overflow-block:scroll){@property --w{syntax:"<length>";inherits:false;initial-value:27px}
        :root{overflow:hidden} Panel#root::before{content:"";width:12px;height:7px;background-color:green}}
      @media (overflow-block:none){@property --w{syntax:"<length>";inherits:false;initial-value:39px}}
      @media (overflow-inline:none){#root{height:31px}}
      @media (overflow-inline:scroll){#root{height:91px}}
    )CSS";},{},{"app://overflow-host.css"});
    M model=M::WidthConstrainedScroll;bool associated=false;
    style.setOverflowCapabilitiesLookup([&]{return appleRootOverflowCapabilities(model,associated);});
    style.add(1,Type::Panel);style.identity(1,"root");
    CHECK(style.viewport({800,600}));CHECK(style.resolve(1).width==13.f);CHECK(style.resolve(1).height==17.f);
    associated=true;CHECK(style.refreshMediaEnvironment());CHECK(style.resolve(1).width==27.f);
    CHECK(style.resolve(1).height==31.f);CHECK(style.resolve(1).generatedText[0].present);
    CHECK(!style.refreshMediaEnvironment());
    CHECK(style.viewport({600,800}));CHECK(style.resolve(1).width==27.f);CHECK(style.resolve(1).height==31.f);
    model=M::FixedSafeArea;CHECK(style.refreshMediaEnvironment());CHECK(style.resolve(1).width==39.f);
    CHECK(style.resolve(1).height==31.f);CHECK(!style.resolve(1).generatedText[0].present);
    associated=false;CHECK(style.refreshMediaEnvironment());CHECK(style.resolve(1).width==13.f);CHECK(style.resolve(1).height==17.f);
    CHECK(!style.refreshMediaEnvironment());
  }

  void cssUpdateCapabilityWithoutProvider() {
    using namespace ladybyte::ui;using U=ladybyte::css::MediaUpdate;
    ios_detail::StyleTree style([](const std::string&){return R"CSS(
      #probe{width:13px;height:17px}
      @media (update:fast){#probe{width:39px}}
      @media (update:slow){#probe{width:27px}}
      @media (update:none){#probe{height:91px}}
      @media (update){#probe{padding:9px}}
      @media not (update){#probe{padding:3px}}
      @media not (update:fast){#probe{height:77px}}
    )CSS";},{},{"app://update-default.css"});
    // Known display color/range, resolution, native shell and reduced
    // motion are independent of whether the output can animate smoothly.
    style.setMediaResolutionLookup([]()->std::optional<double>{return 2.;});
    style.setRendererColorLookup([]{return detail::nativeCssColorCapabilities();});
    style.setOutputCapabilitiesLookup([]{
      return ladybyte::css::MediaOutputCapabilities{.visual={.p3=true,.highRange=true}};
    });
    style.setDisplayModeLookup([]()->std::optional<ladybyte::css::MediaDisplayMode>{
      return ladybyte::css::MediaDisplayMode::Standalone;});
    style.setReducedMotionLookup([]()->std::optional<bool>{return true;});
    style.add(1,Type::Panel);style.identity(1,"probe");
    CHECK(style.viewport({800,600}));auto unknown=style.resolve(1);
    CHECK(unknown.width==13.f);CHECK(unknown.height==17.f);
    CHECK(!unknown.padding||unknown.padding->left==0.f);
    CHECK(!style.refreshMediaEnvironment());
    CHECK(style.viewport({400,250}));unknown=style.resolve(1);
    CHECK(unknown.width==13.f);CHECK(unknown.height==17.f);
    std::optional<U> verified=U::Fast;
    style.setUpdateCapabilityLookup([&]{return verified;});
    CHECK(style.refreshMediaEnvironment());CHECK(style.resolve(1).width==39.f);
    verified.reset();CHECK(style.refreshMediaEnvironment());unknown=style.resolve(1);
    CHECK(unknown.width==13.f);CHECK(unknown.height==17.f);
  }

  void cssUpdateCapability() {
    using namespace ladybyte::ui;using U=ladybyte::css::MediaUpdate;
    ios_detail::StyleTree style([](const std::string&){return R"CSS(
      @property --size{syntax:"<length>";inherits:false;initial-value:13px}
      #update-probe{width:var(--size);height:17px}
      @media (update:slow){@property --size{syntax:"<length>";inherits:false;initial-value:27px}}
      @media (update:fast){
        @property --size{syntax:"<length>";inherits:false;initial-value:39px}
        #update-probe{padding:9px} Panel#update-probe::before{content:"";width:12px;height:7px;background-color:green}}
      @media not (update){#update-probe{height:91px}}
    )CSS";},{},{"app://update.css"});
    std::optional<U> capability;
    bool reduce=false;
    style.setReducedMotionLookup([&]{return reduce;});
    style.setUpdateCapabilityLookup([&]{return capability;});
    style.add(1,Type::Panel);style.identity(1,"update-probe");
    CHECK(style.viewport({800,600}));CHECK(style.resolve(1).width==13.f);CHECK(style.resolve(1).height==17.f);
    capability=U::Slow;CHECK(style.refreshMediaEnvironment());CHECK(style.resolve(1).width==27.f);
    capability=U::Fast;auto wide=style.resolve(1);
    CHECK(wide.width==39.f);CHECK(wide.padding->left==9.f);CHECK(wide.generatedText[0].present);
    CHECK(style.refreshMediaEnvironment());CHECK(!style.refreshMediaEnvironment());
    reduce=true;CHECK(style.refreshMediaEnvironment());CHECK(style.resolve(1).width==39.f);
    capability=U::None;CHECK(style.refreshMediaEnvironment());
    auto staticOutput=style.resolve(1);CHECK(staticOutput.width==13.f);CHECK(staticOutput.height==91.f);
    CHECK(!staticOutput.generatedText[0].present);
    capability.reset();CHECK(style.refreshMediaEnvironment());CHECK(style.resolve(1).height==17.f);
    CHECK(!style.refreshMediaEnvironment());
  }

  void cssOverflowCapabilities() {
    using namespace ladybyte::ui;using B=ladybyte::css::MediaOverflowBlock;using I=ladybyte::css::MediaOverflowInline;
    ios_detail::StyleTree style([](const std::string&){return R"CSS(
      @property --size{syntax:"<length>";inherits:false;initial-value:13px}
      #overflow-probe{width:var(--size);height:17px}
      @media (overflow-block:scroll){@property --size{syntax:"<length>";inherits:false;initial-value:27px}
        :root{overflow:hidden} Panel#overflow-probe::before{content:"";width:12px;height:7px;background-color:green}}
      @media (overflow-block:paged){@property --size{syntax:"<length>";inherits:false;initial-value:39px}}
      @media (overflow-inline:scroll){#overflow-probe{height:91px}}
      @media not (overflow-inline){#overflow-probe{height:29px}}
    )CSS";},{},{"app://overflow.css"});
    ladybyte::css::MediaOverflowCapabilities capability;
    style.setOverflowCapabilitiesLookup([&]{return capability;});
    style.add(1,Type::Panel);style.identity(1,"overflow-probe");
    CHECK(style.viewport({800,600}));CHECK(style.resolve(1).width==13.f);CHECK(style.resolve(1).height==17.f);
    capability={B::Scroll,{}};CHECK(style.refreshMediaEnvironment());CHECK(style.resolve(1).width==27.f);
    CHECK(style.resolve(1).height==17.f);CHECK(style.resolve(1).generatedText[0].present);
    capability={B::Scroll,I::Scroll};CHECK(style.refreshMediaEnvironment());CHECK(style.resolve(1).height==91.f);
    CHECK(!style.refreshMediaEnvironment());
    capability={B::Paged,I::None};CHECK(style.refreshMediaEnvironment());
    CHECK(style.resolve(1).width==39.f);CHECK(style.resolve(1).height==29.f);CHECK(!style.resolve(1).generatedText[0].present);
    capability={};CHECK(style.refreshMediaEnvironment());CHECK(style.resolve(1).width==13.f);CHECK(style.resolve(1).height==17.f);
    CHECK(!style.refreshMediaEnvironment());
  }

  void cssInvertedColors() {
    using namespace ladybyte::ui;
    ios_detail::StyleTree style([](const std::string&){return R"CSS(
      @property --size{syntax:"<length>";inherits:false;initial-value:13px}
      #inversion-probe{width:var(--size);height:17px}
      @media (inverted-colors:inverted){@property --size{syntax:"<length>";inherits:false;initial-value:27px}
        Panel#inversion-probe::before{content:"";width:12px;height:7px;background-color:green}}
      @media not (inverted-colors){#inversion-probe{height:29px}}
    )CSS";},{},{"app://inversion.css"});
    using portable_detail::fullOutputInversion;
    CHECK(!fullOutputInversion(false,true));
    CHECK(!fullOutputInversion(false,false));
    CHECK(!fullOutputInversion(true,{}));
    CHECK(fullOutputInversion(true,true)==true);
    CHECK(fullOutputInversion(true,false)==false);
    bool associated=true;
    std::optional<bool> inverted;
    style.setInvertedColorsLookup([&]{return fullOutputInversion(associated,inverted);});
    style.add(1,Type::Panel);style.identity(1,"inversion-probe");
    CHECK(style.viewport({800,600}));CHECK(style.resolve(1).width==13.f);CHECK(style.resolve(1).height==17.f);
    inverted=true;CHECK(style.refreshMediaEnvironment());CHECK(style.resolve(1).width==27.f);
    CHECK(style.resolve(1).height==17.f);CHECK(style.resolve(1).generatedText[0].present);
    CHECK(!style.refreshMediaEnvironment());
    inverted=false;CHECK(style.refreshMediaEnvironment());CHECK(style.resolve(1).width==13.f);
    CHECK(style.resolve(1).height==29.f);CHECK(!style.resolve(1).generatedText[0].present);
    associated=false;CHECK(style.refreshMediaEnvironment());CHECK(style.resolve(1).height==17.f);
    associated=true;CHECK(style.refreshMediaEnvironment());CHECK(style.resolve(1).height==29.f);
    inverted.reset();CHECK(style.refreshMediaEnvironment());CHECK(style.resolve(1).height==17.f);
    CHECK(!style.refreshMediaEnvironment());
  }

  void cssEnvironmentBlendingWithoutProvider() {
    using namespace ladybyte::ui;using B=ladybyte::css::MediaEnvironmentBlending;
    ios_detail::StyleTree style([](const std::string&){return R"CSS(
      #medium{width:13px;height:17px;background-color:transparent}
      @media (environment-blending:opaque){#medium{width:21px}}
      @media (environment-blending:additive){#medium{width:27px}}
      @media (environment-blending:subtractive){#medium{width:39px}}
      @media (environment-blending){#medium{height:29px}}
      @media not (environment-blending){#medium{padding:9px}}
      @media not (environment-blending:opaque){#medium{margin:5px}}
    )CSS";},{},{"app://medium-default.css"});
    // Known screen profile, backing scale, native shell, and accessibility
    // preferences do not identify optical characteristics of the medium.
    style.setMediaResolutionLookup([]()->std::optional<double>{return 2.;});
    style.setRendererColorLookup([]{return detail::nativeCssColorCapabilities();});
    style.setOutputCapabilitiesLookup([]{
      return ladybyte::css::MediaOutputCapabilities{.visual={.p3=true,.highRange=true}};
    });
    style.setDisplayModeLookup([]()->std::optional<ladybyte::css::MediaDisplayMode>{
      return ladybyte::css::MediaDisplayMode::Standalone;});
    style.setAccessibilityPreferencesLookup([]{
      return ladybyte::css::MediaAccessibilityPreferences{.reducedTransparency=true};
    });
    style.add(1,Type::Panel);style.identity(1,"medium");
    auto unknown=[&] {
      const auto resolved=style.resolve(1);
      CHECK(resolved.width==13.f);CHECK(resolved.height==17.f);
      CHECK(!resolved.padding||resolved.padding->left==0.f);
      CHECK(!resolved.margin||resolved.margin->left==0.f);
    };
    CHECK(style.viewport({800,600}));unknown();
    CHECK(!style.refreshMediaEnvironment());
    style.inlineStyle(1,"background-color:#112233");unknown();
    CHECK(style.viewport({400,250}));unknown();
    std::optional<B> verified;
    style.setEnvironmentBlendingLookup([&]{return verified;});
    for(auto [value,width]:std::initializer_list<std::pair<B,float>>{
        {B::Opaque,21.f},{B::Additive,27.f},{B::Subtractive,39.f}}) {
      verified=value;CHECK(style.refreshMediaEnvironment());
      CHECK(style.resolve(1).width==width);CHECK(style.resolve(1).height==29.f);
      CHECK(!style.refreshMediaEnvironment());
    }
    style.setEnvironmentBlendingLookup({});CHECK(style.refreshMediaEnvironment());unknown();
    CHECK(!style.refreshMediaEnvironment());
  }

  void cssEnvironmentBlending() {
    using namespace ladybyte::ui;using B=ladybyte::css::MediaEnvironmentBlending;
    ios_detail::StyleTree style([](const std::string&){return R"CSS(
      @property --size{syntax:"<length>";inherits:false;initial-value:13px}
      #blend-probe{width:var(--size);height:17px;background-color:transparent}
      @media (environment-blending){#blend-probe{height:29px}}
      @media (environment-blending:opaque){@property --size{syntax:"<length>";inherits:false;initial-value:21px}}
      @media (environment-blending:additive){@property --size{syntax:"<length>";inherits:false;initial-value:27px}
        Panel#blend-probe::before{content:"";width:12px;height:7px;background-color:green}}
      @media (environment-blending:subtractive){@property --size{syntax:"<length>";inherits:false;initial-value:39px}}
    )CSS";},{},{"app://blending.css"});
    std::optional<B> mode;
    style.setEnvironmentBlendingLookup([&]{return mode;});
    style.add(1,Type::Panel);style.identity(1,"blend-probe");
    CHECK(style.viewport({800,600}));CHECK(style.resolve(1).width==13.f);CHECK(style.resolve(1).height==17.f);
    mode=B::Opaque;CHECK(style.refreshMediaEnvironment());CHECK(style.resolve(1).width==21.f);CHECK(style.resolve(1).height==29.f);
    mode=B::Additive;CHECK(style.refreshMediaEnvironment());CHECK(style.resolve(1).width==27.f);
    CHECK(style.resolve(1).height==29.f);CHECK(style.resolve(1).generatedText[0].present);
    CHECK(!style.refreshMediaEnvironment());
    mode=B::Subtractive;CHECK(style.refreshMediaEnvironment());CHECK(style.resolve(1).width==39.f);
    CHECK(style.resolve(1).height==29.f);CHECK(!style.resolve(1).generatedText[0].present);
    mode.reset();CHECK(style.refreshMediaEnvironment());CHECK(style.resolve(1).height==17.f);CHECK(style.resolve(1).width==13.f);
    CHECK(!style.refreshMediaEnvironment());
  }

  void cssNavControls() {
    using namespace ladybyte::ui;using B=ladybyte::css::MediaNavControls;
    ios_detail::StyleTree style([](const std::string&){return R"CSS(
      @property --size{syntax:"<length>";inherits:false;initial-value:13px}
      #nav-probe{width:var(--size);height:17px;background-color:white}
      @media (nav-controls){#nav-probe{height:29px}}
      @media (nav-controls:none){@property --size{syntax:"<length>";inherits:false;initial-value:21px}}
      @media (nav-controls:back){@property --size{syntax:"<length>";inherits:false;initial-value:27px}
        Panel#nav-probe::before{content:"";width:12px;height:7px;background-color:green}}
      @media not (nav-controls){#nav-probe{height:19px}}
    )CSS";},{},{"app://nav.css"});
    std::optional<B> mode;
    style.setNavControlsLookup([&]{return mode;});
    style.add(1,Type::Panel);style.identity(1,"nav-probe");
    CHECK(style.viewport({800,600}));CHECK(style.resolve(1).width==13.f);CHECK(style.resolve(1).height==17.f);
    mode=B::None;CHECK(style.refreshMediaEnvironment());CHECK(style.resolve(1).width==21.f);CHECK(style.resolve(1).height==19.f);
    mode=B::Back;CHECK(style.refreshMediaEnvironment());CHECK(style.resolve(1).width==27.f);
    CHECK(style.resolve(1).height==29.f);CHECK(style.resolve(1).generatedText[0].present);
    CHECK(!style.refreshMediaEnvironment());
    mode=B::None;CHECK(style.refreshMediaEnvironment());CHECK(style.resolve(1).width==21.f);
    CHECK(style.resolve(1).height==19.f);CHECK(!style.resolve(1).generatedText[0].present);
    mode.reset();CHECK(style.refreshMediaEnvironment());CHECK(style.resolve(1).height==17.f);CHECK(style.resolve(1).width==13.f);
    CHECK(!style.refreshMediaEnvironment());
  }

  void cssScripting() {
    using namespace ladybyte::ui;using B=ladybyte::css::MediaScripting;
    ios_detail::StyleTree style([](const std::string&){return R"CSS(
      @property --size{syntax:"<length>";inherits:false;initial-value:13px}
      #script-probe{width:var(--size);height:17px;background-color:white}
      @media (scripting){#script-probe{height:29px}}
      @media (scripting:none){@property --size{syntax:"<length>";inherits:false;initial-value:21px}}
      @media (scripting:initial-only){@property --size{syntax:"<length>";inherits:false;initial-value:27px}}
      @media (scripting:enabled){@property --size{syntax:"<length>";inherits:false;initial-value:39px}
        Panel#script-probe::before{content:"";width:12px;height:7px;background-color:green}}
      @media not (scripting){#script-probe{height:19px}}
    )CSS";},{},{"app://script-media.css"});
    std::optional<B> mode;
    style.setScriptingLookup([&]{return mode;});
    style.add(1,Type::Panel);style.identity(1,"script-probe");
    CHECK(style.viewport({800,600}));CHECK(style.resolve(1).width==13.f);CHECK(style.resolve(1).height==17.f);
    mode=B::None;CHECK(style.refreshMediaEnvironment());CHECK(style.resolve(1).width==21.f);CHECK(style.resolve(1).height==19.f);
    mode=B::InitialOnly;CHECK(style.refreshMediaEnvironment());CHECK(style.resolve(1).width==27.f);
    CHECK(style.resolve(1).height==29.f);CHECK(!style.resolve(1).generatedText[0].present);
    mode=B::Enabled;CHECK(style.refreshMediaEnvironment());CHECK(style.resolve(1).width==39.f);
    CHECK(style.resolve(1).height==29.f);CHECK(style.resolve(1).generatedText[0].present);
    CHECK(!style.refreshMediaEnvironment());
    mode=B::None;CHECK(style.refreshMediaEnvironment());CHECK(style.resolve(1).width==21.f);
    CHECK(style.resolve(1).height==19.f);CHECK(!style.resolve(1).generatedText[0].present);
    mode.reset();CHECK(style.refreshMediaEnvironment());CHECK(style.resolve(1).height==17.f);CHECK(style.resolve(1).width==13.f);
    CHECK(!style.refreshMediaEnvironment());
  }

  void cssViewportSegments() {
    using namespace ladybyte::ui;
    ios_detail::StyleTree style([](const std::string&){return R"CSS(
      @property --size{syntax:"<length>";inherits:false;initial-value:13px}
      #segment-probe{width:var(--size);height:17px}
      @media (horizontal-viewport-segments:1){@property --size{syntax:"<length>";inherits:false;initial-value:21px}}
      @media (horizontal-viewport-segments >= 2){@property --size{syntax:"<length>";inherits:false;initial-value:39px}
        Panel#segment-probe::before{content:"";width:12px;height:7px;background-color:green}}
      @media (vertical-viewport-segments:1){#segment-probe{height:19px}}
      @media (vertical-viewport-segments >=2){#segment-probe{height:29px}}
    )CSS";},{},{"app://segment.css"});
    ladybyte::css::MediaViewportSegments segments;
    style.setViewportSegmentsLookup([&]{return segments;});
    style.add(1,Type::Panel);style.identity(1,"segment-probe");
    auto verify=[&](float w,float h,bool before){CHECK(style.resolve(1).width==w);CHECK(style.resolve(1).height==h);CHECK(style.resolve(1).generatedText[0].present==before);};
    CHECK(style.viewport({800,600}));verify(13,17,false);
    segments={1,1};CHECK(style.refreshMediaEnvironment());verify(21,19,false);
    segments={2,1};CHECK(style.refreshMediaEnvironment());verify(39,19,true);
    segments={1,2};CHECK(style.refreshMediaEnvironment());verify(21,29,false);
    CHECK(!style.refreshMediaEnvironment());
    segments={2,{}};CHECK(style.refreshMediaEnvironment());verify(39,17,true);
    segments={0,2};CHECK(style.refreshMediaEnvironment());verify(13,29,false);
    segments={{},2};CHECK(!style.refreshMediaEnvironment());
    CHECK(style.viewport({390,844}));verify(13,29,false);
    style.setViewportSegmentsLookup({});CHECK(style.refreshMediaEnvironment());verify(13,17,false);
    CHECK(!style.refreshMediaEnvironment());
  }

  void cssViewportSegmentsWithoutProvider() {
    using namespace ladybyte::ui;
    ios_detail::StyleTree style([](const std::string&){return R"CSS(
      #shell{width:113px;height:117px}
      @media (horizontal-viewport-segments:1){#shell{width:121px}}
      @media (horizontal-viewport-segments >=2){#shell{width:139px}}
      @media not (horizontal-viewport-segments){#shell{width:199px}}
      @media (vertical-viewport-segments:1){#shell{height:119px}}
      @media (vertical-viewport-segments >=2){#shell{height:129px}}
      @media not (vertical-viewport-segments){#shell{height:199px}}
    )CSS";},{},{"app://segment-shell.css"});
    style.setDisplayModeLookup([]()->std::optional<ladybyte::css::MediaDisplayMode>{
      return ladybyte::css::MediaDisplayMode::Standalone;});
    style.setMediaResolutionLookup([]()->std::optional<double>{return 2.;});
    style.add(1,Type::Panel);style.identity(1,"shell");
    style.add(2,Type::Panel);style.place(2,1);style.add(3,Type::Panel);style.place(3,1);
    auto check=[&](float w,float h){CHECK(style.resolve(1).width==w);CHECK(style.resolve(1).height==h);};
    CHECK(style.viewport({800,600}));check(113,117);
    CHECK(style.viewport({800,600},Insets{20,30,10,15}));check(113,117);
    CHECK(style.viewport({390,844},Insets{0,44,0,30}));check(113,117);
    CHECK(!style.refreshMediaEnvironment());
    ladybyte::css::MediaViewportSegments measured{1,1};
    style.setViewportSegmentsLookup([&]{return measured;});
    CHECK(style.refreshMediaEnvironment());check(121,119);
    measured={2,1};CHECK(style.refreshMediaEnvironment());check(139,119);
    CHECK(style.viewport({844,390},Insets{44,0,44,20}));check(139,119);
    measured={1,2};CHECK(style.refreshMediaEnvironment());check(121,129);
    CHECK(!style.refreshMediaEnvironment());
    measured={{},2};CHECK(style.refreshMediaEnvironment());check(113,129);
    style.setViewportSegmentsLookup({});CHECK(style.refreshMediaEnvironment());check(113,117);
    CHECK(!style.refreshMediaEnvironment());
  }

  void cssDisplayCharacteristics() {
    using namespace ladybyte::ui;using S=ladybyte::css::MediaScan;
    ios_detail::StyleTree style([](const std::string&){return R"CSS(
      @property --size{syntax:"<length>";inherits:false;initial-value:13px}
      #scan-probe{width:var(--size);height:17px}
      @media (grid:0){@property --size{syntax:"<length>";inherits:false;initial-value:21px}}
      @media (grid){@property --size{syntax:"<length>";inherits:false;initial-value:39px}
        Panel#scan-probe::before{content:"";width:12px;height:7px;background-color:green}}
      @media (scan:progressive){#scan-probe{height:19px}}
      @media (scan:interlace){#scan-probe{height:29px}}
      @media not (scan){#scan-probe{height:43px}}
    )CSS";},{},{"app://scan.css"});
    ladybyte::css::MediaDisplayCharacteristics measured;
    style.setDisplayCharacteristicsLookup([&]{return measured;});
    style.add(1,Type::Panel);style.identity(1,"scan-probe");
    auto verify=[&](float w,float h,bool before){CHECK(style.resolve(1).width==w);CHECK(style.resolve(1).height==h);CHECK(style.resolve(1).generatedText[0].present==before);};
    CHECK(style.viewport({800,600}));verify(13,17,false);
    measured={false,S::Progressive};CHECK(style.refreshMediaEnvironment());verify(21,19,false);
    measured={true,S::Interlace};CHECK(style.refreshMediaEnvironment());verify(39,29,true);
    measured={true,S::NotApplicable};CHECK(style.refreshMediaEnvironment());verify(39,43,true);
    CHECK(!style.refreshMediaEnvironment());
    measured={{},S::Interlace};CHECK(style.refreshMediaEnvironment());verify(13,29,false);
    measured={false,{}};CHECK(style.refreshMediaEnvironment());verify(21,17,false);
    style.setDisplayCharacteristicsLookup({});CHECK(style.refreshMediaEnvironment());verify(13,17,false);
    CHECK(!style.refreshMediaEnvironment());
  }

  void appleDataPathEvidence() {
    using namespace ladybyte::ui::portable_detail;
    auto old=std::make_shared<AppleDataPathSnapshot>();
    CHECK(old->active());CHECK(!old->preference());
    CHECK(!old->observe(false,true));CHECK(!old->preference());
    CHECK(!old->observe(true,{}));CHECK(!old->preference());
    CHECK(old->observe(true,false));CHECK(old->preference()==false);
    CHECK(!old->observe(true,false));
    CHECK(old->observe(true,true));CHECK(old->preference()==true);
    CHECK(old->observe(false,true));CHECK(!old->preference());
    CHECK(old->observe(true,true));
    // Route callback and host destruction may run on different queues.
    std::thread writer([old]{
      for(int i=0;i<1000;++i)old->observe(true,i%2==0);
    });
    old->cancel();writer.join();
    CHECK(!old->active());CHECK(!old->preference());
    CHECK(!old->observe(true,true));CHECK(!old->observe(true,false));
    auto next=std::make_shared<AppleDataPathSnapshot>();
    CHECK(!next->preference());CHECK(next->observe(true,false));CHECK(next->preference()==false);
    CHECK(!old->observe(true,true));CHECK(next->preference()==false);
    // Use the observed snapshot in the actual portable cascade.
    ios_detail::StyleTree style([](const std::string&){return R"CSS(
      @property --size{syntax:"<length>";inherits:false;initial-value:13px}
      #data{width:var(--size);height:17px}
      @media (prefers-reduced-data:reduce){@property --size{syntax:"<length>";inherits:false;initial-value:31px}
        Panel#data::before{content:"";width:12px;height:7px;background-color:green}}
      @media (prefers-reduced-data:no-preference){#data{height:23px}}
    )CSS";},{},{"app://data-path.css"});
    style.setReducedDataLookup([&]{return next->preference();});
    style.add(1,Type::Panel);style.identity(1,"data");
    auto verify=[&](float w,float h,bool generated){CHECK(style.resolve(1).width==w);CHECK(style.resolve(1).height==h);CHECK(style.resolve(1).generatedText[0].present==generated);};
    CHECK(style.viewport({800,600}));verify(13,23,false);
    CHECK(next->observe(true,true));CHECK(style.refreshMediaEnvironment());verify(31,17,true);
    CHECK(next->observe(false,true));CHECK(style.refreshMediaEnvironment());verify(13,17,false);
    CHECK(next->observe(true,true));CHECK(style.refreshMediaEnvironment());verify(31,17,true);
    next->cancel();CHECK(style.refreshMediaEnvironment());verify(13,17,false);
    next=std::make_shared<AppleDataPathSnapshot>();CHECK(!style.refreshMediaEnvironment());
    CHECK(next->observe(true,false));CHECK(style.refreshMediaEnvironment());verify(13,23,false);
  }

  void cssReducedData() {
    using namespace ladybyte::ui;
    ios_detail::StyleTree style([](const std::string&){return R"CSS(
      @property --size{syntax:"<length>";inherits:false;initial-value:13px}
      #data-probe{width:var(--size);height:17px}
      @media (prefers-reduced-data:no-preference){@property --size{syntax:"<length>";inherits:false;initial-value:21px}}
      @media (prefers-reduced-data){@property --size{syntax:"<length>";inherits:false;initial-value:39px}
        Panel#data-probe::before{content:"";width:12px;height:7px;background-color:green}}
      @media (prefers-reduced-data:reduce){#data-probe{height:29px}}
      @media not (prefers-reduced-data){#data-probe{height:43px}}
    )CSS";},{},{"app://data.css"});
    std::optional<bool> measured;
    style.setReducedDataLookup([&]{return measured;});
    style.add(1,Type::Panel);style.identity(1,"data-probe");
    auto verify=[&](float w,float h,bool before){CHECK(style.resolve(1).width==w);CHECK(style.resolve(1).height==h);CHECK(style.resolve(1).generatedText[0].present==before);};
    CHECK(style.viewport({800,600}));verify(13,17,false);
    measured=false;CHECK(style.refreshMediaEnvironment());verify(21,43,false);
    measured=true;verify(39,29,true);CHECK(style.refreshMediaEnvironment());
    CHECK(!style.refreshMediaEnvironment());
    measured.reset();CHECK(style.refreshMediaEnvironment());verify(13,17,false);
    measured=false;CHECK(style.refreshMediaEnvironment());verify(21,43,false);
    style.setReducedDataLookup({});CHECK(style.refreshMediaEnvironment());verify(13,17,false);
    CHECK(!style.refreshMediaEnvironment());
  }

  void appleCurrentScanEvidence() {
    using namespace ladybyte::ui::portable_detail;
    using S=ladybyte::css::MediaScan;
    const MacScanModeFacts progressive{42,7,3,1920,1080,3840,2160,60.,true,true,true,false};
    auto interlace=progressive;interlace.interlaced=true;interlace.flags|=64;
    CHECK(macCurrentScan(42,progressive,progressive)==S::Progressive);
    CHECK(macCurrentScan(42,interlace,interlace)==S::Interlace);
    CHECK(!macCurrentScan(0,progressive,progressive));
    CHECK(!macCurrentScan(43,progressive,progressive));
    CHECK(!macCurrentScan(42,{},{}));
    CHECK(!macCurrentScan(42,progressive,{}));
    CHECK(!macCurrentScan(42,{},progressive));
    CHECK(!macCurrentScan(42,progressive,interlace));
    for(auto field:{&MacScanModeFacts::active,&MacScanModeFacts::usable,&MacScanModeFacts::valid}) {
      auto invalid=progressive;invalid.*field=false;
      CHECK(!macCurrentScan(42,invalid,invalid));
      CHECK(!macCurrentScan(42,progressive,invalid));
    }
    for(auto field:{&MacScanModeFacts::width,&MacScanModeFacts::height,
        &MacScanModeFacts::pixelWidth,&MacScanModeFacts::pixelHeight}) {
      auto invalid=progressive;invalid.*field=0;
      CHECK(!macCurrentScan(42,invalid,invalid));
      CHECK(!macCurrentScan(42,progressive,invalid));
      invalid.*field=123;
      CHECK(!macCurrentScan(42,progressive,invalid));
    }
    auto changed=progressive;changed.display=43;
    CHECK(!macCurrentScan(42,progressive,changed));
    changed=progressive;changed.mode++;
    CHECK(!macCurrentScan(42,progressive,changed));
    changed=progressive;changed.flags^=4;
    CHECK(!macCurrentScan(42,progressive,changed));
    changed=progressive;changed.refresh=0.;
    CHECK(!macCurrentScan(42,progressive,changed));
    // A stable mode can report an unspecified refresh rate; that does not
    // change explicit scan flags, and refresh is never itself a scan source.
    CHECK(macCurrentScan(42,changed,changed)==S::Progressive);
    changed.interlaced=true;
    CHECK(macCurrentScan(42,changed,changed)==S::Interlace);
    CHECK(!appleUIKitScreenOutput(true,AppleDisplayGamut::P3).scan);
  }

  void cssOutputScanOverride() {
    using namespace ladybyte::ui;using S=ladybyte::css::MediaScan;
    ios_detail::StyleTree style([](const std::string&){return R"CSS(
      @property --size{syntax:"<length>";inherits:false;initial-value:13px}
      #scan-source{width:var(--size);height:17px}
      @media (scan:progressive){@property --size{syntax:"<length>";inherits:false;initial-value:21px}}
      @media (scan:interlace){@property --size{syntax:"<length>";inherits:false;initial-value:39px}
        Panel#scan-source::before{content:"";width:12px;height:7px;background-color:green}}
      @media (grid:0){#scan-source{height:19px}}
      @media not (scan){#scan-source{height:29px}}
    )CSS";},{},{"app://scan-source.css"});
    ladybyte::css::MediaOutputCapabilities output;
    auto display=detail::nativeBitmapDisplayCharacteristics();
    style.setOutputCapabilitiesLookup([&]{return output;});
    style.setDisplayCharacteristicsLookup([&]{return display;});
    style.add(1,Type::Panel);style.identity(1,"scan-source");
    auto verify=[&](float w,float h,bool before){CHECK(style.resolve(1).width==w);CHECK(style.resolve(1).height==h);CHECK(style.resolve(1).generatedText[0].present==before);};
    CHECK(style.viewport({800,600}));verify(13,19,false);
    output.scan=S::Progressive;CHECK(style.refreshMediaEnvironment());verify(21,19,false);
    output.scan=S::Interlace;CHECK(style.refreshMediaEnvironment());verify(39,19,true);
    display.scan=S::NotApplicable;CHECK(style.refreshMediaEnvironment());verify(13,29,false);
    output.scan=S::Progressive;CHECK(style.refreshMediaEnvironment());verify(13,29,false);
    display.scan.reset();CHECK(style.refreshMediaEnvironment());verify(21,19,false);
    style.setOutputCapabilitiesLookup({});CHECK(style.refreshMediaEnvironment());verify(13,19,false);
    CHECK(!style.refreshMediaEnvironment());
  }

  void cssOwnedBitmapDisplay() {
    using namespace ladybyte::ui;using S=ladybyte::css::MediaScan;
    ios_detail::StyleTree style([](const std::string&){return R"CSS(
      @property --size{syntax:"<length>";inherits:false;initial-value:13px}
      #bitmap{width:var(--size);height:17px}
      @media (grid:0){@property --size{syntax:"<length>";inherits:false;initial-value:21px}}
      @media (grid){@property --size{syntax:"<length>";inherits:false;initial-value:39px}
        Panel#bitmap::before{content:"";width:12px;height:7px;background-color:red}}
      @media (scan:progressive){#bitmap{height:19px}}
      @media (scan:interlace){#bitmap{height:29px}}
      @media not (scan){#bitmap{height:43px}}
    )CSS";},{},{"app://bitmap.css"});
    style.add(1,Type::Panel);style.identity(1,"bitmap");
    auto verify=[&](float w,float h,bool before){CHECK(style.resolve(1).width==w);CHECK(style.resolve(1).height==h);CHECK(style.resolve(1).generatedText[0].present==before);};
    CHECK(style.viewport({800,600}));verify(13,17,false);
    style.setDisplayCharacteristicsLookup([]{return detail::nativeBitmapDisplayCharacteristics();});
    CHECK(style.refreshMediaEnvironment());verify(21,17,false);
    CHECK(style.viewport({390,844}));verify(21,17,false);
    CHECK(!style.refreshMediaEnvironment());
    ladybyte::css::MediaDisplayCharacteristics measured{true,S::Interlace};
    style.setDisplayCharacteristicsLookup([&]{return measured;});
    CHECK(style.refreshMediaEnvironment());verify(39,29,true);
    measured={false,S::Progressive};CHECK(style.refreshMediaEnvironment());verify(21,19,false);
    measured={false,S::NotApplicable};CHECK(style.refreshMediaEnvironment());verify(21,43,false);
    CHECK(style.viewport({844,390}));verify(21,43,false);
    style.setDisplayCharacteristicsLookup({});CHECK(style.refreshMediaEnvironment());verify(13,17,false);
    CHECK(!style.refreshMediaEnvironment());
  }

  void cssOwnedDocumentScripting() {
    using namespace ladybyte::ui;using S=ladybyte::css::MediaScripting;
    ios_detail::StyleTree style([](const std::string&){return R"CSS(
      @property --size{syntax:"<length>";inherits:false;initial-value:13px}
      #owned{width:var(--size);height:17px}
      @media (scripting:none){@property --size{syntax:"<length>";inherits:false;initial-value:21px}}
      @media (scripting:initial-only){@property --size{syntax:"<length>";inherits:false;initial-value:27px}}
      @media (scripting:enabled){@property --size{syntax:"<length>";inherits:false;initial-value:39px}
        Panel#owned::before{content:"";width:12px;height:7px;background-color:green}}
      @media (scripting){#owned{height:29px}}
      @media not (scripting){#owned{height:19px}}
    )CSS";},{},{"app://owned-document.css"});
    style.add(1,Type::Panel);style.identity(1,"owned");
    style.add(2,Type::Button);style.place(2,1);
    auto unknown=[&]{CHECK(style.resolve(1).width==13.f);CHECK(style.resolve(1).height==17.f);};
    CHECK(style.viewport({800,600}));unknown();
    style.setScriptingLookup([]{return detail::nativeDocumentScripting();});
    CHECK(style.refreshMediaEnvironment());CHECK(style.resolve(1).width==21.f);CHECK(style.resolve(1).height==19.f);
    CHECK(style.viewport({390,844}));CHECK(style.resolve(1).width==21.f);
    CHECK(!style.refreshMediaEnvironment());
    std::optional<S> verified=S::Enabled;
    style.setScriptingLookup([&]{return verified;});
    CHECK(style.refreshMediaEnvironment());CHECK(style.resolve(1).width==39.f);
    CHECK(style.resolve(1).height==29.f);CHECK(style.resolve(1).generatedText[0].present);
    verified=S::InitialOnly;CHECK(style.refreshMediaEnvironment());CHECK(style.resolve(1).width==27.f);
    CHECK(!style.resolve(1).generatedText[0].present);
    CHECK(style.viewport({844,390}));CHECK(style.resolve(1).width==27.f);
    style.setScriptingLookup({});CHECK(style.refreshMediaEnvironment());unknown();
    CHECK(!style.refreshMediaEnvironment());
  }

  void cssNavControlsWithoutProvider() {
    using namespace ladybyte::ui;using N=ladybyte::css::MediaNavControls;
    ios_detail::StyleTree style([](const std::string&){return R"CSS(
      #shell{width:13px;height:17px}
      @media (nav-controls:none){#shell{width:21px}}
      @media (nav-controls:back){#shell{width:27px}}
      @media (nav-controls){#shell{height:29px}}
      @media not (nav-controls){#shell{height:19px}}
    )CSS";},{},{"app://nav-shell.css"});
    style.setDisplayModeLookup([]()->std::optional<ladybyte::css::MediaDisplayMode>{
      return ladybyte::css::MediaDisplayMode::Standalone;});
    style.add(1,Type::Panel);style.identity(1,"shell");
    style.add(2,Type::Button);style.identity(2,"authored-back");style.place(2,1);
    auto unknown=[&] {CHECK(style.resolve(1).width==13.f);CHECK(style.resolve(1).height==17.f);};
    CHECK(style.viewport({800,600}));unknown();CHECK(!style.refreshMediaEnvironment());
    CHECK(style.viewport({400,250}));unknown();
    std::optional<N> verified;
    style.setNavControlsLookup([&]{return verified;});
    verified=N::Back;CHECK(style.refreshMediaEnvironment());
    CHECK(style.resolve(1).width==27.f);CHECK(style.resolve(1).height==29.f);
    CHECK(style.viewport({600,400}));CHECK(style.resolve(1).width==27.f);
    CHECK(!style.refreshMediaEnvironment());
    verified=N::None;CHECK(style.refreshMediaEnvironment());
    CHECK(style.resolve(1).width==21.f);CHECK(style.resolve(1).height==19.f);
    style.setNavControlsLookup({});CHECK(style.refreshMediaEnvironment());unknown();
    CHECK(!style.refreshMediaEnvironment());
  }

  void cssDisplayMode() {
    using namespace ladybyte::ui;using D=ladybyte::css::MediaDisplayMode;
    ios_detail::StyleTree style([](const std::string&){return R"CSS(
      @property --size{syntax:"<length>";inherits:false;initial-value:13px}
      #mode{width:var(--size);height:17px}
      @media (display-mode:standalone){@property --size{syntax:"<length>";inherits:false;initial-value:27px}}
      @media (display-mode:fullscreen){
        @property --size{syntax:"<length>";inherits:false;initial-value:39px}
        #mode{padding:9px} Panel#mode::before{content:"";width:12px;height:7px;background-color:green}}
      @media (display-mode:browser){#mode{height:91px}}
    )CSS";},{},{"app://display.css"});
    std::optional<D> mode;
    style.setDisplayModeLookup([&]{return mode;});
    style.add(1,Type::Panel);style.identity(1,"mode");
    CHECK(style.viewport({800,600}));CHECK(style.resolve(1).width==13.f);
    mode=D::Standalone;CHECK(style.refreshMediaEnvironment());CHECK(style.resolve(1).width==27.f);
    mode=D::Fullscreen;auto wide=style.resolve(1);
    CHECK(wide.width==39.f);CHECK(wide.padding->left==9.f);CHECK(wide.generatedText[0].present);
    CHECK(style.refreshMediaEnvironment());CHECK(!style.refreshMediaEnvironment());
    mode=D::Browser;CHECK(style.refreshMediaEnvironment());
    auto browser=style.resolve(1);CHECK(browser.width==13.f);CHECK(browser.height==91.f);
    CHECK(!browser.generatedText[0].present);
    mode.reset();CHECK(style.refreshMediaEnvironment());CHECK(style.resolve(1).height==17.f);
    CHECK(!style.refreshMediaEnvironment());
  }

  void cssVideoColorCapabilities() {
    using namespace ladybyte::ui;
    using A=ladybyte::css::MediaColorCapabilities;
    using V=ladybyte::css::MediaVideoPlane;
    using C=ladybyte::css::MediaVideoCapabilities;
    ios_detail::StyleTree style([](const std::string&){return R"CSS(
      @property --vsize{syntax:"<length>";inherits:false;initial-value:13px}
      #video{width:var(--vsize);height:17px}
      @media (video-color-gamut:srgb){@property --vsize{syntax:"<length>";inherits:false;initial-value:27px}}
      @media (video-color-gamut:p3){@property --vsize{syntax:"<length>";inherits:false;initial-value:39px}}
      @media (video-dynamic-range:standard){#video{padding:3px}}
      @media (video-dynamic-range:high){#video{padding:9px} Panel#video::before{content:"";width:12px;height:7px;background-color:green}}
      @media (dynamic-range:high){#video{height:91px}}
    )CSS";},{},{"app://video.css"});
    const A sdr{.srgb=true,.p3=false,.standardRange=true,.highRange=false};
    const A hdr{.rec2020=true,.highRange=true};
    C video;
    style.setRendererColorLookup([&]{return sdr;});
    style.setOutputCapabilitiesLookup([&]{return ladybyte::css::MediaOutputCapabilities{.visual=hdr};});
    style.setVideoColorLookup([&]{return video;});
    style.add(1,Type::Panel);style.identity(1,"video");
    CHECK(style.viewport({800,600}));CHECK(style.resolve(1).width==13.f);
    video={V::Independent,hdr,hdr};
    auto wide=style.resolve(1);CHECK(wide.width==39.f);CHECK(wide.padding->left==9.f);
    CHECK(wide.generatedText[0].present);CHECK(wide.height==17.f);
    CHECK(style.refreshMediaEnvironment());CHECK(!style.refreshMediaEnvironment());
    video={V::Shared};CHECK(style.refreshMediaEnvironment());
    auto narrow=style.resolve(1);CHECK(narrow.width==27.f);CHECK(narrow.padding->left==3.f);
    CHECK(!narrow.generatedText[0].present);
    video={};CHECK(style.refreshMediaEnvironment());CHECK(style.resolve(1).width==13.f);
    CHECK(!style.refreshMediaEnvironment());
  }

  void cssOutputMediaCapabilities() {
    using namespace ladybyte::ui;using ladybyte::graphics::Color;
    using Output=ladybyte::css::MediaOutputCapabilities;
    using RT=ladybyte::core::RichText;using Tag=ladybyte::core::InlineTag;
    ios_detail::StyleTree style([](const std::string&) {return R"CSS(
      @property --size{syntax:"<length>";inherits:false;initial-value:13px}
      #out{width:var(--size);height:40px}
      @media (color >= 8) {
        @property --size{syntax:"<length>";inherits:false;initial-value:39px}
        @layer high,low;
        Panel#out::before{content:"";width:12px;height:7px;background-color:green}
        #rich Span{font-size:23px;color:red}
      }
      @layer low{#out{color:red}} @layer high{#out{color:blue}}
      @media (monochrome > 0) {
        @property --size{syntax:"<length>";inherits:false;initial-value:27px}
        #rich Span{font-size:17px;color:blue}
      }
      @media (color-index >= 256){#out{padding:9px}}
      @media (color-index:0){#out{padding:3px}}
      @media not (color){#out{margin-top:5px}}
    )CSS";},{},{"app://out.css"});
    ios_detail::StyleTree quiet([](const std::string&){return "Panel{color:red}";},{},{"app://quiet.css"});
    int reads=0;quiet.setOutputCapabilitiesLookup([&]{++reads;return Output{8,0,0};});
    quiet.add(1,Type::Panel);quiet.viewport({800,600});(void)quiet.resolve(1);
    CHECK(!quiet.refreshMediaEnvironment());CHECK(reads==0);
    Output output;style.setOutputCapabilitiesLookup([&]{return output;});
    style.add(1,Type::Panel);style.add(2,Type::Panel);style.identity(2,"out");style.place(2,1);
    style.add(3,Type::P);style.identity(3,"rich");style.place(3,1);
    auto rich=RT::mark(Tag::Span,RT::text("Output"));style.richText(3,&rich);
    auto runs=[&]{return rich.runs(true,style.richResolver(3,{16.f,false,false},rich),style.richInitial(3));};
    CHECK(style.viewport({800,600}));CHECK(style.resolve(2).width==13.f);
    CHECK(!style.resolve(2).padding||style.resolve(2).padding->left==0.f);
    output={8,0,0};
    auto changed=style.resolve(2);
    CHECK(changed.width==39.f);CHECK(changed.padding->left==3.f);
    CHECK(changed.foreground==(Color{255,0,0}));CHECK(changed.generatedText[0].width==12.f);
    CHECK(runs()[0].style.scale==23.f/16.f);
    CHECK(style.refreshMediaEnvironment());CHECK(!style.refreshMediaEnvironment());
    output={0,4,0};CHECK(style.refreshMediaEnvironment());
    changed=style.resolve(2);CHECK(changed.width==27.f);CHECK(changed.padding->left==3.f);
    CHECK(changed.margin&&changed.margin->top==5.f);
    CHECK(changed.foreground==(Color{0,0,255}));CHECK(!changed.generatedText[0].present);
    CHECK(runs()[0].style.scale==17.f/16.f);
    output={.colorBits=2,.colorIndexEntries=256};CHECK(style.refreshMediaEnvironment());
    CHECK(style.resolve(2).width==13.f);CHECK(style.resolve(2).padding->left==9.f);
    output={};CHECK(style.refreshMediaEnvironment());CHECK(!style.refreshMediaEnvironment());
    CHECK(style.resolve(2).width==13.f);
    CHECK(!style.resolve(2).padding||style.resolve(2).padding->left==0.f);
  }

  void cssAccessibilityMediaPreferences() {
    using namespace ladybyte::ui;using ladybyte::graphics::Color;
    using Contrast=ladybyte::css::MediaContrast;
    using Preferences=ladybyte::css::MediaAccessibilityPreferences;
    using RT=ladybyte::core::RichText;using Tag=ladybyte::core::InlineTag;
    ios_detail::StyleTree style([](const std::string&) {return R"CSS(
      @property --a11y-size {syntax:"<length>";inherits:false;initial-value:13px}
      #a11y{width:var(--a11y-size);height:40px}
      @media (forced-colors:none){#a11y{margin-top:5px}}
      @media (forced-colors:active){#a11y{margin-top:99px}}
      @media (prefers-contrast:no-preference) {@property --a11y-size{syntax:"<length>";inherits:false;initial-value:27px}}
      @media (prefers-contrast:more) {@property --a11y-size{syntax:"<length>";inherits:false;initial-value:39px}}
      @media (prefers-contrast:less) {@property --a11y-size{syntax:"<length>";inherits:false;initial-value:31px}}
      @media (prefers-contrast:custom) {@property --a11y-size{syntax:"<length>";inherits:false;initial-value:45px}}
      @media (prefers-contrast:more) and (prefers-reduced-transparency:reduce) {
        @layer high,low;
        Panel#a11y::before{content:"";width:12px;height:7px;background-color:green}
      }
      @layer low{#a11y{color:red}} @layer high{#a11y{color:blue}}
      @media (prefers-reduced-transparency:reduce){#a11y{padding:8px}#a11y-rich Span{font-size:23px;color:red}}
      @media (prefers-reduced-transparency:no-preference){#a11y-rich Span{font-size:17px;color:blue}}
      @media not (prefers-reduced-transparency){#a11y{padding:3px}}
    )CSS";},{},{"app://a11y.css"});
    ios_detail::StyleTree quiet([](const std::string&){return "Panel{color:red}";},{},{"app://quiet.css"});
    int calls=0;quiet.setAccessibilityPreferencesLookup([&]{++calls;return Preferences{.contrast=Contrast::More};});
    quiet.add(1,Type::Panel);quiet.viewport({800,600});(void)quiet.resolve(1);
    CHECK(!quiet.refreshMediaEnvironment());CHECK(calls==0);
    Preferences preferences;
    style.setAccessibilityPreferencesLookup([&]{return preferences;});
    style.add(1,Type::Panel);style.add(2,Type::Panel);style.identity(2,"a11y");style.place(2,1);
    style.add(3,Type::P);style.identity(3,"a11y-rich");style.place(3,1);
    auto rich=RT::mark(Tag::Span,RT::text("Contrast"));style.richText(3,&rich);
    auto runs=[&]{return rich.runs(true,style.richResolver(3,{16.f,false,false},rich),style.richInitial(3));};
    CHECK(style.viewport({800,600}));CHECK(style.resolve(2).width==13.f);
    CHECK(!style.resolve(2).padding||style.resolve(2).padding->left==0.f);
    using portable_detail::appleAccessibilityPreferences;
    CHECK(appleAccessibilityPreferences({}, {})==Preferences{});
    CHECK(appleAccessibilityPreferences(true,{}).contrast==Contrast::More);
    CHECK(!appleAccessibilityPreferences(true,{}).reducedTransparency.has_value());
    CHECK(appleAccessibilityPreferences({},false).reducedTransparency==false);
    CHECK(!appleAccessibilityPreferences({},false).contrast.has_value());
    preferences=appleAccessibilityPreferences(false,false);
    CHECK(style.refreshMediaEnvironment());CHECK(!style.refreshMediaEnvironment());
    CHECK(style.resolve(2).width==27.f);CHECK(style.resolve(2).padding->left==3.f);
    CHECK(runs()[0].style.scale==17.f/16.f);
    preferences=appleAccessibilityPreferences(true,true);
    auto changed=style.resolve(2);
    CHECK(changed.width==39.f);CHECK(changed.padding->left==8.f);
    CHECK(changed.margin&&changed.margin->top==5.f);
    CHECK(changed.foreground==(Color{255,0,0}));CHECK(changed.generatedText[0].width==12.f);
    CHECK(runs()[0].style.scale==23.f/16.f);
    CHECK(style.refreshMediaEnvironment());CHECK(!style.refreshMediaEnvironment());
    preferences={.contrast=Contrast::Less,.reducedTransparency=false};
    CHECK(style.refreshMediaEnvironment());CHECK(style.resolve(2).width==31.f);
    CHECK(style.resolve(2).foreground==(Color{0,0,255}));CHECK(!style.resolve(2).generatedText[0].present);
    preferences={.contrast=Contrast::Custom};CHECK(style.refreshMediaEnvironment());
    CHECK(style.resolve(2).width==45.f);
    CHECK(!style.resolve(2).padding||style.resolve(2).padding->left==0.f);
    preferences={.reducedTransparency=true};CHECK(style.viewport({800,600}));
    CHECK(!style.viewport({800,600}));CHECK(style.resolve(2).width==13.f);
    CHECK(style.resolve(2).padding->left==8.f);
    preferences={};CHECK(style.refreshMediaEnvironment());CHECK(style.resolve(2).width==13.f);
    CHECK(!style.resolve(2).padding||style.resolve(2).padding->left==0.f);
  }

  void cssMediaViewportActivation() {
    using namespace ladybyte::ui;using ladybyte::graphics::Color;
    using RT=ladybyte::core::RichText;using Tag=ladybyte::core::InlineTag;
    ios_detail::StyleTree style([](const std::string&) { return R"CSS(
      @media (width >= 700px) {
        @layer high,low;
        @property --media-size {syntax:"<length>";inherits:false;initial-value:80px}
        #media{padding:9px} #media-rich Span{font-size:23px;color:red}
        Panel#media::before{content:"";width:12px;height:7px;background-color:green}
      }
      @layer low{#media{color:red}} @layer high{#media{color:blue}}
      @media (width < 700px) {
        @property --media-size {syntax:"<length>";inherits:false;initial-value:30px}
        #media{padding:3px} #media-rich Span{font-size:17px;color:blue}
      }
      #media{width:var(--media-size);height:40px}
    )CSS"; },{},{ "app://media.css" });
    style.add(1,Type::Panel);style.add(2,Type::Panel);style.identity(2,"media");style.place(2,1);
    style.add(3,Type::P);style.identity(3,"media-rich");style.place(3,1);
    auto rich=RT::mark(Tag::Span,RT::text("Responsive"));style.richText(3,&rich);
    auto runs=[&]{return rich.runs(true,style.richResolver(3,{16.f,false,false},rich),style.richInitial(3));};
    style.viewport({800,600},Insets{80,0,80,0});
    auto wide=style.resolve(2);CHECK(wide.width==80.f);CHECK(wide.foreground==(Color{255,0,0}));
    CHECK(wide.padding&&wide.padding->left==9.f);
    CHECK(wide.generatedText[0].width==12.f);
    auto wideRuns=runs();CHECK(wideRuns.size()==1);CHECK(wideRuns[0].style.scale==23.f/16.f);
    style.viewport({600,800});
    auto narrow=style.resolve(2);CHECK(narrow.width==30.f);CHECK(narrow.foreground==(Color{0,0,255}));
    CHECK(narrow.padding&&narrow.padding->left==3.f);
    CHECK(!narrow.generatedText[0].present);
    auto narrowRuns=runs();CHECK(narrowRuns.size()==1);CHECK(narrowRuns[0].style.scale==17.f/16.f);
    style.viewport({800,600},Insets{80,0,80,0});
    CHECK(style.resolve(2).width==80.f);
  }

  void cssRegisteredDocumentHead() {
    using namespace ladybyte::ui;using ladybyte::graphics::Color;
    const auto head=document::makeHead(document::Style(R"CSS(
      @layer low,high;
      @layer high{@property --head-ink{syntax:"<color>";inherits:false;initial-value:green}
        #head-child{color:var(--head-ink);padding:var(--head-padding)}}
      @layer low{@property --head-ink{syntax:"<color>";inherits:false;initial-value:red}
        #head-child{color:blue;padding:1px}}
      @layer outer{@layer inner{#head-child{margin-left:7px}}}
      @layer{#head-child{margin-top:5px}}
      @property --head-padding{syntax:"<length>";inherits:true;initial-value:3px}
      :root{font-size:20px;--head-padding:1em}
    )CSS"));
    ios_detail::StyleTree style([](const std::string&){return "";},{},{});
    style.add(1,Type::Panel);style.add(2,Type::Label);style.identity(2,"head-child");style.place(2,1);
    style.setDocumentStyles(head.styles());
    auto child=style.resolve(2);CHECK(child.foreground==(Color{0,128,0}));CHECK(child.padding && child.padding->left==20.f);
    CHECK(child.margin && child.margin->left==7.f && child.margin->top==5.f);
    CHECK(throws([&]{style.scopedInline(2,head.styles().front().value);}));
    CHECK(throws([&]{style.setDocumentStyles({{false,"@layer a{@import 'remote.css';}"}});}));
    CHECK(style.resolve(2).foreground==(Color{0,128,0}));
    style.setDocumentStyles({});
    CHECK(!style.resolve(2).padding || style.resolve(2).padding->left!=20.f);
  }

  void cssRegisteredColorAndPresentations() {
    using namespace ladybyte::ui;using ladybyte::graphics::Color;
    using RT=ladybyte::core::RichText;using Tag=ladybyte::core::InlineTag;
    auto light=materialTokens("light"),dark=materialTokens("dark");
    ios_detail::StyleTree style([](const std::string&) {
      return R"CSS(
        @property --len {syntax:"<length>";inherits:true;initial-value:5px;}
        @property --n {syntax:"<number>";inherits:false;initial-value:6;}
        @property --ink {syntax:"<color>";inherits:false;initial-value:blue;}
        @property --frozen {syntax:"<color>";inherits:true;initial-value:CanvasText;}
        @property --dynamic {syntax:"<color>";inherits:true;initial-value:currentcolor;}
        :root{font-size:20px;--len:2em;--n:9;--ink:red;color-scheme:dark;--frozen:CanvasText;--dynamic:color-mix(in srgb,currentcolor,white);}
        #rich{font-size:30px;--n:12;--ink:red;color:green;}
        #generated{--n:12;--ink:red;}
        Panel#generated::before{content:"";width:var(--len);height:calc(var(--n)*1px);background-color:var(--ink);}
        TextInput{--ink:red;} TextInput::placeholder{color:var(--ink);}
        #child{color-scheme:light;color:blue;background:var(--frozen);border:1px solid var(--dynamic);}
      )CSS";
    },{},{"app://property.css"});
    style.setThemeTokens(light,light,dark);
    style.add(1,Type::Panel);
    style.add(2,Type::P);style.identity(2,"rich");style.place(2,1);
    style.add(3,Type::Panel);style.identity(3,"generated");style.place(3,1);
    style.add(4,Type::TextInput);style.place(4,1);
    style.add(5,Type::Label);style.identity(5,"child");style.place(5,1);
    auto generated=style.resolve(3).generatedText[0];
    CHECK(generated.width==40.f);CHECK(generated.height==6.f);
    CHECK(generated.background==std::optional(Color{0,0,255,255}));
    CHECK(style.resolve(4).placeholder==std::optional(Color{0,0,255,255}));
    const auto child=style.resolve(5);
    CHECK(child.background==std::optional(dark.onSurface));
    CHECK(child.frame.sides[0].color==std::optional(Color{128,128,255,255}));
    auto rich=RT::mark(Tag::Span,RT::text("Inherited size"),{{"style","font-size:var(--len);color:var(--ink)"}});
    style.richText(2,&rich);
    auto runs=rich.runs(true,style.richResolver(2,{30.f,false,false},rich),style.richInitial(2));
    CHECK(runs.size()==1);CHECK(runs[0].style.scale==40.f/30.f);
    CHECK(runs[0].style.foreground==detail::inlineColor(Color{0,0,255,255}));
    auto cycle=RT::mark(Tag::Span,RT::text("Cycle"),{{"style","--len:2em;font-size:var(--len);color:red"}});
    style.richText(2,&cycle);
    runs=cycle.runs(true,style.richResolver(2,{30.f,false,false},cycle),style.richInitial(2));
    CHECK(runs.size()==1);CHECK(runs[0].style.scale==1.f);
  }

  void cssStandardScope() {
    using namespace ladybyte::ui;using ladybyte::graphics::Color;
    CHECK(!throws([]{document::validateRuntimeStyle("@SCOPE (.a) {Label {color:red}}");}));
    for(auto invalid:{"@scope (.a) {@import 'bad.css';}", "@scope (.a){Label {background:u/**/rl(x)}}",
      "@scope-x (.a){Label{color:red}}","@scope (.a){@font-face {font-family:x;src:url(x)}}",
      "@s/**/cope (.a){Label{color:red}}"})
      CHECK(throws([&]{document::validateRuntimeStyle(invalid);}));
    ios_detail::StyleTree style([](const std::string&) {
      return R"css(
        .item {color:black}
        @scope (.inner) {.item {color:blue} > Label {padding:8px} TextInput::placeholder {color:purple}}
        @scope (.outer) to (.stop) {
          :scope {background-color:red} .item {color:red}
          @scope (.inner) { > Label {background-color:lime} #root :scope > Label {margin:3px} }
        }
        .item {color:black}
        @scope (.outer) {.outer {background-color:blue}}
      )css";
    },{},{ "app://scope.css" });
    style.add(1,Type::Panel);style.identity(1,"root");
    style.add(2,Type::Panel);style.classes(2,{"outer"});style.place(2,1);
    style.add(3,Type::Panel);style.classes(3,{"inner"});style.place(3,2);
    style.add(4,Type::Label);style.classes(4,{"item"});style.place(4,3);
    style.add(5,Type::Panel);style.classes(5,{"stop"});style.place(5,2);
    style.add(6,Type::Label);style.classes(6,{"item"});style.place(6,5);
    style.add(7,Type::Label);style.classes(7,{"item"});style.place(7,2);
    style.add(8,Type::Label);style.classes(8,{"item"});style.place(8,1);
    style.add(9,Type::TextInput);style.place(9,3);
    CHECK((style.resolve(2).background==Color{255,0,0}));
    auto target=style.resolve(4);
    CHECK((target.foreground==Color{0,0,255}));CHECK((target.background==Color{0,255,0}));
    CHECK((style.resolve(6).foreground==Color{0,0,0}));
    CHECK((style.resolve(7).foreground==Color{255,0,0}));
    CHECK((style.resolve(8).foreground==Color{0,0,0}));
    CHECK((style.resolve(9).placeholder==Color{128,0,128}));
    style.classes(3,{});CHECK((style.resolve(4).foreground==Color{255,0,0}));
    style.classes(5,{});CHECK((style.resolve(6).foreground==Color{255,0,0}));
    style.classes(3,"inner");
    style.boundary(2,true);
    style.scopedInline(2,"@scope (.outer) {Label.item {color:green}} Label.item {color:blue}");
    CHECK((style.resolve(4).foreground==Color{0,0,255}));
    style.boundary(2,false);style.boundary(2,true);
    style.scopedInline(2,"Label.item {color:blue} @scope (.outer) {Label.item {color:green}}");
    CHECK((style.resolve(4).foreground==Color{0,128,0}));
    style.boundary(2,false);style.boundary(2,true);
    style.scopedInline(2,"@scope (.inner) {Label.item {color:green}} Label.item {color:blue}");
    CHECK((style.resolve(4).foreground==Color{0,128,0}));
    CHECK((style.resolve(8).foreground==Color{0,0,0}));
  }

  void cssDeviceCmyk() {
    using namespace ladybyte::ui;using ladybyte::graphics::Color;
    ios_detail::StyleTree style([](const std::string&) {
      return R"css(
        #ink {--ink:device-cmyk(0 1 1 0 / .8);color:var(--ink);
          background:device-cmyk(1 0 0 0 / .5);border:1px solid device-cmyk(0,0,1,0)}
        #child {color:rgb(from currentColor b r g / alpha)}
        TextInput::placeholder {color:device-cmyk(0 0 1 0)}
        Panel#ink::before {content:"";color:device-cmyk(0 1 0 0);background-color:device-cmyk(1 0 0 0);width:10px;height:8px}
        Li::marker {color:device-cmyk(0 0 1 0)}
        Dialog:modal::backdrop {background-color:device-cmyk(0 0 0 1 / 40%)}
      )css";
    },{},{ "app://cmyk.css" });
    style.add(1,Type::Panel);
    style.add(2,Type::Panel);style.identity(2,"ink");style.place(2,1);
    style.add(3,Type::Panel);style.identity(3,"child");style.place(3,2);
    style.add(4,Type::TextInput);style.place(4,2);
    style.add(5,Type::Li);style.place(5,2);
    style.add(6,Type::Dialog);style.place(6,1);
    auto panel=style.resolve(2);
    CHECK((panel.foreground==Color{255,0,0,204}));CHECK((panel.background==Color{0,255,255,128}));
    CHECK((panel.frame.sides[0].color==Color{255,255,0}));
    CHECK((style.resolve(3).foreground==Color{0,255,0,204}));
    CHECK((style.resolve(4).placeholder==Color{255,255,0}));
    CHECK((style.resolve(5).markerColor==Color{255,255,0}));
    CHECK((panel.generatedText[0].background==Color{0,255,255}));
    style.attributeFlag(6,"visible",true);style.attributeFlag(6,"modal",true);
    CHECK((style.resolve(6).backdropColor==Color{0,0,0,102}));
    style.inlineStyle(2,"color:light-dark(device-cmyk(0 1 1 0),device-cmyk(1 1 0 0));color-scheme:dark");
    CHECK((style.resolve(2).foreground==Color{0,0,255}));
  }

  void cssContrastColor() {
    using namespace ladybyte::ui;using ladybyte::graphics::Color;
    ios_detail::StyleTree style([](const std::string&) {
      return R"css(
        #root {color:black}
        #box {color:contrast-color(currentColor);background-color:contrast-color(currentColor);
          border:1px solid contrast-color(currentColor)}
        #child {color:black;background-color:inherit}
        TextInput::placeholder {color:contrast-color(currentColor)}
        Panel#box::before {content:"";color:contrast-color(currentColor);
          background-color:contrast-color(currentColor);width:10px;height:8px}
        Li::marker {color:contrast-color(currentColor)}
        Dialog:modal::backdrop {color:contrast-color(currentColor);background-color:contrast-color(currentColor)}
      )css";
    },{},{ "app://contrast.css" });
    style.add(1,Type::Panel);style.identity(1,"root");
    style.add(2,Type::Panel);style.identity(2,"box");style.place(2,1);
    style.add(3,Type::Panel);style.identity(3,"child");style.place(3,2);
    style.add(4,Type::TextInput);style.place(4,2);
    style.add(5,Type::Li);style.place(5,2);
    style.add(6,Type::Dialog);style.place(6,1);
    auto panel=style.resolve(2);
    CHECK((panel.foreground==Color{255,255,255}));CHECK((panel.background==Color{0,0,0}));
    CHECK((panel.frame.sides[0].color==Color{0,0,0}));
    CHECK((style.resolve(3).background==Color{255,255,255}));
    CHECK((style.resolve(4).placeholder==Color{0,0,0}));
    CHECK((style.resolve(5).markerColor==Color{0,0,0}));
    CHECK((panel.generatedText[0].background==Color{255,255,255}));
    style.attributeFlag(6,"visible",true);style.attributeFlag(6,"modal",true);
    CHECK((style.resolve(6).backdropColor==Color{0,0,0}));
    style.inlineStyle(1,"color:white");
    CHECK((style.resolve(2).foreground==Color{0,0,0}));
    CHECK((style.resolve(2).background==Color{255,255,255}));
    CHECK((style.resolve(3).background==Color{255,255,255}));
  }

  void cssRelativeColor() {
    using namespace ladybyte::ui;using ladybyte::graphics::Color;
    ios_detail::StyleTree style([](const std::string&) {
      return R"css(
        #root {color:rgb(40 80 120)}
        #box {color:rgb(from currentColor calc(r + 20) b g);
          background-color:rgb(from currentColor r g b / 50%);
          border:2px solid rgb(from currentColor calc(r / 2) g b)}
        #child {color:lime;background-color:inherit}
        TextInput::placeholder {color:rgb(from currentColor b r g)}
        Panel#box::before {content:"";color:rgb(from currentColor b r g);
          background-color:rgb(from currentColor r g b / 50%);width:10px;height:8px}
        Li::marker {color:rgb(from currentColor b r g)}
        Dialog:modal::backdrop {color:rgb(from currentColor b r g);background-color:rgb(from currentColor r g b / 50%)}
      )css";
    },{},{ "app://relative.css" });
    style.add(1,Type::Panel);style.identity(1,"root");
    style.add(2,Type::Panel);style.identity(2,"box");style.place(2,1);
    style.add(3,Type::Panel);style.identity(3,"child");style.place(3,2);
    style.add(4,Type::TextInput);style.place(4,2);
    style.add(5,Type::Li);style.place(5,2);
    style.add(6,Type::Dialog);style.place(6,1);
    auto panel=style.resolve(2);
    CHECK((panel.foreground==Color{60,120,80}));
    CHECK((panel.background==Color{60,120,80,128}));
    CHECK((panel.frame.sides[0].color==Color{30,120,80}));
    CHECK((style.resolve(3).background==Color{0,255,0,128}));
    CHECK((style.resolve(4).placeholder==Color{80,60,120}));
    CHECK((style.resolve(5).markerColor==Color{80,60,120}));
    CHECK((panel.generatedText[0].background==Color{80,60,120,128}));
    style.attributeFlag(6,"visible",true);style.attributeFlag(6,"modal",true);
    CHECK((style.resolve(6).backdropColor==Color{120,40,80,128}));
    style.inlineStyle(1,"color:rgb(90 70 50)");
    CHECK((style.resolve(2).foreground==Color{110,50,70}));
    CHECK((style.resolve(2).background==Color{110,50,70,128}));
    CHECK((style.resolve(3).background==Color{0,255,0,128}));
  }

  void cssDeferredColorMix() {
    using namespace ladybyte::ui;using ladybyte::graphics::Color;
    ios_detail::StyleTree style([](const std::string&) {
      return R"css(
        #root {color:red;color-scheme:dark}
        #box {color:color-mix(in srgb,currentColor,blue);
          background:color-mix(in srgb,CanvasText,currentColor);
          border:2px solid color-mix(in srgb,currentColor,black)}
        #child {color:lime;color-scheme:light;background-color:inherit}
        Panel#box::before {content:"";color:color-mix(in srgb,currentColor,white);
          background-color:color-mix(in srgb,currentColor,black);width:10px;height:8px}
        TextInput::placeholder {color:color-mix(in srgb,currentColor,white)}
        Li::marker {color:color-mix(in srgb,currentColor,white)}
        Dialog:modal::backdrop {color:color-mix(in srgb,currentColor,blue);background-color:color-mix(in srgb,currentColor,white)}
      )css";
    },{},{ "app://contextual-mix.css" });
    auto light=materialTokens("light"),dark=materialTokens("dark");style.setThemeTokens(light,light,dark);
    style.add(1,Type::Panel);style.identity(1,"root");
    style.add(2,Type::Panel);style.identity(2,"box");style.place(2,1);
    style.add(3,Type::Panel);style.identity(3,"child");style.place(3,2);
    style.add(4,Type::TextInput);style.place(4,2);
    style.add(5,Type::Li);style.place(5,2);
    style.add(6,Type::Dialog);style.place(6,1);
    auto panel=style.resolve(2);
    CHECK((panel.foreground==Color{128,0,128}));CHECK(!panel.foregroundExpression);
    CHECK(panel.backgroundExpression);CHECK((panel.frame.sides[0].color==Color{64,0,64}));
    auto child=style.resolve(3);CHECK(child.backgroundExpression);
    // CanvasText resolves at the parent's dark scheme, then the
    // inherited currentColor expression uses the child's green ink.
    CHECK(child.backgroundValue->channels[0]==dark.onSurface.red/510.);
    CHECK(std::abs(*child.backgroundValue->channels[1]-(dark.onSurface.green/255.+1.)/2.)<1e-10);
    CHECK(child.backgroundValue->channels[2]==dark.onSurface.blue/510.);
    CHECK((panel.generatedText[0].background==Color{96,64,96}));
    CHECK((style.resolve(4).placeholder==Color{191,128,191}));
    CHECK((style.resolve(5).markerColor==Color{191,128,191}));
    style.attributeFlag(6,"visible",true);style.attributeFlag(6,"modal",true);
    CHECK((style.resolve(6).backdropColor==Color{191,128,191}));
    style.inlineStyle(1,"color:blue");CHECK((style.resolve(2).foreground==Color{0,0,255}));
    CHECK(style.resolve(3).backgroundValue==child.backgroundValue);
  }

  void cssAbsoluteColorMix() {
    using namespace ladybyte::ui;using Space=ladybyte::css::detail::FunctionalColorSpace;
    ios_detail::StyleTree style([](const std::string&) {
      return R"css(
        #mix {--ink:color-mix(in srgb,red 25%,blue);color:var(--ink);color-scheme:dark;
          background-color:color-mix(in srgb,light-dark(red,blue),lime);
          border:2px solid color-mix(in srgb-linear,red,blue);
          outline:1px dotted color-mix(in oklch,oklch(.6 .24 30),oklch(.8 .15 90))}
        Panel#mix::before {content:"";color:color-mix(in srgb,red,blue);background-color:currentColor;width:12px;height:8px}
        TextInput::placeholder {color:color-mix(in srgb,red,blue)}
        Li::marker {color:color-mix(in srgb,red,blue)}
        Dialog:modal::backdrop {background-color:color-mix(in srgb,red 30%,blue 30%)}
      )css";
    },{},{ "app://absolute-mix.css" });
    style.add(1,Type::Panel);style.identity(1,"mix");
    style.add(2,Type::TextInput);style.place(2,1);
    style.add(3,Type::Li);style.place(3,1);
    style.add(4,Type::Dialog);style.place(4,1);
    auto panel=style.resolve(1);
    CHECK(panel.foregroundValue->space==Space::Srgb);CHECK(panel.foregroundValue->channels[0]==.25);
    CHECK((panel.background==ladybyte::graphics::Color{0,128,128}));
    CHECK(panel.frame.sides[0].colorValue->space==Space::SrgbLinear);
    CHECK((panel.frame.sides[0].color==ladybyte::graphics::Color{188,0,188}));
    CHECK(panel.frame.outline.colorValue->space==Space::Oklch);
    CHECK(panel.frame.outline.colorValue->channels[2]==60.);
    CHECK(panel.generatedText[0].colorValue==panel.generatedText[0].backgroundValue);
    CHECK((style.resolve(2).placeholder==ladybyte::graphics::Color{128,0,128}));
    CHECK((style.resolve(3).markerColor==ladybyte::graphics::Color{128,0,128}));
    style.attributeFlag(4,"visible",true);style.attributeFlag(4,"modal",true);
    auto modal=style.resolve(4);CHECK((modal.backdropColor==ladybyte::graphics::Color{128,0,128,153}));
    CHECK(modal.backdropColorValue->alpha==.6);
  }

  void cssPresentationColorPrecision() {
    using namespace ladybyte::ui;using Space=ladybyte::css::detail::FunctionalColorSpace;
    ios_detail::StyleTree style([](const std::string&) {
      return R"css(
        #precise-pseudo {color:color(display-p3 1.125 none .3167 / .422);
          background:oklch(.65 .3125 62.125 / none);color-scheme:dark}
        Panel#precise-pseudo::before {content:"";color:light-dark(red,rgb(127.25 0 0 / .3167));background-color:currentColor;width:10px;height:8px}
        Panel#precise-pseudo::after {content:"";color:inherit;background-color:inherit;width:10px;height:8px}
        Li#marker::marker {color:lab(56.25 109.9 none / .422)}
        Li#marker.context::marker {color:currentColor}
        Dialog {color:rgb(127.25 0 0 / .3167);background-color:oklch(.65 .3125 62.125 / none)}
        Dialog:modal::backdrop {background-color:currentColor}
        Dialog.inherit:modal::backdrop {background-color:inherit}
        @layer base { #layer::marker {color:color(display-p3 .1234 none .5678)} }
        @layer top { #layer::marker {color:blue;color:revert-layer} }
      )css";
    },{},{ "app://presentation-precision.css" });
    style.add(1,Type::Panel);style.identity(1,"precise-pseudo");
    style.add(2,Type::Li);style.identity(2,"marker");style.place(2,1);
    style.add(3,Type::Dialog);style.place(3,1);
    style.add(4,Type::Li);style.identity(4,"layer");style.place(4,1);
    auto panel=style.resolve(1);
    CHECK(panel.generatedText[0].colorValue->channels[0]==127.25/255.);
    CHECK(panel.generatedText[0].backgroundValue==panel.generatedText[0].colorValue);
    CHECK((panel.generatedText[0].background==ladybyte::graphics::Color{127,0,0,81}));
    CHECK(panel.generatedText[1].colorValue==panel.foregroundValue);
    CHECK(panel.generatedText[1].backgroundValue==panel.backgroundValue);
    auto marker=style.resolve(2);CHECK(marker.markerColorValue->space==Space::Lab);CHECK(!marker.markerColorValue->channels[2]);
    style.classes(2,"context");CHECK(style.resolve(2).markerColorValue==panel.foregroundValue);
    style.attributeFlag(3,"visible",true);style.attributeFlag(3,"modal",true);
    auto dialog=style.resolve(3);
    CHECK(dialog.backdropColorValue==dialog.foregroundValue);CHECK((dialog.backdropColor==ladybyte::graphics::Color{127,0,0,81}));
    style.classes(3,"inherit");dialog=style.resolve(3);
    CHECK(dialog.backdropColorValue==dialog.backgroundValue);CHECK(!dialog.backdropColorValue->alpha);
    auto layered=style.resolve(4);CHECK(layered.markerColorValue->channels[0]==.1234);
    CHECK(!layered.markerColorValue->channels[1]);
  }

  void cssRichColorPrecision() {
    using namespace ladybyte::ui;using RT=ladybyte::core::RichText;using Tag=ladybyte::core::InlineTag;
    using Space=ladybyte::css::detail::FunctionalColorSpace;
    ios_detail::StyleTree style([](const std::string&) {
      return R"css(
        P {color:color(display-p3 1.125 none .3167 / .422);background:rgb(30.25 40.25 50.25 / .5)}
        #host {color:inherit;background-color:inherit}
        #outer {color:rgb(127.25 0 0 / .3167);background-color:currentColor}
        #child {color:currentColor;background-color:inherit}
        @layer base { #layer {color:lab(56.25 109.9 none / .422)} }
        @layer top { #layer {color:red;color:revert-layer} }
      )css";
    },{},{ "app://rich-precision.css" });
    style.add(1,Type::P);
    auto rich=RT::join(RT::mark(Tag::Span,RT::text("Host"),{{"id","host"}}),
      RT::mark(Tag::Span,RT::mark(Tag::Span,RT::text("Child"),{{"id","child"}}),{{"id","outer"}}),
      RT::mark(Tag::Span,RT::text("Layer"),{{"id","layer"}}));
    style.richText(1,&rich);
    auto colors=std::make_shared<detail::RichColorStates>();
    auto runs=rich.runs(true,style.richResolver(1,{16.f,false,false},rich,colors));
    auto state=[&](std::string_view id)->const detail::RichComputedColors& {
      const auto it=std::ranges::find_if(*colors,[&](const auto& pair){return pair.first->attribute("id")==id;});
      CHECK(it!=colors->end());return it->second;
    };
    const auto paragraph=style.resolve(1);
    CHECK(state("host").foreground==paragraph.foregroundValue);CHECK(state("host").background==paragraph.backgroundValue);
    CHECK(state("outer").foreground->channels[0]==127.25/255.);CHECK(state("outer").foreground->alpha==.3167);
    CHECK(state("outer").foreground==state("outer").background);
    CHECK(state("child").foreground==state("outer").foreground);CHECK(state("child").background==state("outer").background);
    CHECK(state("layer").foreground->space==Space::Lab);CHECK(!state("layer").foreground->channels[2]);
    auto found=std::ranges::find_if(runs,[](const auto& run){return run.text.find("Child")!=std::string::npos;});
    CHECK(found!=runs.end());CHECK((found->style.foreground==ladybyte::core::InlineColor{127,0,0,81}));
    CHECK((found->style.background==ladybyte::core::InlineColor{127,0,0,81}));
  }

  void cssFrameColorPrecision() {
    using namespace ladybyte::ui;using Space=ladybyte::css::detail::FunctionalColorSpace;
    ios_detail::StyleTree style([](const std::string&) {
      return R"css(
        #frame {color:color(display-p3 1.125 none .3167 / .422);
          border:2px solid currentColor;
          outline:1px dotted oklch(.65 .3125 62.125 / none);
          --edge:rgb(127.25 0 0 / .3167);direction:rtl;border-inline-start-color:var(--edge)}
        #frame.selected {color-scheme:dark;
          border-inline-start-color:light-dark(red,lab(56.25 109.9 none / .422))}
        #child {border:inherit;outline:inherit}
        #direct {placeholder-color:currentColor}
        #pseudo {placeholder-color:red}
        #pseudo::placeholder {color:rgb(64.25 32.5 0 / .7)}
        #pseudo.context::placeholder {color:currentColor}
        @layer base { #reset {outline-color:color(display-p3 .1234 none .5678)} }
        @layer top { #reset {outline-color:blue;outline-color:revert-layer} }
      )css";
    },{},{ "app://frame-precision.css" });
    style.add(1,Type::Panel);style.identity(1,"frame");
    style.add(2,Type::Panel);style.identity(2,"child");style.place(2,1);
    style.add(3,Type::TextInput);style.identity(3,"direct");style.place(3,1);
    style.add(4,Type::TextInput);style.identity(4,"pseudo");style.place(4,1);
    style.add(5,Type::Panel);style.identity(5,"reset");style.place(5,1);
    auto parent=style.resolve(1);
    CHECK(parent.frame.sides[0].currentColor);
    CHECK(parent.frame.sides[0].colorValue==parent.foregroundValue);
    CHECK(parent.frame.sides[1].colorValue->channels[0]==127.25/255.);
    CHECK(parent.frame.sides[1].colorValue->alpha==.3167);
    CHECK(parent.frame.outline.colorValue->space==Space::Oklch);
    CHECK(!parent.frame.outline.colorValue->alpha);
    const auto child=style.resolve(2);
    CHECK(child.frame.sides[1].colorValue==parent.frame.sides[1].colorValue);
    CHECK(child.frame.outline.colorValue==parent.frame.outline.colorValue);
    CHECK(style.resolve(3).placeholderValue==parent.foregroundValue);
    auto hint=style.resolve(4);CHECK(hint.placeholderValue->channels[0]==64.25/255.);
    CHECK(hint.placeholderValue->channels[1]==32.5/255.);CHECK(hint.placeholderValue->alpha==.7);
    style.classes(4,"context");CHECK(style.resolve(4).placeholderValue==parent.foregroundValue);
    style.classes(1,"selected");parent=style.resolve(1);
    CHECK(parent.frame.sides[1].colorValue->space==Space::Lab);CHECK(!parent.frame.sides[1].colorValue->channels[2]);
    auto reset=style.resolve(5);CHECK(reset.frame.outline.colorValue->channels[0]==.1234);
    CHECK(!reset.frame.outline.colorValue->channels[1]);
  }

  void cssComputedColorPrecision() {
    using namespace ladybyte::ui;using Space=ladybyte::css::detail::FunctionalColorSpace;
    ios_detail::StyleTree style([](const std::string&) {
      return R"css(
        #exact { --ink: color(display-p3 1.125 none .3167 / .422); color:var(--ink);
          background:oklch(.65 .3125 62.125 / none) }
        #inherit { background-color:inherit }
        #context { color:currentColor; background-color:currentColor }
        #context.dark { color-scheme:dark; color:light-dark(red, rgb(127.25 0 0 / .3167)) }
        @layer base { #reset {color:lab(56.25 109.9 none / .422)} }
        @layer top { #reset {color:blue;color:revert-layer} }
      )css";
    },{},{ "app://color-precision.css" });
    style.add(1,Type::Panel);style.identity(1,"exact");
    style.add(2,Type::Panel);style.identity(2,"inherit");style.place(2,1);
    style.add(3,Type::Panel);style.identity(3,"context");style.place(3,2);
    style.add(4,Type::Panel);style.identity(4,"reset");style.place(4,1);
    const auto parent=style.resolve(1),child=style.resolve(2),context=style.resolve(3);
    CHECK(parent.foregroundValue);CHECK(parent.foregroundValue->space==Space::DisplayP3);
    CHECK(parent.foregroundValue->channels[0]==1.125);CHECK(!parent.foregroundValue->channels[1]);
    CHECK(parent.foregroundValue->channels[2]==.3167);CHECK(parent.foregroundValue->alpha==.422);
    CHECK(child.foregroundValue==parent.foregroundValue);CHECK(child.backgroundValue==parent.backgroundValue);
    CHECK(context.foregroundValue==parent.foregroundValue);CHECK(context.backgroundValue==parent.foregroundValue);
    CHECK(context.foreground==parent.foreground);CHECK(context.background==context.foreground);
    style.classes(3,"dark");const auto dark=style.resolve(3);
    CHECK(dark.foregroundValue->channels[0]==127.25/255.);CHECK(dark.foregroundValue->alpha==.3167);
    CHECK(dark.backgroundValue==dark.foregroundValue);
    auto reset=style.resolve(4);CHECK(reset.foregroundValue->space==Space::Lab);
    CHECK(reset.foregroundValue->channels[0]==56.25);CHECK(!reset.foregroundValue->channels[2]);
    style.inlineStyle(4,"color:inherit");CHECK(style.resolve(4).foregroundValue==parent.foregroundValue);
    style.inlineStyle(4,"color:#1234");CHECK(style.resolve(4).foregroundValue==ladybyte::css::detail::srgbColorValue(17,34,51,68));
  }

  void cssLightDark() {
    using namespace ladybyte::ui;using ladybyte::graphics::Color;
    ios_detail::StyleTree style([](const std::string&) {
      return R"css(
        #ld-root { color-scheme:light dark; --surface:light-dark(white,black); }
        #ld-box {color:light-dark(red,blue);background:var(--surface);
          border:2px solid light-dark(green,yellow);outline-color:light-dark(currentColor,CanvasText);
          color-scheme:dark}
        #ld-box.light {color-scheme:light}
        #ld-box.auto {color-scheme:light dark}
        #ld-child {color-scheme:light;background-color:light-dark(currentColor,black)}
        Panel#ld-box::before {content:"";color:light-dark(red,blue);background-color:light-dark(green,yellow);width:10px;height:8px}
        TextInput::placeholder {color:light-dark(red,currentColor)}
        Li::marker {color:light-dark(red,blue)}
        Dialog {color-scheme:dark}
        Dialog:modal::backdrop {background-color:light-dark(#11111180,#22222280)}
      )css";
    },{},{ "app://light-dark.css" });
    auto light=materialTokens("light"),dark=materialTokens("dark");
    style.setThemeTokens(light,light,dark);
    style.add(1,Type::Panel);style.identity(1,"ld-root");
    style.add(2,Type::Panel);style.identity(2,"ld-box");style.place(2,1);
    style.add(3,Type::Panel);style.identity(3,"ld-child");style.place(3,2);
    style.add(4,Type::TextInput);style.place(4,2);
    style.add(5,Type::Li);style.place(5,2);
    style.add(6,Type::Dialog);style.place(6,1);
    style.add(7,Type::P);style.place(7,2);
    auto panel=style.resolve(2);
    CHECK(panel.foreground==std::optional(Color{0,0,255}));CHECK(panel.background==std::optional(Color{0,0,0}));
    CHECK(panel.frame.sides[0].color==std::optional(Color{255,255,0}));
    CHECK(panel.frame.outline.color==std::optional(dark.onSurface));
    CHECK(style.resolve(3).foreground==std::optional(Color{0,0,255}));
    CHECK(style.resolve(3).background==std::optional(Color{0,0,255}));
    CHECK(panel.generatedText[0].color==std::optional(Color{0,0,255}));
    CHECK(panel.generatedText[0].background==std::optional(Color{255,255,0}));
    CHECK(style.resolve(4).placeholderFromText);CHECK(style.resolve(5).markerColor==std::optional(Color{0,0,255}));
    using RT=ladybyte::core::RichText;using Tag=ladybyte::core::InlineTag;
    auto rich=RT::mark(Tag::Span,RT::text("Adaptive"),
      {{"style","color-scheme:light;color:light-dark(#123456,#fedcba);background-color:light-dark(#abcdef,#112233)"}});
    style.richText(7,&rich);auto runs=rich.runs(true,style.richResolver(7,{16.f,false,false},rich));
    CHECK(runs.size()==1);CHECK((runs[0].style.foreground==ladybyte::core::InlineColor{18,52,86,255}));
    CHECK((runs[0].style.background==ladybyte::core::InlineColor{171,205,239,255}));
    style.attributeFlag(6,"visible",true);style.attributeFlag(6,"modal",true);
    CHECK(style.resolve(6).backdropColor==std::optional(Color{34,34,34,128}));
    style.classes(2,"light");panel=style.resolve(2);
    CHECK(panel.foreground==std::optional(Color{255,0,0}));CHECK(panel.background==std::optional(Color{255,255,255}));
    CHECK(panel.frame.outline.currentColor);CHECK(style.resolve(4).placeholder==std::optional(Color{255,0,0}));
    style.classes(2,"auto");style.setThemeTokens(dark,light,dark);
    CHECK(style.resolve(2).foreground==std::optional(Color{0,0,255}));
    style.setThemeTokens(light,light,dark);CHECK(style.resolve(2).foreground==std::optional(Color{255,0,0}));
    style.setThemeTokens(std::nullopt);bool prefersDark=true;
    style.setPreferredDarkLookup([&]{return prefersDark;});
    CHECK(style.resolve(2).foreground==std::optional(Color{0,0,255}));
    prefersDark=false;CHECK(style.resolve(2).foreground==std::optional(Color{255,0,0}));
    CHECK(throws([&]{style.inlineStyle(2,"color:light-dark(red,1px)");}));
  }

  void cssPseudoCurrentColor() {
    using namespace ladybyte::ui;using ladybyte::graphics::Color;
    ios_detail::StyleTree style([](const std::string&) {
      return R"css(
        Panel#box {color:teal;background-color:currentcolor;--ink:tomato}
        Panel#box::before {content:"Before";background-color:inherit;color:var(--ink)}
        Panel#box::after {content:"After";background-color:CURRENT\63 olor;color:currentcolor}
        Panel#box.active::before {color:initial}
        TextInput::placeholder,Li::marker {color:CURRENT\63 olor}
        TextInput.active::placeholder,Li.active::marker {color:initial}
        Dialog {color:orchid;--scrim:#12345680;background-color:currentcolor}
        Dialog:modal::backdrop {background-color:currentcolor;color:var(--scrim)}
        Dialog.inherited::backdrop {background-color:inherit;color:tomato}
        Dialog.host::backdrop {color:currentcolor}
        Dialog.clear::backdrop {background-color:var(--missing)}
        Dialog.reset::backdrop {background-color:revert}
      )css";
    },{},{ "app://pseudo-currentcolor.css" });
    style.setForegroundLookup([](int,const ios_detail::BasicCssStyle&)->std::optional<Color>{return Color{20,30,40};});
    style.add(1,Type::Panel);style.add(2,Type::Panel);style.identity(2,"box");style.place(2,1);
    style.add(3,Type::TextInput);style.place(3,2);style.add(4,Type::Li);style.place(4,2);
    style.add(5,Type::Dialog);style.place(5,1);
    CHECK(style.resolve(2).generatedText[0].background==std::optional(Color{255,99,71}));
    CHECK(style.resolve(2).generatedText[1].background==std::optional(Color{0,128,128}));
    CHECK(style.resolve(3).placeholderFromText);CHECK(!style.resolve(4).markerColor);
    style.classes(2,"active");style.classes(3,"active");style.classes(4,"active");
    CHECK(style.resolve(2).generatedText[0].background==std::optional(Color{20,30,40}));
    CHECK(style.resolve(3).placeholder==std::optional(Color{20,30,40}));
    CHECK(style.resolve(4).markerColor==std::optional(Color{20,30,40}));
    style.attributeFlag(5,"visible",true);style.attributeFlag(5,"modal",true);
    CHECK(style.resolve(5).backdropColor==std::optional(Color{0x12,0x34,0x56,0x80}));
    style.classes(5,"inherited");CHECK(style.resolve(5).backdropColor==std::optional(Color{255,99,71}));
    style.inlineStyle(5,"background-color:gold");CHECK(style.resolve(5).backdropColor==std::optional(Color{255,215,0}));
    style.classes(5,"host");CHECK(style.resolve(5).backdropColor==std::optional(Color{218,112,214}));
    style.classes(5,"clear");CHECK(style.resolve(5).backdropColor==std::optional(Color{0,0,0,0}));
    style.classes(5,"reset");CHECK(!style.resolve(5).backdropColor);
  }

  void cssPseudoRevert() {
    using namespace ladybyte::ui;using ladybyte::graphics::Color;
    ios_detail::StyleTree style([](const std::string&) {
      return "TextInput::placeholder {color:red !important} "
        "TextInput.reset::placeholder {color:var(--missing,REVERT) !important} "
        "Li::marker {color:red} Li.reset::marker {color:revert} "
        "Dialog:modal::backdrop {background-color:red} Dialog.reset::backdrop {background-color:revert} "
        "Dialog.clear::backdrop {background-color:initial} "
        "Panel#box::before {content:'Before';padding:8px;background-color:red} "
        "Panel#box.reset::before {padding-left:revert;background-color:unset} "
        "Panel#box.hide::before {content:initial}";
    },{},{ "app://pseudo-revert.css" });
    style.add(1,Type::Panel);style.add(2,Type::TextInput);style.add(3,Type::Li);
    style.add(4,Type::Dialog);style.add(5,Type::Panel);style.identity(5,"box");
    for(int id=2;id<=5;++id)style.place(id,1);
    CHECK(style.resolve(2).placeholder==std::optional(Color{255,0,0}));
    style.classes(2,"reset");auto hint=style.resolve(2);
    CHECK(!hint.placeholder && !hint.placeholderFromText);
    CHECK(style.resolve(3).markerColor==std::optional(Color{255,0,0}));
    style.classes(3,"reset");CHECK(!style.resolve(3).markerColor);
    style.attributeFlag(4,"visible",true);style.attributeFlag(4,"modal",true);
    CHECK(style.resolve(4).backdropColor==std::optional(Color{255,0,0}));
    style.classes(4,"reset");CHECK(!style.resolve(4).backdropColor);
    style.classes(4,"clear");CHECK(style.resolve(4).backdropColor==std::optional(Color{0,0,0,0}));
    CHECK(style.resolve(5).generatedText[0].padding.left==8);
    style.classes(5,"reset");auto box=style.resolve(5).generatedText[0];
    CHECK(box.present && box.padding.left==0 && box.padding.right==8);
    CHECK(box.background==std::optional(Color{0,0,0,0}));
    style.classes(5,"hide");CHECK(!style.resolve(5).generatedText[0].present);
  }

  void cssAuthorRevert() {
    using namespace ladybyte::ui;using ladybyte::graphics::Color;
    using ladybyte::core::RichText;using ladybyte::core::InlineTag;
    ios_detail::StyleTree style([](const std::string&) {
      return "Panel {color:green;direction:ltr} "
        "Button {padding:8px;color:red;direction:rtl;width:90px} "
        "#target {padding-inline-start:var(--missing,revert);color:REVERT !important;direction:revert;width:revert} "
        "Strong {font-weight:normal}";
    },{},{ "app://revert.css" });
    style.add(1,Type::Panel);style.add(2,Type::Button);style.add(3,Type::P);
    style.place(2,1);style.place(3,1);style.identity(2,"target");
    auto result=style.resolve(2);
    CHECK(result.foreground==std::optional(Color{0,128,0}));
    CHECK(result.direction==Direction::LeftToRight);
    CHECK(!result.paddingSet[0] && result.paddingSet[2]);
    CHECK(!result.widthSet && !result.width);
    style.inlineStyle(2,"padding:initial;color:blue");
    CHECK(style.resolve(2).resolvedPadding().left==0);
    CHECK(style.resolve(2).foreground==std::optional(Color{0,128,0}));
    style.inlineStyle(2,"padding:revert;color:inherit");
    CHECK(!style.resolve(2).padding);
    auto rich=RichText::mark(InlineTag::Strong,RichText::text("Word"),{{"style","font-weight:revert"}});
    style.richText(3,&rich);
    auto runs=rich.runs(true,style.richResolver(3,{14.f,false,false},rich));
    CHECK(!runs.empty());
    CHECK(runs.front().style.boldOverride==std::optional(true));
  }

  void cssGeneratedStackBoxes() {
    ios_detail::StyleTree style([](const std::string&) {
      return "Panel:empty {border-radius:19px;} Panel::before {content:'';padding:6px;background-color:#123456;} "
        "Panel::after {content:'Footer';padding:3px;color:#005500;} Panel.hide::before,Panel.hide::after {content:none;}"
        "Panel > Button:only-child {padding:7px;}";
    },{},{"app://generated-box.css"});
    style.add(1,Type::Panel);style.add(2,Type::Button);
    auto box=style.resolve(1);
    CHECK(box.generatedText[0].present&&box.generatedText[0].text.empty());
    CHECK(box.generatedText[0].padding.left==6);
    CHECK(box.generatedText[0].background==std::optional(ladybyte::graphics::Color{0x12,0x34,0x56}));
    CHECK(box.frame.corners[0]==19);
    style.place(2,1);
    CHECK(style.resolve(2).resolvedPadding().left==7);
    CHECK(style.resolve(1).generatedText[1].text=="Footer");
    style.classes(1,"hide");CHECK(!style.resolve(1).generatedText[0].present);
    CHECK(style.resolve(2).resolvedPadding().left==7);
    CHECK(throws([&]{style.scopedInline(1,"Label::before {content:'x';padding:1px;}");}));
  }

  void cssGeneratedBoxDimensions() {
    ios_detail::StyleTree style([](const std::string&) {
      return "Panel {--w:60px;} Panel::before {content:'';width:var(--w);height:20px;padding:6px;border-radius:5px;} "
        "Panel::after {content:'Footer';width:90px;min-width:40px;max-width:70px;} "
        "Panel.auto {--w:invalid;} Panel.auto::before {height:auto;} "
        "Panel.percent {direction:rtl;--w:50%} "
        "Panel.percent::before {content:'';width:var(--w);height:25%;padding:5%;padding-inline-start:10%;border-radius:50%} "
        "Panel.percent::after {content:'';inline-size:90%;max-inline-size:70%;min-block-size:20%;border-start-start-radius:20% 5px}";
    },{},{"app://generated-size.css"});
    style.add(1,Type::Panel);
    auto box=style.resolve(1);
    CHECK(box.generatedText[0].limits.min.width==60&&box.generatedText[0].limits.max.width==60);
    CHECK(box.generatedText[0].limits.min.height==20&&box.generatedText[0].limits.max.height==20);
    CHECK(box.generatedText[0].radius==5);
    CHECK(box.generatedText[1].limits.min.width==70);
    style.classes(1,"auto");box=style.resolve(1);
    CHECK(box.generatedText[0].limits.max.width==unbounded);
    CHECK(box.generatedText[0].limits.max.height==unbounded);
    CHECK(box.generatedText[0].padding.top==6);
    CHECK(throws([&]{style.scopedInline(1,"Panel::before {content:'x';border-radius:2px 4px /;}");}));
    style.classes(1,"percent");
    box=style.resolve(1);
    const auto& before=box.generatedText[0];const auto& after=box.generatedText[1];
    CHECK(before.resolvedLimits({200,160}).min==(Size{100,40}));
    CHECK(before.resolvedPadding({200,160})==(Insets{10,10,20,10}));
    CHECK(before.resolvedLimits({400,240}).min==(Size{200,60}));
    CHECK(before.resolvedPadding({})==Insets{});
    CHECK(before.resolvedLimits({}).max==(Size{unbounded,unbounded}));
    CHECK(after.resolvedLimits({200,160}).min==(Size{140,32}));
    CHECK(before.cornerShape.has_value()&&after.cornerShape.has_value());
    CHECK(detail::resolveCornerRadii(*before.cornerShape,{100,40})[0]==(detail::CornerRadius{50,20}));
    CHECK(detail::resolveCornerRadii(*after.cornerShape,{140,32})[1]==(detail::CornerRadius{28,5}));
  }

  void cssUnknownProgress() {
    ios_detail::StyleTree style([](const std::string&) {
      return "ProgressBar:indeterminate {padding:19px;} "
        "Panel:has(> ProgressBar:indeterminate) {border-radius:23px;} Meter:indeterminate {padding:99px;}";
    },{},{"app://unknown.css"});
    style.add(1,Type::Panel);style.add(2,Type::ProgressBar);style.add(3,Type::Meter);
    style.place(2,1);style.place(3,1);
    CHECK(style.resolve(2).resolvedPadding().left!=19);
    CHECK(style.attributeFlag(2,"indeterminate",true));
    CHECK(style.resolve(2).resolvedPadding().left==19);
    CHECK(style.resolve(1).frame.corners[0]==23);
    CHECK(style.resolve(3).resolvedPadding().left!=99);
    style.attributeFlag(2,"indeterminate",false);
    CHECK(style.resolve(2).resolvedPadding().left!=19);
    CHECK(style.resolve(1).frame.corners[0]!=23);
  }

  void cssAuthoredInlinePointer() {
    using namespace ladybyte::ui;
    using ladybyte::core::RichText;using ladybyte::core::InlineTag;
    using portable_detail::inlineUtf16Owners;
    // Two equal-style spans may occupy a single glyph run. UTF-16 indices
    // must still identify the authored node, including a surrogate pair,
    // combining mark, Hebrew scalar and the generated bidi isolate controls.
    auto rich=RichText::join("L",RichText::mark(InlineTag::Span,RichText::join(
      RichText::mark(InlineTag::Strong,RichText::text("😀é")),
      RichText::mark(InlineTag::Bdi,RichText::mark(InlineTag::Em,RichText::text("א")),{{"dir","rtl"}}))),"Z");
    std::string shaped;
    for(const auto& run:rich.runs(true))shaped+=run.text;
    auto owners=inlineUtf16Owners(shaped,rich.inlineRanges());
    const std::vector<std::size_t> expected{0,2,2,2,2,3,4,3,0};
    CHECK(owners==expected);
    auto decoratedOwners=inlineUtf16Owners("🦉 "+shaped+" ✓",rich.inlineRanges(),5);
    std::vector<std::size_t> decoratedExpected{0,0,0};
    decoratedExpected.insert(decoratedExpected.end(),expected.begin(),expected.end());
    decoratedExpected.insert(decoratedExpected.end(),{0,0});
    CHECK(decoratedOwners==decoratedExpected);
    CHECK(inlineUtf16Owners("🦉 "+shaped,rich.inlineRanges(),1).empty());
    const auto adjacent=RichText::join(RichText::mark(InlineTag::Span,RichText::text("a")),
      RichText::mark(InlineTag::Span,RichText::text("b")));
    CHECK(adjacent.runs(true).size()==1);
    const std::vector<std::size_t> adjacentOwners{1,2};
    CHECK(inlineUtf16Owners("ab",adjacent.inlineRanges())==adjacentOwners);
    CHECK(inlineUtf16Owners("😀",{{1,1,4}}).empty()); // reject a split scalar
    auto ruby=RichText::mark(InlineTag::Ruby,RichText::join(
      RichText::mark(InlineTag::Strong,RichText::text("漢")),
      RichText::mark(InlineTag::Rt,RichText::mark(InlineTag::Em,RichText::text("かん"))),
      RichText::mark(InlineTag::Span,RichText::text("😀")),
      RichText::mark(InlineTag::Rt,RichText::text("reading"))));
    auto rubyRanges=ruby.inlineBaseRanges();
    const std::vector<std::size_t> rubyOwners{2,5,5};
    CHECK(inlineUtf16Owners("🦉 漢😀 ✓",rubyRanges,5)==(std::vector<std::size_t>{0,0,0,2,5,5,0,0}));
    CHECK(inlineUtf16Owners("漢😀",rubyRanges)==rubyOwners); // glyphs in the base, never the reading


    ios_detail::StyleTree style([](const std::string&) {
      return "Strong:hover {color:#116655;} Strong:active {color:#992233;}"
             "P:has(Strong:hover) {border-radius:19px;}"
             "P:has(Strong:active) {padding:17px;} P:has(Em:hover) {border-radius:23px;}";
    },{},{"app://inline.css"});
    style.add(1,Type::Panel);style.add(2,Type::P);style.place(2,1);
    style.richText(2,&rich);
    using ladybyte::core::InlineColor;
    auto strongColor=[&] {
      auto runs=rich.runs(true,style.richResolver(2,{14.f,false,false},rich));
      auto it=std::ranges::find_if(runs,[](const auto& run){return run.style.bold;});
      CHECK(it!=runs.end());return it->style.foreground;
    };
    auto base=strongColor();
    CHECK(style.pointerState(2,0,0,0,2));
    CHECK(strongColor()==(InlineColor{0x11,0x66,0x55,255}));
    CHECK(style.resolve(2).frame.corners[0]==19);
    CHECK(style.pointerState(2,2,0,0,4,2));
    CHECK(strongColor()==(InlineColor{0x99,0x22,0x33,255}));
    CHECK(style.resolve(2).resolvedPadding().left==17);
    CHECK(style.resolve(2).frame.corners[0]==23);
    CHECK(style.pointerState(2,0,0,0,4));
    CHECK(strongColor()==base);
    CHECK(!style.pointerState(2,0,0,0,4));
    style.attributeFlag(1,"visible",false);
    CHECK(strongColor()==base);
    style.attributeFlag(1,"visible",true);
    CHECK(style.pointerState(2,2,0,0,2,2));
    CHECK(style.richText(2,&adjacent));
    CHECK(style.resolve(2).resolvedPadding().left!=17);
    CHECK(style.resolve(2).frame.corners[0]!=19);
    CHECK(!style.pointerState(2,2,0,0,99,99)); // nonexistent ordinal
    CHECK(style.pointerState(0,0));
    CHECK(style.pointerState(2,2,0,0,1,1));
    style.remove(2);
    CHECK(!style.pointerState(0,0));
    style.add(3,Type::P);style.place(3,1);style.richText(3,&ruby);
    CHECK(style.pointerState(3,0,0,0,2));
    CHECK(style.resolve(3).frame.corners[0]==19);
    CHECK(style.pointerState(3,0,0,0,4)); // annotation child has no Apple glyph index
    CHECK(style.resolve(3).frame.corners[0]!=19);

  }

  void cssHyperlinkSelectors() {
    using namespace ladybyte::ui;
    using ladybyte::core::RichText;using ladybyte::core::InlineTag;
    ios_detail::StyleTree style([](const std::string&) {
      return "a:any-link {color:#123456;} a:link {color:#234567;} a:visited {color:red;}"
             "Panel:has(> P a:any-link) {border-radius:11px;} P:has(span:hover) {border-radius:13px;}"
             "P:has(a:active) {border-radius:17px;} a:hover {color:#345678;} a:active {color:#456789;}"
             "P:focus {padding:21px;} P:focus-within {padding:23px;}"
             "P:has(span:focus-within) {border-radius:25px;}"
             "a:focus {color:#abcdef;} a:focus-visible {color:#fedcba;}";
    },{},{ "app://links.css" });
    style.add(1,Type::Panel);style.add(2,Type::P);style.place(2,1);
    auto link=[](const char* text,const char* href) {
      return RichText::mark(InlineTag::A,RichText::text(text),{{"href",href}});
    };
    auto rich=RichText::join("plain ",RichText::mark(InlineTag::Span,link("one","/one"))," ",link("two","#two"));
    style.richText(2,&rich);
    CHECK(style.resolve(1).frame.corners[0]==11);
    auto color=[&](std::size_t linkIndex) {
      auto runs=rich.runs(true,style.richResolver(2,{14.f,false,false},rich));
      auto found=std::ranges::find_if(runs,[&](const auto& run){return run.style.link==linkIndex;});
      CHECK(found!=runs.end());
      return found->style.foreground;
    };
    using ladybyte::core::InlineColor;
    CHECK(color(1)==(InlineColor{0x23,0x45,0x67,255}));CHECK(color(2)==color(1));
    auto logical=detail::retainedSelectorLookup(
      [](detail::SelectorKey key){return *static_cast<const detail::SelectorNode*>(key);},
      [&](detail::SelectorKey){return &rich;},
      [](detail::SelectorKey){return detail::InlineInteractionState{.hoveredInline=1};});
    detail::SelectorNode host{.type=Type::P};
    auto root=logical(&host);
    CHECK(root.children.size()==2);
    CHECK(logical(root.children[0]).state.cssHovered);
    CHECK(!logical(logical(root.children[0]).children[0]).state.cssHovered);
    CHECK(style.pointerState(2,0,1));
    CHECK(style.resolve(2).frame.corners[0]==13);
    CHECK(color(1)==(InlineColor{0x34,0x56,0x78,255}));CHECK(color(2)==(InlineColor{0x23,0x45,0x67,255}));
    CHECK(style.pointerState(2,2,2,1));
    CHECK(style.resolve(2).frame.corners[0]==17);
    CHECK(color(1)==(InlineColor{0x45,0x67,0x89,255}));CHECK(color(2)==(InlineColor{0x34,0x56,0x78,255}));
    CHECK(style.pointerState(0,0));
    CHECK(style.focus(2,true,1));
    CHECK(style.resolve(2).resolvedPadding().left==23);
    CHECK(style.resolve(2).frame.corners[0]==25);
    CHECK(color(1)==(InlineColor{0xfe,0xdc,0xba,255}));
    CHECK(color(2)==(InlineColor{0x23,0x45,0x67,255}));
    CHECK(style.focus(2,true,2)); // same host, new anchor
    CHECK(style.resolve(2).frame.corners[0]!=25);
    CHECK(color(2)==(InlineColor{0xfe,0xdc,0xba,255}));
    CHECK(style.focus(2,false,2));
    CHECK(color(2)==(InlineColor{0xab,0xcd,0xef,255}));
    CHECK(!style.focus(2,false,3));
    style.attributeFlag(2,"enabled",false);
    CHECK(color(2)==(InlineColor{0x23,0x45,0x67,255}));
    style.attributeFlag(2,"enabled",true);
    auto replacement=link("new","/new");
    style.richText(2,&replacement);rich=replacement;
    CHECK(style.resolve(2).frame.corners[0]!=17);
    CHECK(color(1)==(InlineColor{0x23,0x45,0x67,255}));
    style.richText(2,nullptr);CHECK(style.resolve(1).frame.corners[0]!=11);
    detail::SelectorNode malformed{.inlineTag=InlineTag::A};
    auto lookup=[](detail::SelectorKey key){return *static_cast<const detail::SelectorNode*>(key);};
    CHECK(!detail::parseSelector(":any-link").matchingTreeRank(&malformed,lookup));
    malformed.attributes={{"href","javascript:unsafe"}};
    CHECK(!detail::parseSelector(":any-link").matchingTreeRank(&malformed,lookup));
    malformed.attributes={{"href","#safe"}};
    CHECK(detail::parseSelector(":link").matchingTreeRank(&malformed,lookup)==detail::Specificity({0,1,0}));
    CHECK(!detail::parseSelector(":visited").matchingTreeRank(&malformed,lookup));
  }

  void cssNativePointerSelectors() {
    using namespace ladybyte::ui;
    ios_detail::StyleTree style([](const std::string&) {
      return "Label:hover {padding:7px;} Label:active {border-radius:11px;}"
             "Panel:has(> Label:hover) {padding:19px;} Label:active + Button {padding:17px;}"
             "Panel:active {border-radius:23px;}";
    },{},{ "app://pointer.css" });
    style.add(1,Type::Panel);style.add(2,Type::Label);style.add(3,Type::Button);
    style.add(4,Type::Panel);style.place(2,1);style.place(3,1);style.place(4,1);
    CHECK(style.requiresPointerRefresh()&&style.requiresSiblingRefresh()&&style.requiresFunctionalRefresh());
    CHECK(style.pointerState(2,2));
    CHECK(style.resolve(2).resolvedPadding().left==7);
    CHECK(style.resolve(2).frame.corners[0]==11);
    CHECK(style.resolve(1).resolvedPadding().left==19);
    CHECK(style.resolve(1).frame.corners[0]==23);
    CHECK(style.resolve(3).resolvedPadding().left==17);
    CHECK(style.pointerState(3,2));
    CHECK(style.resolve(2).resolvedPadding().left!=7);
    CHECK(style.resolve(2).frame.corners[0]==11);
    style.place(2,4);
    CHECK(style.resolve(4).frame.corners[0]==23);
    CHECK(style.resolve(3).resolvedPadding().left!=17);
    style.attributeFlag(4,"visible",false);
    CHECK(style.resolve(2).frame.corners[0]!=11);
    style.attributeFlag(4,"visible",true);
    style.remove(4);
    CHECK(style.resolve(2).frame.corners[0]!=11);
    CHECK(!style.pointerState(99,0));
    CHECK(style.pointerState(0,0));
    // A native presentation top layer stops inclusive designation; closing
    // or deleting it must not leak pointer state into the underlying tree.
    style.add(5,Type::Popup);style.add(6,Type::Panel);style.add(7,Type::Label);
    style.place(5,1);style.place(6,5);style.place(7,6);
    style.attributeFlag(5,"visible",true);
    CHECK(style.pointerState(7,7));
    CHECK(style.resolve(7).frame.corners[0]==11);
    CHECK(style.resolve(6).frame.corners[0]==23);
    CHECK(style.resolve(1).frame.corners[0]!=23);
    style.attributeFlag(5,"visible",false);
    CHECK(style.resolve(7).frame.corners[0]!=11);
    style.remove(5);
    CHECK(style.resolve(7).frame.corners[0]!=11);
    style.reset();style.add(9,Type::Label);
    CHECK(style.resolve(9).frame.corners[0]!=11);
  }

  void cssNativeFocusSelectors() {
    using namespace ladybyte::ui;
    ios_detail::StyleTree style([](const std::string&) {
      return "SpinBox:focus {padding:7px;} SpinBox:focus-visible {border-radius:11px;}"
             "Panel:focus-within {padding:19px;} SpinBox:focus + Label {padding:17px;}"
             "Panel:has(> SpinBox:focus-visible) {border-radius:23px;}"
             "Button:focus {padding:13px;}";
    },{},{"app://focus.css"});
    style.add(1,Type::Panel);style.add(2,Type::Panel);style.add(3,Type::SpinBox);
    style.add(4,Type::Label);style.add(5,Type::Button);style.add(6,Type::Panel);
    style.place(2,1);style.place(3,2);style.place(4,2);style.place(5,1);style.place(6,1);
    CHECK(style.requiresFocusRefresh()&&style.requiresSiblingRefresh()&&style.requiresFunctionalRefresh());
    CHECK(style.resolve(3).resolvedPadding().left!=7);
    CHECK(style.focus(3,false));
    CHECK(style.resolve(3).resolvedPadding().left==7);
    CHECK(style.resolve(3).frame.corners[0]!=11);
    CHECK(style.resolve(2).resolvedPadding().left==19);
    CHECK(style.resolve(1).resolvedPadding().left==19);
    CHECK(style.resolve(4).resolvedPadding().left==17);
    CHECK(!style.focus(3,false));
    CHECK(style.focus(3,true));
    CHECK(style.resolve(3).frame.corners[0]==11);
    CHECK(style.resolve(2).frame.corners[0]==23);
    style.place(3,6);
    CHECK(style.resolve(6).resolvedPadding().left==19);
    CHECK(style.resolve(2).resolvedPadding().left!=19);
    CHECK(style.resolve(4).resolvedPadding().left!=17);
    style.attributeFlag(6,"enabled",false);
    CHECK(style.resolve(3).resolvedPadding().left!=7);
    CHECK(style.resolve(1).resolvedPadding().left!=19);
    style.attributeFlag(6,"enabled",true);
    style.attributeFlag(6,"visible",false);
    CHECK(style.resolve(3).resolvedPadding().left!=7);
    style.attributeFlag(6,"visible",true);
    CHECK(style.focus(5,true));
    CHECK(style.resolve(5).resolvedPadding().left==13);
    CHECK(style.resolve(3).resolvedPadding().left!=7);
    style.remove(5);
    CHECK(style.resolve(1).resolvedPadding().left!=19);
    CHECK(!style.focus(999,true));
    style.focus(3,true);
    style.remove(6); // detach the focused subtree
    CHECK(style.resolve(3).resolvedPadding().left!=7);
    style.reset();
    style.add(10,Type::SpinBox);
    CHECK(style.resolve(10).resolvedPadding().left!=7);
  }

  void cssRangeSelectors() {
    using namespace ladybyte::ui;
    const Range range{-10,10,.5};
    using detail::classifyRange;
    using detail::parseSpinDecimal;
    CHECK(classifyRange(range,parseSpinDecimal("10"))==RangeConstraintState::InRange);
    CHECK(classifyRange(range,parseSpinDecimal("-10"))==RangeConstraintState::InRange);
    CHECK(classifyRange(range,parseSpinDecimal("2.25"))==RangeConstraintState::InRange);
    CHECK(classifyRange(range,parseSpinDecimal("10.0001"))==RangeConstraintState::OutOfRange);
    CHECK(classifyRange(range,parseSpinDecimal("-19"))==RangeConstraintState::OutOfRange);
    CHECK(classifyRange(range,parseSpinDecimal("-."))==RangeConstraintState::None);
    CHECK(classifyRange(range,parseSpinDecimal(std::string(400,'9')))==RangeConstraintState::None);
    ios_detail::StyleTree style([](const std::string&) {
      return "SpinBox:in-range {padding:7px;} SpinBox:out-of-range {padding:9px;}"
             "SpinBox:out-of-range + Label {padding:17px;} Panel:has(> SpinBox:out-of-range) {padding:19px;}"
             "Slider:in-range {border-radius:11px;} ProgressBar:in-range, Meter:in-range {border-radius:99px;}";
    },{},{"app://range.css"});
    style.add(1,Type::Panel);style.add(2,Type::SpinBox);style.add(3,Type::Label);
    style.add(4,Type::Slider);style.add(5,Type::ProgressBar);style.add(6,Type::Meter);
    for(int id=2;id<=6;++id)style.place(id,1);
    CHECK(style.resolve(2).resolvedPadding().left==7);
    CHECK(style.resolve(4).frame.corners[0]==11);
    CHECK(style.resolve(5).frame.corners[0]!=99);
    CHECK(style.resolve(6).frame.corners[0]!=99);
    CHECK(style.rangeState(2,RangeConstraintState::OutOfRange));
    CHECK(style.resolve(2).resolvedPadding().left==9);
    CHECK(style.resolve(3).resolvedPadding().left==17);
    CHECK(style.resolve(1).resolvedPadding().left==19);
    CHECK(!style.rangeState(2,RangeConstraintState::OutOfRange));
    style.attributeFlag(1,"enabled",false);
    CHECK(style.resolve(2).resolvedPadding().left!=9);
    CHECK(style.resolve(4).frame.corners[0]!=11);
    style.attributeFlag(1,"enabled",true);
    CHECK(style.resolve(2).resolvedPadding().left==9);
    style.rangeState(2,RangeConstraintState::None);
    CHECK(style.resolve(2).resolvedPadding().left!=7);
    CHECK(style.resolve(2).resolvedPadding().left!=9);
    style.rangeState(2,RangeConstraintState::InRange);
    CHECK(style.resolve(2).resolvedPadding().left==7);
    CHECK(style.resolve(3).resolvedPadding().left!=17);
  }

  void cssEditorSelectors() {
    using namespace ladybyte::ui;
    ios_detail::StyleTree style([](const std::string&) {
      return "TextInput:required {padding:7px;} TextInput:optional {padding:9px;}"
             "TextInput:read-write {border-radius:11px;} TextInput:read-only {border-radius:13px;}"
             "TextInput[readonly] {margin:19px;} TextInput:placeholder-shown + TextArea {padding:23px;}"
             "Panel:has(> TextInput:required) {padding:17px;}"
             "SpinBox:read-write {padding:15px;} Label:read-only {padding:27px;} Label:optional {padding:99px;}";
    },{},{"app://editor-state.css"});
    style.add(1,Type::Panel);style.add(2,Type::TextInput);style.add(3,Type::TextArea);
    style.add(4,Type::SpinBox);style.add(5,Type::Label);
    for(int id=2;id<=5;++id)style.place(id,1,id-2);
    CHECK(style.requiresControlStateRefresh());
    CHECK(style.resolve(2).resolvedPadding().left==9);
    CHECK(style.resolve(2).frame.corners[0]==11);
    CHECK(style.resolve(4).resolvedPadding().left==15);
    CHECK(style.resolve(5).resolvedPadding().left==27);
    CHECK(style.editorState(2,"placeholder","Username",0));
    CHECK(style.resolve(3).resolvedPadding().left==23);
    CHECK(style.editorState(2,"displayedEmpty","",0));
    CHECK(style.resolve(3).resolvedPadding().left!=23);
    CHECK(style.editorState(2,"displayedEmpty","",1));
    CHECK(style.resolve(3).resolvedPadding().left==23);
    CHECK(style.editorState(2,"required","",1));
    CHECK(style.resolve(2).resolvedPadding().left==7);
    CHECK(style.resolve(1).resolvedPadding().left==17);
    CHECK(style.editorState(2,"displayedEmpty","",0));
    CHECK(style.resolve(3).resolvedPadding().left!=23);
    CHECK(style.editorState(2,"readOnly","",1));
    CHECK(style.resolve(2).frame.corners[0]==13);
    CHECK(style.resolve(2).resolvedMargin().left==19);
    CHECK(style.editorState(2,"readOnly","",0));
    style.attributeFlag(1,"enabled",false);
    CHECK(style.resolve(2).frame.corners[0]==13);
    CHECK(style.resolve(2).resolvedPadding().left==7);
    CHECK(style.resolve(4).resolvedPadding().left!=15);
    CHECK(style.resolve(2).resolvedMargin().left!=19);
    style.attributeFlag(1,"enabled",true);
    CHECK(style.resolve(2).frame.corners[0]==11);
    CHECK(style.editorState(2,"displayedEmpty","",1));
    CHECK(style.resolve(3).resolvedPadding().left==23);
    CHECK(style.editorState(2,"placeholder","",0));
    CHECK(style.resolve(3).resolvedPadding().left!=23);
    CHECK(style.editorState(2,"required","",0));
    CHECK(style.resolve(1).resolvedPadding().left!=17);
  }

  void cssDirectionSelectors() {
    using namespace ladybyte::ui;
    ios_detail::StyleTree style([](const std::string&) {
      return "Label:dir(future) {padding:99px;} Label:dir(rtl) {padding:7px;direction:ltr;}"
             "TextInput:dir(rtl) {padding:11px;}"
             "TextInput[dir=rtl] {border-radius:19px;}"
             "Panel:has(> TextInput:dir(rtl)) {padding:23px;}";
    },{},{ "app://direction.css"});
    style.add(1,Type::Panel);style.add(2,Type::Label);style.add(3,Type::TextInput);
    style.place(2,1,0);style.place(3,1,1);
    CHECK(style.requiresDirectionRefresh());
    CHECK(style.resolve(2).resolvedPadding().left!=99);
    CHECK(style.directionText(2,"فارسی"));
    CHECK(style.resolve(2).resolvedPadding().left==7);
    CHECK(style.resolve(2).direction==Direction::LeftToRight);
    CHECK(style.directionText(3,"123 שלום"));
    CHECK(style.resolve(3).resolvedPadding().left==11);
    CHECK(style.resolve(1).resolvedPadding().left==23);
    CHECK(style.resolve(3).frame.corners[0]!=19);
    CHECK(style.directionText(3,"English"));
    CHECK(style.resolve(3).resolvedPadding().left!=11);
    CHECK(style.resolve(1).resolvedPadding().left!=23);
    style.direction(0,Direction::RightToLeft);
    CHECK(style.resolve(3).resolvedPadding().left!=11);
    style.directionText(3,"123");CHECK(style.resolve(3).resolvedPadding().left==11);
    style.direction(1,Direction::LeftToRight);
    CHECK(style.resolve(2).resolvedPadding().left!=7);
    style.direction(3,Direction::RightToLeft);CHECK(style.resolve(3).frame.corners[0]==19);
    style.direction(3,std::nullopt);style.direction(1,std::nullopt);style.direction(0,Direction::LeftToRight);
    style.directionText(3,"שלום");CHECK(style.resolve(3).resolvedPadding().left==11);
    CHECK(style.directionPassword(3,true));CHECK(style.resolve(3).resolvedPadding().left!=11);
    CHECK(style.directionPassword(3,false));CHECK(style.resolve(3).resolvedPadding().left==11);
    using namespace ladybyte;
    style.add(4,Type::P);style.place(4,1,2);
    style.boundary(1,true);
    style.scopedInline(1,"P:dir(ltr) {padding:17px;} bdi:dir(rtl) {color:#123456;} span:dir(ltr) {color:#654321;}");
    auto rich=core::RichText::join(core::RichText::mark(core::InlineTag::Bdi,core::RichText::text("שלום")),
      core::RichText::mark(core::InlineTag::Span,core::RichText::text("English")));
    style.richText(4,&rich);
    CHECK(style.resolve(4).resolvedPadding().left==17);
    auto runs=rich.runs(true,style.richResolver(4,{14.f,false,false},rich));
    CHECK(std::ranges::any_of(runs,[](const auto& run){return run.style.foreground==core::InlineColor{0x12,0x34,0x56,255};}));
    CHECK(std::ranges::any_of(runs,[](const auto& run){return run.style.foreground==core::InlineColor{0x65,0x43,0x21,255};}));

  }

  void cssLanguageSelectors() {
    using namespace ladybyte::ui;
    ios_detail::StyleTree style([](const std::string&) {
      return std::string(R"(Button:lang(de-DE, "fr-*") {padding:7px;}
        Button:lang("*-Latn") {border-radius:11px;}
        Button[lang="DE-de"] {margin:9px;}
        Button:lang("") {padding:17px;}
        Panel:has(> Button:lang(ar)) {padding:19px;})");
    },{},{"app://language.css"});
    style.add(1,Type::Panel);style.add(2,Type::Button);style.place(2,1,0);
    CHECK(style.language(0,"de-Latn-DE"));
    CHECK(style.resolve(2).resolvedPadding().left==7);
    CHECK(style.resolve(2).frame.corners[0]==11);
    CHECK(style.language(2,"de-DE"));
    CHECK(style.resolve(2).margin&&style.resolve(2).margin->left==9);
    CHECK(style.language(2,""));
    CHECK(style.resolve(2).resolvedPadding().left==17);
    CHECK(style.language(2,std::nullopt));
    CHECK(style.resolve(2).resolvedPadding().left==7);
    CHECK(style.language(1,"ar-EG"));
    CHECK(style.resolve(1).resolvedPadding().left==19);
    CHECK(style.language(1,std::nullopt));
    CHECK(style.resolve(1).resolvedPadding().left!=19);
    CHECK(style.language(0,"fr-CA"));
    CHECK(style.resolve(2).resolvedPadding().left==7);
    CHECK(style.language(0,"ja-JP"));
    CHECK(style.resolve(2).resolvedPadding().left!=7);
  }

  void cssAttributeSelectors() {
    using namespace ladybyte;
    using namespace detail;
    SelectorNode node{.type=Type::Button,.id="save",.classes={"hot"},.attributes={{"id","save"},{"class","hot active"},{"data-label","Hello World"},{"data-state","en-US"},{"data-empty",""},{"data-utf8","Café"},{"dir","rtl"}}};
    SelectorLookup lookup=[](SelectorKey key){return *static_cast<const SelectorNode*>(key);};
    auto match=[&](std::string_view selector){return parseSelector(selector).matchingTreeRank(&node,lookup);};
    for(auto selector: {"Button[id]","Button[class~=hot]","[data-label^=Hello]","[data-label$=World]","[data-label*=lo]","[data-label=\"hello world\" i]","[data-state|=en]","[DATA-EMPTY='']","[data-utf8='Caf\\e9']","[data-label='Hello\\20 World']","[dir=RTL]","[data-state='EN-us' i]","Button.hot[id=save][data-empty]"})CHECK(match(selector));
    for(auto selector: {"[disabled]","[data-empty^='']","[data-empty$='']","[data-empty*='']","[class~='hot active']","[class~='']","[data-label='hello world' s]","[dir=RTL s]","[data-utf8='CAFÉ' i]","[data-state|=e]","[data-label*=world]"})CHECK(!match(selector));
    for(auto selector: {"Button[]","[id==save]","[id!=\"x\"]","[id=1]","[id=\"x\" z]","[id i]","[svg|id]","[x^ =a]","[x='unterminated]"}) {bool rejected=false;try{(void)parseSelector(selector);}catch(const std::invalid_argument&){rejected=true;}CHECK(rejected);}
    CHECK(match("Button.hot[id=save][data-empty],#missing")==Specificity({0,3,1}));

    ios_detail::StyleTree style([](const std::string&) {
      return "Panel[data-state=ready i] > Button[data-kind=Demo s] {color:red;}"
             "Button[name=save] {padding:8px;}"
             "Button[disabled] + Label {background:blue;}"
             "Button[dir=RTL] {border-radius:9px;}"
             "CheckBox[checked] {color:red;}"
             "Button[hidden] + Label {padding:17px;}"
             "Details[open] {padding:19px;}"
             "p a[href^='https:'] {color:#123456;}";
    },{},{"app://attributes.css"});
    style.add(1,Type::Panel);style.add(2,Type::Button);style.place(2,1,0);
    style.add(3,Type::Label);style.place(3,1,1);
    style.add(4,Type::CheckBox);style.place(4,1,2);
    style.dataAttributes(1,{{"data-state","READY"}});
    style.dataAttributes(2,{{"data-kind","Demo"}});
    CHECK(style.resolve(2).foreground==(Color{255,0,0}));
    style.dataAttributes(2,{{"data-kind","demo"}});CHECK(!style.resolve(2).foreground);
    style.dataAttributes(2,{{"data-kind","Demo"}});CHECK(style.resolve(2).foreground==(Color{255,0,0}));
    style.dataAttributes(1,{});CHECK(!style.resolve(2).foreground);
    style.formName(2,"save");CHECK(style.resolve(2).resolvedPadding().left==8);
    style.formName(2,"");CHECK(style.resolve(2).resolvedPadding().left!=8);
    style.attributeFlag(2,"enabled",false);CHECK(style.resolve(3).background==(Color{0,0,255}));
    style.attributeFlag(2,"enabled",true);CHECK(!style.resolve(3).background);
    style.direction(2,Direction::RightToLeft);CHECK(style.resolve(2).frame.corners[0]==9);
    style.direction(2,std::nullopt);CHECK(style.resolve(2).frame.corners[0]!=9);
    style.attributeFlag(4,"checked",true);CHECK(style.resolve(4).foreground==(Color{255,0,0}));
    style.attributeFlag(4,"checked",false);CHECK(!style.resolve(4).foreground);
    style.attributeFlag(2,"visible",false);CHECK(style.resolve(3).resolvedPadding().left==17);
    style.attributeFlag(2,"visible",true);CHECK(style.resolve(3).resolvedPadding().left!=17);
    style.add(5,Type::Details);style.place(5,1,3);
    style.attributeFlag(5,"open",true);CHECK(style.resolve(5).resolvedPadding().left==19);
    style.attributeFlag(5,"open",false);CHECK(style.resolve(5).resolvedPadding().left!=19);
    style.add(6,Type::P);style.place(6,1,4);
    auto rich=core::RichText::mark(core::InlineTag::A,core::RichText::text("Read"),{{"href","https://example.com"}});
    auto runs=rich.runs(true,style.richResolver(6,{14.f,false,false},rich));
    CHECK(runs.back().style.foreground==(core::InlineColor{0x12,0x34,0x56,255}));
  }

  void cssControlStateSelectors() {
    using namespace ladybyte;
    using namespace detail;
    CHECK(parseSelector("Button:enabled").matchingRank(Type::Button,"",{},false)==Specificity({0,1,1}));
    CHECK(!parseSelector(":enabled").matches(Type::Panel,"",{},false));
    CHECK(!parseSelector(":disabled").matches(Type::Label,"",{},false,{.disabled=true}));
    CHECK(!parseSelector(":checked").matches(Type::Button,"",{},false,{.checked=true}));
    CHECK(parseSelector(":checked").matches(Type::Switch,"",{},false,{.checked=true}));
    CHECK(parseSelector(":has(> :not(:enabled))").hasControlStatePseudo());
    CHECK(parseSelector(":nth-child(2 of :checked)").hasControlStatePseudo());
    CHECK(!parseSelector(":scope:focus-within").hasControlStatePseudo());
    CHECK(parseSelector(":is(:focus,.cold)").hasFocusStatePseudo());
    CHECK(throws([&]{parseSelector("Button:checked(1)");}));

    std::vector<std::string> warnings;
    ios_detail::StyleTree style([](const std::string&) {
      return "Button:enabled {padding:7px;} Button:disabled {padding:12px;}"
             "Button[disabled] {border-radius:11px;} Label:enabled {padding:99px;}"
             "Panel:disabled {padding:97px;} CheckBox:checked + Label {padding:15px;}"
             "Panel:has(> CheckBox:checked) {padding:18px;}"
             "Switch:checked {color:red;} RadioButton:checked {color:blue;}";
    },[&](const std::string& message){warnings.push_back(message);},{"app://states.css"});
    style.add(1,Type::Panel);style.add(2,Type::Panel);style.place(2,1,0);
    style.add(3,Type::Button);style.place(3,2,0);
    style.add(4,Type::CheckBox);style.place(4,2,1);
    style.add(5,Type::Label);style.place(5,2,2);
    style.add(6,Type::Switch);style.place(6,2,3);
    style.add(7,Type::RadioButton);style.place(7,2,4);
    CHECK(warnings.empty());CHECK(style.requiresControlStateRefresh());
    CHECK(style.resolve(3).resolvedPadding().left==7);
    CHECK(style.resolve(5).resolvedPadding().left!=99);
    style.boundary(2,true);
    style.scopedInline(2,"Button:not(:enabled) {margin:9px;}");
    style.attributeFlag(1,"enabled",false);
    CHECK(style.resolve(3).resolvedPadding().left==12);
    CHECK(style.resolve(3).frame.corners[0]!=11);
    CHECK(style.resolve(3).resolvedMargin().left==9);
    CHECK(style.resolve(2).resolvedPadding().left!=97);
    style.attributeFlag(3,"enabled",false);CHECK(style.resolve(3).frame.corners[0]==11);
    style.attributeFlag(1,"enabled",true);CHECK(style.resolve(3).resolvedPadding().left==12);
    style.attributeFlag(3,"enabled",true);CHECK(style.resolve(3).resolvedPadding().left==7);
    style.attributeFlag(4,"checked",true);
    CHECK(style.resolve(5).resolvedPadding().left==15);
    CHECK(style.resolve(2).resolvedPadding().left==18);
    style.attributeFlag(4,"checked",false);
    CHECK(style.resolve(5).resolvedPadding().left!=15);
    CHECK(style.resolve(2).resolvedPadding().left!=18);
    style.attributeFlag(6,"checked",true);CHECK(style.resolve(6).foreground==(Color{255,0,0}));
    style.attributeFlag(7,"checked",true);CHECK(style.resolve(7).foreground==(Color{0,0,255}));
    style.scopedInline(2,"Button:focus {color:green;}");
    CHECK(warnings.empty());
    CHECK(style.requiresFocusRefresh());
  }

  void cssFunctionalSelectors() {
    using namespace ladybyte;
    using namespace detail;
    SelectorNode panel{.type=Type::Panel,.classes={"group"},.root=true};
    SelectorNode a{.type=Type::Button,.id="save",.classes={"hot"},.parent=&panel};
    SelectorNode b{.type=Type::Label,.classes={"hot"},.parent=&panel,.previousSibling=&a};
    SelectorNode c{.type=Type::Button,.classes={"hot"},.parent=&panel,.previousSibling=&b};
    panel.children={&a,&b,&c};
    SelectorLookup lookup=[](SelectorKey key){return *static_cast<const SelectorNode*>(key);};
    auto match=[&](std::string_view selector,const SelectorNode& node){return parseSelector(selector).matchingTreeRank(&node,lookup);};
    CHECK(match("Button:is(.hot,#absent)",a)==Specificity({1,0,1}));
    CHECK(match("Button:where(.hot,#save)",a)==Specificity({0,0,1}));
    CHECK(match("Button:not(#absent,.cold)",a)==Specificity({1,0,1}));
    CHECK(!match("Button:not(.hot,#absent)",a));
    CHECK(match("Button:is(:bad-pseudo,.hot)",a)==Specificity({0,1,1}));
    CHECK(!match("Button:is(:bad-pseudo)",a));
    CHECK(match("Panel:has(> Button.hot + Label)",panel)==Specificity({0,1,3}));
    CHECK(match("Button:has(+ Label ~ Button)",a)==Specificity({0,0,3}));
    CHECK(!match("Button:has(+ Button)",a));
    CHECK(match("Button:nth-child(2 of Button.hot)",c)==Specificity({0,2,2}));
    CHECK(!match("Button:nth-child(2 of Button.hot)",a));
    CHECK(match("Button:nth-last-child(2 of :is(Button, Label))",a)==std::nullopt);
    CHECK(match("Button:nth-last-child(2 of Button)",a));
    CHECK(match("Button:is(Panel > :not(.cold))",a));
    CHECK(!parseSelector("Button:is(Panel Button)").matchingTreeRank(&a,lookup,&a));
    CHECK(!parseSelector("Button:has(+ Label)").matchingTreeRank(&a,lookup,&a));
    for(auto invalid:{"Button:not(:bogus)","Button:has(:has(Button))","Button:has(>)",
          "Button:nth-child(2 of)","Button:nth-of-type(2 of Button)","Button:is(.hot"})
      CHECK(throws([&]{parseSelector(invalid);}));

    ios_detail::StyleTree style([](const std::string&) {
      return "Panel:has(> Button[data-state=ready]) {padding:9px;}"
             "Button:nth-child(2 of Button.hot) {color:red;}"
             "Panel:has(> p a[href]) {border-radius:11px;}";
    },{},{"app://functional.css"});
    style.add(1,Type::Panel);style.add(2,Type::Button);style.place(2,1,0);
    style.add(3,Type::Label);style.place(3,1,1);
    style.add(4,Type::Button);style.place(4,1,2);
    style.classes(2,"hot");style.classes(4,"hot");
    CHECK(style.resolve(4).foreground==(Color{255,0,0}));
    style.dataAttributes(2,{{"data-state","ready"}});
    CHECK(style.resolve(1).resolvedPadding().left==9);
    style.dataAttributes(2,{});
    CHECK(style.resolve(1).resolvedPadding().left!=9);
    style.classes(2,"cold");CHECK(!style.resolve(4).foreground);
    style.classes(2,"hot");style.place(4,1,0);CHECK(style.resolve(2).foreground==(Color{255,0,0}));
    style.add(5,Type::P);style.place(5,1,3);
    auto rich=core::RichText::mark(core::InlineTag::A,core::RichText::text("Read"),{{"href","https://example.com"}});
    style.richText(5,&rich);style.authoredText(5,true);
    CHECK(style.resolve(1).frame.corners[0]==11);
    style.richText(5,nullptr);CHECK(style.resolve(1).frame.corners[0]!=11);
    CHECK(style.requiresFunctionalRefresh());
  }

  void cssColorScheme() {
    using namespace ladybyte;
    ios_detail::StyleTree style([](const std::string&) {
      return ":root { color-scheme: light dark; } .light { color-scheme:only light; } Button {color:#123456;}";
    },{},{"app://scheme.css"});
    style.add(1,Type::Panel);style.add(2,Type::Button);style.place(2,1,0);
    style.add(3,Type::Panel);style.classes(3,"light");style.place(3,1,1);
    style.add(4,Type::Button);style.place(4,3,0);
    CHECK(style.resolve(2).colorScheme==style.resolve(1).colorScheme);
    CHECK(style.resolve(2).colorScheme->usedDark(true)==true);
    CHECK(style.resolve(4).colorScheme->forcedDark()==false);
    CHECK(style.resolve(4).colorScheme->only);
    CHECK(style.resolve(4).foreground==(Color{0x12,0x34,0x56}));
    style.inlineStyle(2,"color-scheme:var(--scheme,dark)");
    CHECK(style.resolve(2).colorScheme->forcedDark()==true);
    style.inlineStyle(2,"color-scheme:initial");CHECK(!style.resolve(2).colorScheme->forcedDark());
    style.inlineStyle(2,"color-scheme:unset");CHECK(style.resolve(2).colorScheme==style.resolve(1).colorScheme);
    auto unknown=detail::parseColorScheme("custom dark");
    CHECK(unknown.forcedDark()==true);
    for(auto invalid: {"normal light","only","light only only","light, dark","123","dark inherit"})
      CHECK(throws([&]{(void)detail::parseColorScheme(invalid);}));
  }

  void cssCustomProperties() {
    using namespace ladybyte::ui::ios_detail;
    using namespace ladybyte::ui;
    StyleTree style([](const std::string& uri) {
      if (uri.ends_with("scope.css")) return std::string("* {--scoped: 13px;}");
      return std::string(R"(:root { --accent: red; --alias: var(--accent); color: blue; --size: 4px; }
        button { color: var(--alias); width: 10px; width: var(--size); border: var(--size) solid var(--accent); }
        .hot { --accent: green; --size: 8px !important; }
        #save { --size: 20px; }
        .invalid { color: var(--bad, red); --bad: 3px; width: var(--missing); border-left-width: var(--bad-width); }
      )");
    }, {}, {"app://global.css"});
    style.add(1,Type::Panel); style.add(2,Type::Button); style.add(3,Type::Label);
    style.place(2,1); style.place(3,2);
    style.classes(2,"hot"); style.identity(2,"save");
    style.inlineStyle(2,"--size: 30px; padding: var(--unknown,var(--size));");
    auto value = style.resolve(2);
    CHECK(value.foreground == (Color{255,0,0})); // Alias already computed at root.
    CHECK(value.width == 8 && value.padding == (Insets{8,8,8,8}));
    CHECK(uniformBorder(value).width == 8 && uniformBorder(value).color == (Color{0,128,0}));
    style.inlineStyle(3, "color: var(--accent); font-size: var(--size);");
    CHECK(style.resolve(3).foreground == (Color{0,128,0}) && style.resolve(3).fontSize == 8);
    style.classes(2,"hot invalid");
    value=style.resolve(2);
    CHECK(value.foreground == (Color{0,0,255})); // Invalid winner inherits root, not earlier red.
    CHECK(!value.width && value.frame.sides[3].width == 3 && value.frame.sides[0].width == 8);
    style.boundary(2,true); style.scoped(2,"app://scope.css");
    style.inlineStyle(3,"width:var(--scoped); color:var(--accent)");
    CHECK(style.resolve(3).width == 13);
    style.boundary(3,true);
    CHECK(style.resolve(3).width == 13); // Inheritance crosses a scope boundary.
    style.inlineStyle(2,"--size:12px !important; --a:var(--b); --b:var(--a); height:var(--a,18px)");
    CHECK(style.resolve(2).height == 18);
    style.inlineStyle(3,"width:var(--size)");
    CHECK(style.resolve(3).width == 12);
    style.inlineStyle(2, "");
    CHECK(style.resolve(3).width == 8);
  }

  void cssLogicalProperties() {
    using namespace ladybyte::ui::ios_detail;
    using namespace ladybyte::ui;
    StyleTree style([](const std::string&) { return
      ".item { padding:1px 2px 3px 4px; padding-inline:8px 9px; "
      "border-inline-start: 2px solid blue; border-end-end-radius:7px; "
      "margin-block: 5px 6px; inline-size:60px; min-inline-size:80px; "
      "block-size:20px; max-block-size:15px; align-self:end }";
    }, {}, {"app://styles/logical.css"});
    style.add(1,Type::Panel); style.add(2,Type::Panel); style.place(2,1); style.classes(2,"item");
    style.direction(0,Direction::RightToLeft);
    style.inlineStyle(2,"padding-left:12px;--m:11px;margin-inline-start:var(--m)");
    auto s=style.resolve(2);
    CHECK(s.resolvedPadding()==(Insets{12,1,8,3}));
    CHECK(s.resolvedMargin()==(Insets{0,5,11,6}));
    CHECK(s.frame.sides[1].color==(Color{0,0,255}));
    CHECK(s.frame.corners[3]==7);
    CHECK(s.resolvedConstraints().min.width==80);
    CHECK(s.resolvedConstraints().max.height==15);
    CHECK(s.alignSelf==Align::End);
    style.inlineStyle(2,"padding-inline:var(--missing);direction:ltr;inline-size:auto");
    CHECK(style.resolve(2).resolvedPadding()==(Insets{0,1,0,3}));
    CHECK(!style.resolve(2).width);
  }

  void cssColorProjection() {
    using namespace ladybyte::ui::ios_detail;
    using ladybyte::ui::Color;
    StyleTree style([](const std::string&) {
      return ":root { color: #000000; background-color: #EDEBDD80; }"
        " .custom { background-color: #810100; color: white; }";
    }, {}, {"app://styles/colors.css"});
    style.add(1, Type::Panel);
    style.add(2, Type::Button);
    style.add(3, Type::Label);
    style.place(2,1); style.place(3,1);
    const auto root = style.resolve(1);
    CHECK(root.foreground == (Color{0,0,0}));
    CHECK(root.background == (Color{237,235,221,128}));
    // The full scene is painted once, including translucent backgrounds.
    auto paint = backgroundPaint(root, true, true);
    CHECK(paint.scene == root.background && !paint.surface && paint.suppressNative);
    CHECK(!backgroundPaint(root, true, false).scene);
    const auto child = style.resolve(2);
    CHECK(child.foreground == (Color{0,0,0}) && !child.background);
    CHECK(!style.resolve(3).background);
    paint = backgroundPaint(child, false, true);
    CHECK(!paint.scene && !paint.surface && !paint.suppressNative);
    // Neither inherited color nor a subsequent foreground override creates a fill.
    style.inlineStyle(2,"color:red");
    CHECK(style.resolve(2).foreground == (Color{255,0,0}) && !style.resolve(2).background);
    style.classes(2,"custom");
    style.inlineStyle(2, "");
    auto custom = style.resolve(2);
    CHECK(custom.foreground == (Color{255,255,255}));
    paint = backgroundPaint(custom, false, true);
    CHECK(!paint.scene && paint.surface == (Color{129,1,0}) && paint.suppressNative);
    style.inlineStyle(2,"background:transparent; color:#000000");
    paint = backgroundPaint(style.resolve(2), false, true);
    CHECK(paint.surface == (Color{0,0,0,0}) && paint.suppressNative);
    style.inlineStyle(2, ""); style.classes(2, "");
    CHECK(!backgroundPaint(style.resolve(2),false,true).suppressNative);
    // Root replacement/removal must distinguish absence from transparent CSS.
    style.inlineStyle(1,"background-color:transparent");
    CHECK(backgroundPaint(style.resolve(1),true,true).scene == (Color{0,0,0,0}));
    style.inlineStyle(1, "");
    CHECK(backgroundPaint(style.resolve(1),true,true).scene == root.background);
    StyleTree plain({}, {}, {});
    plain.add(1, Type::Panel);
    CHECK(!backgroundPaint(plain.resolve(1), true, true).scene);
  }

  void appkitCore() {
    using namespace ladybyte::ui::declarative;
    CHECK(appkit_detail::supports(Type::ProgressBar));
    CHECK(appkit_detail::supports(Type::Button));
    CHECK(appkit_detail::supports(Type::TextArea));
    CHECK(appkit_detail::supports(Type::ComboBox));
    Context context;
    declarative::State<double> value{0.0};
    int edits = 0;
    setContent(context, declarative::Panel(
      declarative::Slider().id("mac_slider").range({0,100,5}).bindValue(value)
        .onChange([&](const ValueChanged& e) {value.set(e.value);++edits;}),
      declarative::ProgressBar().id("mac_progress").bindValue(value),
      declarative::Separator(Orientation::Horizontal).id("mac_separator")));
    const int slider = named("mac_slider"), progress = named("mac_progress");
    CHECK(views.at(progress).numbers.at("value") == 0);
    portable_detail::handleEvent(slider,1,25);context.update();
    portable_detail::handleEvent(slider,3,25);context.update();
    CHECK(value.get() == 25 && views.at(progress).numbers.at("value") == 25 && edits == 1);
    value.set(0);context.update();
    CHECK(views.at(progress).numbers.at("value") == 0 && edits == 1);
    value.set(100);context.update();
    CHECK(views.at(progress).numbers.at("value") == 100);
    declarative::unmount(context);
#ifdef LB_UI_APPKIT
    CHECK(appkit_detail::supports(Type::SpinBox));
    CHECK(appkit_detail::supports(Type::Canvas));
#endif
    setContent(context, declarative::Image().id("mac_image").source("app://images/cover.png").fit(ImageFit::Cover));
    CHECK(views.at(named("mac_image")).numbers.at("imageFit") == int(ImageFit::Cover));
    declarative::unmount(context);
  }

  void pictureContract() {
    Context context;
    portable_detail::publishViewport({{320,700},{},1});
    setContent(context,ResponsiveArtwork());
    const auto id=named("responsive_cover");
    CHECK(views.at(id).type==Type::Picture);
    CHECK(views.at(id).strings["source"]=="app://images/tall.png");
    portable_detail::publishViewport({{900,500},{},1});
    CHECK(views.at(id).strings["source"]=="app://images/wide.png");
    portable_detail::publishViewport({{900,500},{},2});
    CHECK(views.at(id).strings["source"]=="app://images/retina.png");
    CHECK(named("responsive_cover")==id);
    setContent(context, declarative::Picture(declarative::Source().srcset("app://missing.png"))
        .src("app://images/cover.png").id("fallback"));
    CHECK(views.at(named("fallback")).strings["source"]=="app://images/cover.png");
    declarative::unmount(context);
    portable_detail::publishViewport({{320,700},{},1});
  }

  void failuresAndImages() {
    Context context;
    using namespace ladybyte::ui::declarative;
    setContent(context, declarative::Image().id("cover").source("app://images/cover.png")
      .alt("Cover").fit(ImageFit::Contain));
    CHECK(views.at(named("cover")).strings.at("alt") == "Cover");
    setContent(context, declarative::Image().source("app://missing.png"));
    CHECK(views.empty() && error.find("Unknown image") != std::string::npos);
    setContent(context, declarative::ComboBox().items({"Only"}).selectedIndex(1));
    CHECK(views.empty() && error.find("Invalid combo box index") != std::string::npos);
    auto& button = context.createElement<ladybyte::ui::Button>("Still works");
    button.setId("recovered");
    auto connection = button.clicked.subscribe<Clicked>([](const auto&) { throw std::runtime_error("Failure"); });
    portable_detail::handleEvent(named("recovered"), 0, 0);
    CHECK(views.empty() && error == "Failure");
    context.createElement<ladybyte::ui::Label>("Recovered");
  }
}

namespace {
  struct ViewportProbe {
      Context* context;
      int* renders;
      auto render() {
        ++*renders;
        const auto metrics = context->viewportMetrics();
        const bool wide = metrics.orientation() == ViewportOrientation::Landscape;
        return declarative::Panel(declarative::Label(wide ? "Landscape" : "Portrait").id("viewport_probe"))
          .orientation(wide ? Orientation::Horizontal : Orientation::Vertical).id("viewport_panel");
      }
  };

  void viewportContract() {
    using namespace ladybyte::ui::detail;
    const auto phone = viewportFromSafeRect({360, 800}, {1080, 2400}, 0, 84, 1080, 2256);
    CHECK(phone.size == (Size{360, 800}));
    CHECK(phone.safeArea == (Insets{0, 28, 0, 20}));
    CHECK(phone.contentSize() == (Size{360, 752}));
    CHECK(phone.orientation() == ViewportOrientation::Portrait);
    CHECK(std::abs(phone.aspectRatio() - 0.45f) < 0.0001f);
    const auto landscape = viewportFromSafeRect({800, 360}, {2400, 1080}, 90, 0, 2250, 1020);
    CHECK(landscape.safeArea == (Insets{30, 0, 20, 20}));
    CHECK(landscape.contentSize() == (Size{750, 340}));
    CHECK(landscape.orientation() == ViewportOrientation::Landscape);
    auto invalid = normalizeViewport({{40, -1}, {90, -5, 40, 100}});
    CHECK(invalid.contentSize() == (Size{0, 0}));
    CHECK(invalid.safeArea == (Insets{40, 0, 0, 0}));
    CHECK(ViewportMetrics{}.orientation() == ViewportOrientation::Unknown);
    CHECK(ViewportMetrics{}.aspectRatio() == 0);

    Context context;
    int notifications = 0, renders = 0;
    auto connection = context.viewportEvents().subscribe<ViewportChanged>(
      [&](const auto& event) {
        ++notifications;
        CHECK(context.viewportMetrics() == event.value);
      });
    CHECK(portable_detail::publishViewport(phone));
    setContent(context, declarative::Component<ViewportProbe>(&context, &renders));
    CHECK(views.at(named("viewport_probe")).strings["text"] == "Portrait");
    const auto id = named("viewport_probe");
    CHECK(renders == 1 && notifications == 1);
    CHECK(!portable_detail::publishViewport(phone));
    context.update();
    CHECK(renders == 1 && notifications == 1);
    CHECK(portable_detail::publishViewport(landscape));
    context.update();
    CHECK(renders == 2 && notifications == 2);
    CHECK(named("viewport_probe") == id);
    CHECK(views.at(named("viewport_panel")).numbers["orientation"] == int(Orientation::Horizontal));
    CHECK(views.at(id).strings["text"] == "Landscape");
    auto insetOnly = landscape;
    insetOnly.safeArea.bottom += 10;
    CHECK(portable_detail::publishViewport(insetOnly));
    context.update();
    CHECK(renders == 3 && notifications == 3);
    CHECK(context.viewport() == (Size{750, 330}));
    declarative::unmount(context);
  }
}

namespace {
  void appkitSpinProjection() {
    using namespace ladybyte::ui::appkit_detail;
    CHECK(spinPreferredSize({40,20},{19,24}) == (Size{113,24}));
    auto normal = spinFrames({150,30},{40,20},{19,24});
    CHECK(normal.stepper.x == 131 && normal.stepper.width == 19);
    CHECK(normal.field.width == 127 && normal.field.height == 22);
    CHECK(normal.stepper.y == 3 && normal.stepper.height == 24);
    for (float width : {150.f,100.f,40.f,18.f,8.f,0.f}) {
      auto frames = spinFrames({width,15},{40,22},{19,24});
      CHECK(frames.field.width >= 0);
      CHECK(frames.field.x + frames.field.width <= frames.stepper.x);
      CHECK(frames.stepper.x + frames.stepper.width == width);
      CHECK(frames.field.height <= 15 && frames.stepper.height <= 15);
    }
    CHECK(spinDirection(-1) == -1 && spinDirection(1) == 1);
    CHECK(spinDirection(0) == 0 && spinDirection(0.5) == 0);
    CHECK(spinDirection(std::numeric_limits<double>::quiet_NaN()) == 0);
  }

  void directionContract() {
    Context context;
    context.setDirection(Direction::RightToLeft);
    auto& panel = context.createElement<Panel>(Orientation::Horizontal);
    auto& first = panel.createElement<Button>("First");
    first.setId("direction-first");
    first.setDirection(Direction::LeftToRight);
    const auto handle = named("direction-first");
    CHECK(hostDirection == "rtl");
    CHECK(views.at(handle).strings.at("direction") == "ltr");
    context.setDirection(Direction::LeftToRight);
    CHECK(hostDirection == "ltr" && named("direction-first") == handle);
    first.setDirection(std::nullopt);
    CHECK(views.at(handle).strings.at("direction").empty());
    context.setRoot({});
    CHECK(hostDirection.empty());

    using namespace declarative;
    context.setDirection(Direction::RightToLeft);
    setContent(context, declarative::Button().id("direction-second").direction(Direction::LeftToRight));
    const auto second = named("direction-second");
    CHECK(hostDirection == "rtl");
    CHECK(views.at(second).strings.at("direction") == "ltr");
    context.setDirection(Direction::LeftToRight);
    CHECK(hostDirection == "ltr" && named("direction-second") == second);
    unmount(context);
    CHECK(hostDirection.empty());

    ios_detail::StyleTree styles({}, {}, {});
    styles.add(1, Type::Panel);
    styles.add(2, Type::Button);
    styles.place(2, 1);
    styles.direction(0, Direction::RightToLeft);
    CHECK(styles.resolve(2).direction == Direction::RightToLeft);
    CHECK(!styles.resolve(2).textDirection.has_value());
    styles.direction(2, Direction::LeftToRight);
    CHECK(styles.resolve(2).direction == Direction::LeftToRight);
    CHECK(styles.resolve(2).textDirection == Direction::LeftToRight);
    styles.inlineStyle(2, "direction: inherit");
    CHECK(styles.resolve(2).direction == Direction::RightToLeft);
    styles.inlineStyle(1, "--dir: ltr; direction: var(--dir)");
    CHECK(styles.resolve(2).direction == Direction::LeftToRight);
    styles.inlineStyle(2, "direction: rtl");
    CHECK(styles.resolve(2).direction == Direction::RightToLeft);
    styles.inlineStyle(2, "direction: var(--missing)");
    CHECK(styles.resolve(2).direction == Direction::LeftToRight);
    CHECK(throws([&] { styles.inlineStyle(2, "direction: sideways"); }));
  }

  void appkitLayout() {
    using namespace ladybyte::ui::appkit_detail;
    // The screenshot failure: a toolbar of three buttons must stay compact
    // inside a tall root, while the actual expanding content gets extra room.
    std::vector<StackItem> toolbar(3);
    for (auto& b : toolbar) { b.desired={70,24}; b.stretchCross=false; }
    CHECK(stackSize(toolbar,Orientation::Horizontal,8)==(Size{226,24}));
    auto row=stackFrames(toolbar,{400,240},Orientation::Horizontal,8);
    CHECK(row.size()==3 && row[0].height==24 && row[1].height==24);
    CHECK(row[1].x==78 && row[2].x==156);
    auto rtl = stackFrames(toolbar,{400,240},Orientation::Horizontal,8,Direction::RightToLeft);
    CHECK(rtl[0].x==330 && rtl[1].x==252 && rtl[2].x==174);
    std::vector<StackItem> page(3);
    page[0].desired={226,24};
    page[1].desired={90,20};
    page[2].desired={200,100}; page[2].box.expand=true;
    auto frames=stackFrames(page,{800,600},Orientation::Vertical,8);
    CHECK(frames[0].height==24 && frames[1].height==20);
    CHECK(frames[2].height==540);
    CHECK(frames[0].width==800 && frames[2].y==60);
    auto narrow=stackFrames(toolbar,{120,24},Orientation::Horizontal,8);
    CHECK(narrow[2].x+narrow[2].width<=120.01f);
    CHECK(narrow[0].height==24);
    auto tall=stackSize(page,Orientation::Vertical,8);
    CHECK(tall.height==160); // host scrolls when the window is shorter
    // A legacy vertical scroller can appear after layout and reserve 15
    // logical points. The next pass must reduce the real document and row
    // frames, not merely suppress the horizontal scrollbar.
    const Insets rootMargin{8,4,8,4};
    const Box rootBox{};
    auto first = rootLayout({430,500},rootMargin,rootBox,600);
    auto settled = rootLayout({415,500},rootMargin,rootBox,640);
    CHECK(first.document == (Size{430,608}));
    CHECK(settled.document == (Size{415,648}));
    CHECK(settled.frame.x+settled.frame.width+rootMargin.right==415);
    auto wideToolbar = toolbar;
    wideToolbar[0].desired.width = 90;
    wideToolbar[1].desired.width = 90;
    wideToolbar[2].desired.width = 210;
    CHECK(stackSize(wideToolbar,Orientation::Horizontal,8).width > settled.frame.width);
    auto fitted = stackFrames(wideToolbar,{settled.frame.width,24},Orientation::Horizontal,8);
    CHECK(fitted.back().x+fitted.back().width <= settled.frame.width+0.001f);
    CHECK(fitted[2].width < wideToolbar[2].desired.width);
    for (float width : {430.f,415.f,280.f,160.f,100.f,40.f}) {
      auto layout = rootLayout({width,300},{},rootBox,640);
      auto row = stackFrames(toolbar,{layout.frame.width,24},Orientation::Horizontal,8);
      CHECK(layout.document.width == width);
      CHECK(row.back().x+row.back().width <= width+0.001f);
    }
    Box widerMinimum;
    widerMinimum.limits.min.width=500;
    CHECK(rootWidth(415,rootMargin,widerMinimum)==399);
    Box maxWidth;
    maxWidth.limits.max.width=250;
    CHECK(rootWidth(415,rootMargin,maxWidth)==250);
    StackItem inset{{100,20},{10,4,10,6},{}};
    inset.box.align=Align::End;
    auto aligned=stackFrames({inset},{320,40},Orientation::Vertical,0);
    CHECK(aligned[0].x==210 && aligned[0].y==4 && aligned[0].height==20);
    aligned=stackFrames({inset},{320,40},Orientation::Vertical,0,Direction::RightToLeft);
    CHECK(aligned[0].x==10 && aligned[0].y==4 && aligned[0].height==20);
    page[2].box.limits.max.height=240;
    frames=stackFrames(page,{800,600},Orientation::Vertical,8);
    CHECK(frames[2].height==240);
  }
}

void portableNumericFormValues() {
  using namespace ladybyte::ui::detail;
  CHECK(numberString(0)=="0");
  CHECK(numberString(-0.)=="-0");
  CHECK(numberString(100)=="100");
  CHECK(numberString(10000)=="10000");
  CHECK(numberString(0.1)=="0.1");
  CHECK(numberString(-3.125)=="-3.125");
  CHECK(numberString(7.5)=="7.5");
  struct Comma : std::numpunct<char> {
    char do_decimal_point() const override { return ','; }
  };
  struct RestoreLocale {
    std::locale old=std::locale();
    ~RestoreLocale(){std::locale::global(old);}
  } restore;
  std::locale::global(std::locale(std::locale::classic(),new Comma));
  CHECK(numberString(1.25)=="1.25");
  for(double value:{1e-20,1e20,0.12345678901234567,
      std::numeric_limits<double>::max(),std::numeric_limits<double>::min(),
      std::numeric_limits<double>::denorm_min()}) {
    auto encoded=numberString(value);
    std::istringstream input(encoded);input.imbue(std::locale::classic());
    double parsed{};input>>parsed;
    CHECK(!input.fail()&&input.eof()&&parsed==value);
  }
}

void formParity() {
  Context c;
  FormParityProbe probe;
  declarative::mount<FormParityProbe>(c,probe);
  const auto label = std::ranges::find_if(views, [](const auto& pair) {
    return pair.second.type == Type::Label && pair.second.strings.contains("labelFor")
      && pair.second.strings.at("labelFor") == "formparity-editor";
  });
  CHECK(label != views.end());
  portable_detail::dispatchWidgetEvent(label->first,14,0);
  CHECK(views.at(named("formparity-editor")).numbers.contains("formFocus"));
  portable_detail::dispatchWidgetEvent(named("formparity-submit"),0,0);
  CHECK(probe.submitted.get() == 1);
  CHECK((probe.fields.get() == std::vector<std::pair<std::string,std::string>>{{"username","hello"},{"level","0.125"},{"count","1000"}}));
  portable_detail::dispatchWidgetEvent(named("formparity-reset"),0,0);
  CHECK(probe.reset.get() == 1);
  CHECK(views.at(named("meter")).type == Type::Meter);
  CHECK(views.at(named("meter")).numbers.at("min") == 0);
  CHECK(views.at(named("meter")).numbers.at("max") == 10);
  CHECK(views.at(named("meter")).numbers.at("value") == 5);
  declarative::unmount(c);
}
void tableParity() {
  using namespace ladybyte::ui;
  Context c;
  TableParityProbe probe;
  declarative::mount<TableParityProbe>(c,probe);
  CHECK(views.at(named("table-probe")).type==Type::Table);
  auto header=named("table-head");
  CHECK(views.at(header).type==Type::Th);
  CHECK(views.at(header).numbers.at("columnSpan")==2);
  CHECK(views.at(header).strings.at("headerScope")=="col");
  auto row=named("row-1");
  probe.reverse.set(true);
  declarative::update();
  CHECK(named("row-1")==row);
  CHECK(views.at(row).parent==named("table-body"));
  declarative::unmount(c);
}
void disclosureParity() {
  using namespace ladybyte::ui;
  Context c;
  DisclosureProbe probe;
  declarative::mount<DisclosureProbe>(c,probe);
  auto details=named("details-probe"),summary=named("summary-probe"),body=named("body-probe");
  CHECK(views.at(details).type==Type::Details && views.at(summary).type==Type::Summary);
  CHECK(!portable_detail::interactive(body));
  portable_detail::dispatchWidgetEvent(summary,17,0);
  declarative::update();
  CHECK(probe.open.get() && probe.toggles.get()==1);
  CHECK(portable_detail::interactive(body) && named("body-probe")==body);
  probe.open.set(false); declarative::update();
  CHECK(!portable_detail::interactive(body) && probe.toggles.get()==1);
  CHECK(named("body-probe")==body);
  declarative::unmount(c);
}
void overlayParity() {
  using namespace ladybyte::ui;
  Context c;
  OverlayParityProbe probe;
  declarative::mount<OverlayParityProbe>(c,probe);
  auto popup=named("popover-probe"),dialog=named("dialog-probe");
  CHECK(views.at(popup).type==Type::Popup && !views.at(popup).visible);
  CHECK(views.at(dialog).type==Type::Dialog && !views.at(dialog).visible);
  probe.popupOpen.set(true);declarative::update(); CHECK(views.at(popup).visible);
  portable_detail::dispatchWidgetEvent(popup,18,int(DismissReason::OutsidePress));
  declarative::update(); CHECK(!views.at(popup).visible && !probe.popupOpen.get() && probe.closed.get()==1);
  probe.dialogOpen.set(true);declarative::update();CHECK(views.at(dialog).visible);
  portable_detail::dispatchWidgetEvent(dialog,18,int(DismissReason::Escape));
  declarative::update();CHECK(!views.at(dialog).visible && !probe.dialogOpen.get());
  declarative::unmount(c);
}
void disclosureOverlayParity() {
  using namespace ladybyte::ui;
  Context c;
  auto& root=c.createElement<Panel>();
  auto& details=root.createElement<Details>(true);
  details.createElement<Summary>("Disclosure");
  auto& popup=details.createElement<Popup>();
  popup.createElement<Button>("Inside");
  std::optional<DismissReason> reason;
  auto connection=popup.events.subscribe<Closed>([&](const Closed& e){reason=e.reason;});
  popup.setOpen(true);
  CHECK(popup.isOpen());
  details.setOpen(false);
  CHECK(!popup.isOpen() && reason==DismissReason::ParentClosed);
  details.setOpen(true);
  CHECK(!popup.isOpen());
  popup.setOpen(true);
  root.setVisible(false);
  CHECK(!popup.isOpen());
  c.setRoot({});
}
void canvasParity() {
  using namespace ladybyte;
  using namespace ladybyte::ui::declarative;
  Context context;
  auto& canvas=context.createElement<ui::Canvas>();
  canvas.setId("draw");
  canvas.setMeasure([](ui::Size a){return ui::Size{a.width/2,80};});
  const auto sprite=std::make_shared<const graphics::ImageData>(core::Size<int>{2,1},
    std::vector<std::uint32_t>{0xffff0000,0xff00ff00});
  canvas.setPainter([sprite](graphics::Canvas& pen,ui::Size size) {
    pen.save();pen.clipRect({0,0,size.width,size.height});pen.translate({2,3});
    pen.drawRect({0,0,20,20},{{10,20,30}});pen.drawImage(sprite,{0,0,2,1},{5,5,20,10},1,graphics::Filter::Nearest);
    pen.drawImage(sprite,{0,0,1,1},{0,0,5,5},1,graphics::Filter::Nearest);pen.restore();
  });
  const int id=named("draw");
  CHECK(portable_detail::canvasMeasure(id,{320,200})==(ui::Size{160,80}));
  auto list=portable_detail::canvasRecord(id,{160,80},{10,20});
  CHECK(list.commands().size()==7);
  CHECK(canvas.globalToLocal({15,27})==(ui::Vec2{5,7}));
  auto json=web_detail::canvasFrame(list);
  CHECK(json.find("[[2,1,\"ffff0000ff00ff00\"]]")!=std::string::npos);
  CHECK(json.find("[8,0,0,0,2,1,5,5,20,10,1,0]")!=std::string::npos);
  int down=0,all=0;
  auto conn=canvas.events.subscribe<PointerDown>([&](const auto& e){
    ++down;CHECK(canvas.globalToLocal(e.position)==(ui::Vec2{3,4}));
  });
  auto any=canvas.events.subscribe<Input>([&](const auto&){++all;});
  portable_detail::canvasInput(id,Input{Action::Down,{33,44}},{30,40});
  CHECK(down==1);CHECK(all==1);
  CHECK(canvas.capturePointer());
  canvas.releasePointer();
  canvas.setEnabled(false);
  CHECK(!canvas.capturePointer());
  portable_detail::canvasInput(id,Input{Action::Down,{33,44}},{30,40});
  CHECK(down==1);
  context.setRoot({});
  CHECK(portable_detail::canvasRecord(id,{100,100},{}).empty());
  int presses=0;
  declarative::setContent(context,canvas_form::drawForm(presses));
  int mounted=named("lbx-canvas");
  CHECK(portable_detail::canvasMeasure(mounted,{200,200})==(ui::Size{120,60}));
  CHECK(!portable_detail::canvasRecord(mounted,{120,60},{}).empty());
  portable_detail::canvasInput(mounted,Input{Action::Down,{3,4}},{});
  CHECK(presses==1);
  declarative::unmount();
  CHECK(views.empty());
  graphics::DisplayList invalid;graphics::Canvas pen(invalid);pen.restore();
  CHECK(throws([&]{web_detail::canvasFrame(invalid);}));
}
void fileInputParity() {
  Context c;
  FileInputProbe probe;
  declarative::mount<FileInputProbe>(c,probe);
  auto id=named("file-probe");
  CHECK(views.at(id).type==Type::FileInput);
  CHECK(views.at(id).strings["fileAccept"]==".txt,text/plain");
  CHECK(views.at(id).numbers["fileMultiple"]==1);
  auto grant=SelectedFile({"test.txt","text/plain",1},[](auto,auto,auto done){done(SelectedFile::Bytes{std::byte{'x'}});});
  fileResult=std::optional<SelectedFiles>{{grant}};
  portable_detail::dispatchWidgetEvent(id,19,0);
  declarative::update();
  CHECK(probe.changed.get()==1 && probe.name.get()=="test.txt");
  portable_detail::dispatchWidgetEvent(id,19,0);
  declarative::update();
  CHECK(probe.cancelled.get()==1 && probe.changed.get()==1);
  CHECK(probe.input.get()->files().size()==1);
  probe.input.get()->clear();
  CHECK(probe.input.get()->files().empty());
  fileResult=std::unexpected("Unavailable");
  portable_detail::dispatchWidgetEvent(id,19,0);
  declarative::update();CHECK(probe.failed.get()==1);
  declarative::unmount(c);
}
int main() try {
  fileInputParity();
  canvasParity();
  disclosureOverlayParity();
  disclosureParity();
  overlayParity();
  tableParity();
  portableNumericFormValues();
  formParity();
  themeSelection();
  themeCascade();
  imperative();
  semanticContainers();
  semanticLists();
  documentElements();
  scopedInlineStyle();
  richInline();
  rubyInline();
  inlineLinks();
  richInlineCss();
  documentMetadata();
  declarativeRoot();
  imperativeToggles();
  declarativeToggles();
  numericProjection();
  imperativeText();
  declarativeText();
  typedEditorsAndPickers();
  imperativeRanges();
  declarativeRanges();
  pickerProjection();
  imperativeSelection();
  structuredOptions();
  declarativeSelection();
  failuresAndImages();
  pictureContract();
  cssProjection();
  cssFontRelativeLengths();
  cssPercentageDimensions();
  cssPercentageSpacing();
  cssMixedCornerMath();
  cssMixedLengthSpacing();
  cssPercentageRadius();
  cssFontMeasurementFallbacks();
  cssMeasuredFontUnits();
  cssComputedLineHeights();
  cssAdvancedFiniteMath();
  cssExponentialMath();
  cssTrigonometricMath();
  cssDimensionalRatios();
  cssCompoundDimensions();
  cssUnboundedClamp();
  cssNonfiniteIntermediate();
  cssFinalNaN();
  cssGeometryRanges();
  cssZeroFontSizes();
  cssPlainZeroTextProjection();
  cssNamedColors();
  cssOrdinaryCurrentColor();
  cssRichCurrentColor();
  cssRichZeroAppleProjection();
  cssMathKnownReferences();
  cssMixedLengthDimensions();
  cssViewportLengths();
  cssViewportVariants();
  cssEnvironmentInsets();
  cssColorProjection();
  cssSelectorLists();
  cssTreeSelectorMatching();
  cssTreeStyleProjection();
  cssStructuralSelectors();
  cssAttributeSelectors();
  cssLanguageSelectors();
  cssDirectionSelectors();
  cssEditorSelectors();
  cssValiditySelectors();
  cssUserValiditySelectors();
  cssRangeSelectors();
  cssNativeFocusSelectors();
  cssNativePointerSelectors();
  cssHyperlinkSelectors();
  cssAuthoredInlinePointer();
  cssMixedCheckbox();
  cssUnknownProgress();
  cssGeneratedPlainText();
  cssGeneratedButtonCaption();
  cssPlaceholderColor();
  cssListMarkerColor();
  cssModalBackdrop();
  cssImportantPriority();
  cssAuthorRevert();
  cssPseudoRevert();
  cssPseudoOriginInheritance();
  cssPseudoCurrentColor();
  cssSystemColors();
  cssFunctionalColors();
  cssDeferredColorMix();
  cssRelativeColor();
  cssContrastColor();
  cssDeviceCmyk();
  cssStandardScope();
  cssRegisteredPrimitiveStyles();
  cssRegisteredDocumentHead();
  cssMediaViewportActivation();
  cssMediaHostPreferences();
  cssReducedMotionHostPreference();
  cssInputHostCapabilities();
  cssForcedColorAdjustment();
  cssAppleForcedUsedColors();
  cssAppleForcedFrameAndFocus();
  cssAppleForcedControlPaint();
  cssAppleForcedEditorPaint();
  cssAppKitFieldEditorPaintOwnership();
  cssAppleForcedChoicePaint();
  cssAppleForcedPickerPaint();
  cssAppleForcedRichPaint();
  cssAppleForcedPseudoPaint();
  cssAppleForcedScenePaint();
  appleScreenOutputDepth();
  cssUnknownAppleScreenOutput();
  cssNativeRendererColorCeiling();
  cssEffectiveColorCapabilities();
  cssVideoColorCapabilities();
  cssDisplayMode();
  cssUpdateCapability();
  cssOverflowCapabilities();
  cssInvertedColors();
  cssEnvironmentBlending();
  cssNavControls();
  cssScripting();
  cssViewportSegments();
  cssDisplayCharacteristics();
  cssReducedData();
  appleDataPathEvidence();
  appleCurrentScanEvidence();
  cssOutputScanOverride();
  cssOwnedBitmapDisplay();
  cssViewportSegmentsWithoutProvider();
  cssOwnedDocumentScripting();
  cssNavControlsWithoutProvider();
  cssEnvironmentBlendingWithoutProvider();
  cssUpdateCapabilityWithoutProvider();
  appleDisplayModeProviders();
  appleRootOverflowProviders();
  cssOutputMediaCapabilities();
  cssAccessibilityMediaPreferences();
  cssRuntimeMediaGroups();
  cssRuntimeSupportsGroups();
  cssConditionalPackageImport();
  cssFeatureQueryCapabilities();
  cssNativeSupportsCascade();
  cssFeatureImports();
  cssRegisteredColorAndPresentations();
  cssAbsoluteColorMix();
  cssPresentationColorPrecision();
  cssRichColorPrecision();
  cssFrameColorPrecision();
  cssComputedColorPrecision();
  cssLightDark();
  cssAllReset();
  cssNativeLayers();
  cssLayeredImports();
  cssNestedRules();
  cssLayerRollback();
  cssPseudoLayerRollback();
  cssGeneratedStackBoxes();
  cssGeneratedBoxDimensions();
  cssDefaultCheckedness();
  cssFormChoiceSelectors();
  cssOpenSelectors();
  cssFunctionalSelectors();
  cssControlStateSelectors();
  cssColorScheme();
  cssCustomProperties();
  cssLogicalProperties();
  appkitCore();
  appkitLayout();
  directionContract();
  appkitSpinProjection();
  viewportContract();
  CHECK(views.empty());
#ifdef LB_UI_APPKIT
  std::cout << "Portable AppKit core contract, C++ ownership, LBX reconciliation, toggles, text, numeric controls, dropdowns and unsupported controls passed\n";
#else
  std::cout << "Portable UIKit contract, C++ ownership, LBX reconciliation, images, toolbar, toggles, text, numeric controls, dropdowns and error recovery passed\n";
#endif
} catch (const std::exception& e) {
  std::cerr << e.what() << '\n';
  return 1;
}
