#include <ladybyte/assets.h>
#include <ladybyte/ui/context.h>
#include <ladybyte/ui/image.h>
#include <ladybyte/ui/label.h>
#include <ladybyte/ui/panel.h>

#include <catch2/catch_test_macros.hpp>
#include <pango/pango.h>
#include <random>
using namespace ladybyte;
using namespace ladybyte::resources;

TEST_CASE("Resource CSS imports and image references resolve from the containing sheet") {
  ResourceManager manager;
  assets::registerLoaders(manager);
  manager.vfs.mount("app://", std::make_shared<MemoryMount>());
  auto write = [&](std::string key, std::string_view text) {
    manager.vfs.write(key, std::as_bytes(std::span(text)));
  };
  write("app://main.css", "@import \"styles/label.css\";");
  write("app://styles/label.css", "label {background-image: url('../test.png'); font-size: 23px;}");
  constexpr unsigned char png[] = {
    137,
    80,
    78,
    71,
    13,
    10,
    26,
    10,
    0,
    0,
    0,
    13,
    73,
    72,
    68,
    82,
    0,
    0,
    0,
    2,
    0,
    0,
    0,
    1,
    8,
    2,
    0,
    0,
    0,
    123,
    64,
    232,
    221,
    0,
    0,
    0,
    15,
    73,
    68,
    65,
    84,
    120,
    156,
    99,
    248,
    207,
    192,
    192,
    240,
    159,
    1,
    0,
    7,
    255,
    1,
    255,
    1,
    127,
    137,
    167,
    0,
    0,
    0,
    0,
    73,
    69,
    78,
    68,
    174,
    66,
    96,
    130,
  };
  manager.vfs.write("app://test.png", std::as_bytes(std::span(png)));
  ui::Context context;
  auto& label = context.createElement<ui::Label>();
  assets::applyStyleSheet(context, manager, "app://main.css");
  ui::Context imageContext;
  assets::bindStyles(imageContext, manager);
  auto& image = imageContext.createElement<ui::Image>();
  image.setSource("app://test.png");
  CHECK(image.intrinsicSize() == ui::Size{2,1});
  CHECK(image.sourceUri() == "app://test.png");
  CHECK_THROWS(image.setSource("app://missing.png"));
  CHECK(image.sourceUri() == "app://test.png");
  CHECK(image.intrinsicSize() == ui::Size{2,1});
  image.setSource("");
  CHECK(image.intrinsicSize() == ui::Size{});
  auto style = label.style();
  REQUIRE(style.backgroundImage);
  CHECK(style.backgroundImage->size().width == 2);
  label.setCssFrom("background-image:url(../test.png)", "app://styles/inline.css");
  CHECK(label.style().backgroundImage == style.backgroundImage);
  CHECK(style.font.size == 23);
  auto original = manager.load<assets::Stylesheet>("app://main.css");
  std::array contexts{&context};
  write("app://test.png", "corrupt");
  REQUIRE(assets::pollStyles(manager, contexts));
  CHECK_FALSE(label.style().backgroundImage);
  CHECK(style.backgroundImage->size().width == 2);
  manager.vfs.write("app://test.png", std::as_bytes(std::span(png)));
  REQUIRE(assets::pollStyles(manager, contexts));
  REQUIRE(label.style().backgroundImage);
  CHECK(label.style().backgroundImage != style.backgroundImage);
  CHECK(manager.load<assets::Stylesheet>(original->uri) == original);
  style = label.style();
  context.detachStyleSheet("app://main.css");
  label.setCss("");
  context.setStyleSheetFrom("label { background-image: url(../test.png); }",
    "app://styles/inline.css");
  CHECK(label.style().backgroundImage == style.backgroundImage);
  write("app://styles/label.css", "@import '../main.css';");
  manager.invalidate("app://styles/label.css");
  CHECK_THROWS(assets::applyStyleSheet(context, manager, "app://main.css"));
}
#ifdef TEST_FONT
TEST_CASE("Retained OpenType bytes support glyph queries after unmount") {
  ResourceManager manager;
  assets::registerLoaders(manager);
  std::filesystem::path file(TEST_FONT);
  auto mount = manager.vfs.mount("app://", std::make_shared<DirectoryMount>(file.parent_path()));
  auto face = manager.load<assets::Font>("app://" + file.filename().string());
  manager.vfs.unmount(mount);
  CHECK(!face->family.empty());
  CHECK(face->glyph('A') != 0);
}
#endif


TEST_CASE("Repeated imports retain source order and shared parses, scopes release independently") {
  ResourceManager manager;
  assets::registerLoaders(manager);
  manager.vfs.mount("editor://", std::make_shared<MemoryMount>());
  auto write = [&](std::string key, std::string_view value) {
    manager.vfs.write("editor://" + key, std::as_bytes(std::span(value)));
  };
  write("main.css", "@import './a.css'; @import url(editor://b.css); @import 'a.css';");
  write("a.css", "@import 'sub/text.css';");
  write("sub/text.css", "label {font-size: 19px;}");
  write("b.css", "label {font-size: 22px;}");
  write("scope.css",
    "label {padding: 17px;} .unused {background-image:url(unknown://missing.png);}");
  auto sheet = manager.load<assets::Stylesheet>("editor://main.css");
  REQUIRE(sheet->imports.size() == 3);
  CHECK(sheet->imports.front() == sheet->imports.back());
  CHECK(sheet->styles.rules.front().children.front().sourceUri == "editor://sub/text.css");
  ui::Context context;
  assets::bindStyles(context, manager);
  context.attachStyleSheet("editor://main.css");
  context.attachStyleSheet("editor://main.css");
  context.attachStyleSheet("EDITOR://./main.css");
  CHECK(context.styleSheets().size() == 1);
  auto& root = context.createElement<ui::Panel>();
  auto& child = root.createElement<ui::Panel>();
  auto& label = child.createElement<ui::Label>();
  auto& second = root.createElement<ui::Label>();
  root.setStyleScope({"editor://scope.css"});
  child.setStyleScope({});
  CHECK(label.style().padding.left != 17);
  CHECK(second.style().padding.left == 17);
  auto& floating = root.createElement<ui::Portal>();
  floating.setDestination("tips");
  auto& tip = floating.createElement<ui::Label>();
  CHECK(tip.style().padding.left == 17);
  context.registerDestination("tips", {.order = 10});
  CHECK(tip.style().font.size == 19);
  CHECK(tip.style().padding.left == 17);
  CHECK(label.style().font.size == 19);
  child.clearStyleScope();
  CHECK(label.style().padding.left == 17);
  second.setStyleScope({"editor://scope.css"});
  std::weak_ptr<const assets::Stylesheet> weak =
    manager.load<assets::Stylesheet>("editor://scope.css");
  root.clearStyleScope();
  CHECK_FALSE(weak.expired());
  second.clearStyleScope();
  CHECK(weak.expired());
  label.setText("retained");
  label.setFocusable(true);
  REQUIRE(label.requestFocus());
  std::array contexts{&context};
  write("sub/text.css", "label{font-size: 33px;}");
  REQUIRE(assets::pollStyles(manager, contexts));
  CHECK(label.style().font.size == 33);
  write("sub/text.css", "label{");
  CHECK_THROWS(assets::pollStyles(manager, contexts));
  CHECK(label.style().font.size == 33);
  CHECK(label.text() == "retained");
  CHECK(label.isFocused());
  context.detachStyleSheet("editor://main.css");
  CHECK(label.style().font.size != 33);
}

TEST_CASE("Lazy custom and environment fallback URLs use the consuming sheet and refresh without re-parsing") {
  ResourceManager manager;
  assets::registerLoaders(manager);
  manager.vfs.mount("app://", std::make_shared<MemoryMount>());
  auto write = [&](std::string key, std::string_view value) {
    manager.vfs.write("app://" + key, std::as_bytes(std::span(value)));
  };
  write("main.css", "@import 'sub/child.css'; :root{--logo:url(../image.png); --ink: red;}");
  write("sub/child.css", "label{background-image:env(unknown,var(--missing,var(--logo))); color:env(unknown,var(--ink));}");
  write("image.png", "bad png");
  auto sheet = manager.load<assets::Stylesheet>("app://main.css");
  ui::Context context;
  assets::bindStyles(context, manager);
  context.attachStyleSheet(sheet->uri);
  auto& root = context.createElement<ui::Panel>();
  auto& label = root.createElement<ui::Label>();
  auto state = [&] {
    return manager.state("app://image.png", typeid(graphics::ImageData));
  };
  CHECK(state() == ResourceState::Unloaded);
  CHECK(label.style().foreground == (graphics::Color{255,0,0}));
  CHECK_FALSE(label.style().backgroundImage);
  CHECK(state() == ResourceState::Failed);
  write("image.png", "new bytes");
  std::array contexts{&context};
  REQUIRE(assets::pollStyles(manager, contexts));
  CHECK(manager.load<assets::Stylesheet>(sheet->uri) == sheet);
  CHECK(state() == ResourceState::Unloaded);
}

TEST_CASE("Invalid imports report dependency chains and reject malformed feature conditions and escapes") {
  ResourceManager manager;
  assets::registerLoaders(manager);
  manager.vfs.mount("app://", std::make_shared<MemoryMount>());
  auto write = [&](std::string key, std::string_view value) {
    manager.vfs.write("app://" + key, std::as_bytes(std::span(value)));
  };
  write("a", "@import './b';");
  write("b", "@import url('c');");
  write("c", "@import 'app://a';");
  try {
    manager.load<assets::Stylesheet>("app://a");
    FAIL("Expected cycle");
  } catch (const ResourceError& e) {
    std::string message = e.what();
    CHECK(message.contains("app://a:1:1"));
    CHECK(message.contains("app://b:1:1"));
    CHECK(message.contains("app://c:1:1"));
  }
  write("x","Label{color:red}");
  for (auto css :
    {"@import 'x' supports();", "@import '../x';", "@import 'unknown://x';", "@import 'missing';", "@import 'missing' print;"}) {
    write("bad", css);
    CHECK_THROWS(manager.load<assets::Stylesheet>("app://bad"));
  }
}

TEST_CASE("Inline CSS requires a relative base and respects manual policies") {
  ResourceManager manager;
  assets::registerLoaders(manager);
  Bundle bundle;
  auto& package = bundle.catalog.packages["private"];
  package.file = "private.lbp";
  package.policy = "manual";
  package.entries["private.png"] = {};
  auto& blocked = bundle.catalog.packages["blocked"];
  blocked.file = "blocked.lbp";
  blocked.entries["blocked.png"].load = "manual";
  manager.initialize(std::move(bundle), std::filesystem::current_path());
  ui::Context context;
  assets::bindStyles(context, manager);
  auto& label = context.createElement<ui::Label>();
  CHECK_THROWS(label.setCss("background-image:url(../image.png)"));
  label.setCssFrom("background-image:url(../private.png)", "app://styles/inline.css");
  CHECK_FALSE(label.style().backgroundImage);
  CHECK_FALSE(manager.mounted("private"));
  label.setCss("background-image:url(app://blocked.png)");
  CHECK_FALSE(label.style().backgroundImage);
  CHECK_FALSE(manager.mounted("blocked"));
}

TEST_CASE("Packaged background image resets are not resource URLs") {
  ResourceManager manager;
  assets::registerLoaders(manager);
  manager.vfs.mount("app://",std::make_shared<MemoryMount>());
  auto source=std::string("Panel {background-image: REVERT} Label {background-image:inherit}");
  manager.vfs.write("app://reset.css",std::as_bytes(std::span(source)));
  auto sheet=manager.load<assets::Stylesheet>("app://reset.css");
  REQUIRE(sheet);
  CHECK(sheet->images.empty());
  ui::Context context;
  assets::bindStyles(context,manager);
  context.attachStyleSheet(sheet->uri);
  auto& root=context.createElement<ui::Panel>();
  auto& child=root.createElement<ui::Label>();
  CHECK_FALSE(child.style().backgroundImage);
}

TEST_CASE("Layered package styles retain nested image provenance and load only winning URLs") {
  ResourceManager manager;
  assets::registerLoaders(manager);
  manager.vfs.mount("app://",std::make_shared<MemoryMount>());
  auto write=[&](std::string key,std::string_view text){manager.vfs.write(key,std::as_bytes(std::span(text)));};
  write("app://styles/layers.css","@layer reset,theme; @layer reset {Panel {background-image:url(../image.png);color:red}} @layer theme {Panel {background-image:none;color:blue}}");
  write("app://image.png","invalid image");
  auto sheet=manager.load<assets::Stylesheet>("app://styles/layers.css");
  REQUIRE(sheet);
  REQUIRE(sheet->images.size()==1);
  CHECK(sheet->images.front()=="app://image.png");
  ui::Context context;assets::bindStyles(context,manager);context.attachStyleSheet(sheet->uri);
  auto& panel=context.createElement<ui::Panel>();
  CHECK(panel.style().foreground==(graphics::Color{0,0,255}));
  CHECK_FALSE(panel.style().backgroundImage);
  CHECK(manager.state("app://image.png",typeid(graphics::ImageData))==ResourceState::Unloaded);
  context.detachStyleSheet(sheet->uri);
  write("app://styles/rollback.css","@layer reset,theme; @layer reset {Panel {background-image:url(../image.png)}} @layer theme {Panel {background-image:none;background-image:revert-layer}}");
  auto rollback=manager.load<assets::Stylesheet>("app://styles/rollback.css");REQUIRE(rollback);
  CHECK(rollback->images.size()==1);
  context.attachStyleSheet(rollback->uri);
  CHECK_FALSE(panel.style().backgroundImage);
  CHECK(manager.state("app://image.png",typeid(graphics::ImageData))==ResourceState::Failed);
}

TEST_CASE("Layered resource imports reopen named layers and retain winning imported URLs") {
  ResourceManager manager;assets::registerLoaders(manager);
  manager.vfs.mount("app://",std::make_shared<MemoryMount>());
  auto write=[&](std::string key,std::string_view text){manager.vfs.write(key,std::as_bytes(std::span(text)));};
  write("app://styles/main.css",R"css(@layer reset,theme;
    @import "parts/theme.css" layer(theme);
    @import "parts/reset.css" layer(reset);
    @import "parts/anon.css" layer;
    @import "parts/theme.css" layer(theme);
    @layer theme {Panel {background-image:revert-layer}}
  )css");
  write("app://styles/parts/theme.css","@import 'nested.css' layer(inner); Panel {color:blue;background-image:none;padding:7px}");
  write("app://styles/parts/nested.css","Panel {margin:3px}");
  write("app://styles/parts/reset.css","Panel#target {color:red;padding:99px;background-image:url(art.png);border-color:red!important}");
  write("app://styles/parts/anon.css","Panel {border-color:blue!important}");
  write("app://styles/parts/art.png","invalid image");
  auto sheet=manager.load<assets::Stylesheet>("app://styles/main.css");
  REQUIRE(sheet->imports.size()==4);
  CHECK(sheet->imports[0]==sheet->imports[3]);
  REQUIRE(sheet->images.size()==1);
  CHECK(sheet->images.front()=="app://styles/parts/art.png");
  ui::Context context;assets::bindStyles(context,manager);context.attachStyleSheet(sheet->uri);
  auto& panel=context.createElement<ui::Panel>();panel.setId("target");
  CHECK(panel.style().foreground==(graphics::Color{0,0,255}));
  CHECK(panel.style().padding.left==7);
  REQUIRE(panel.style().margin);
  CHECK(panel.style().margin->left==3);
  CHECK(manager.state("app://styles/parts/art.png",typeid(graphics::ImageData))==ResourceState::Failed);
}

TEST_CASE("Layered fonts preserve import origins and flattened face ordinals") {
  ResourceManager manager;assets::registerLoaders(manager);
  manager.vfs.mount("app://",std::make_shared<MemoryMount>());
  auto write=[&](std::string key,std::string_view text){manager.vfs.write(key,std::as_bytes(std::span(text)));};
  write("app://main.css",R"css(@layer reset,theme;
    @import "parts/fonts.css" layer(theme);
    @import "parts/fonts.css" layer;
    @layer reset {@font-face {font-family:Alias;src:url(reset.ttf)}}
    @font-face {font-family:Alias;src:url(plain.ttf);font-weight:bold}
    Label {font-family:Alias})css");
  write("app://parts/fonts.css","@layer local { @FONT-FACE {font-family:Alias;src:url(font.ttf)} }");
  auto sheet=manager.load<assets::Stylesheet>("app://main.css");
  REQUIRE(sheet->fonts.size()==4);
  css::LayerRegistry registry;auto rules=registry.append(sheet->styles);
  CHECK(sheet->fonts[0].uri=="app://parts/font.ttf");
  CHECK(sheet->fonts[1].uri=="app://parts/font.ttf");
  CHECK(sheet->fonts[0].source.sourceUri=="app://parts/fonts.css");
  CHECK(rules.at(sheet->fonts[0].layerOrdinal).layer<rules.at(sheet->fonts[1].layerOrdinal).layer);
  CHECK(rules.at(sheet->fonts[2].layerOrdinal).layer<rules.at(sheet->fonts[0].layerOrdinal).layer);
  CHECK(rules.at(sheet->fonts[3].layerOrdinal).layer==css::LayerRegistry::unlayered());
  CHECK(sheet->fonts[3].bold);
  write("app://bad.css","@layer theme {@font-face {font-family:Alias!important;src:url(font.ttf)}}");
  CHECK_THROWS(manager.load<assets::Stylesheet>("app://bad.css"));
}

#if defined(TEST_FONT) && PANGO_VERSION_CHECK(1,56,0)
TEST_CASE("Only the winning usable layered font is materialized by the resource adapter") {
  struct Temp {
    std::filesystem::path path=std::filesystem::temp_directory_path()/("ladybyte-font-"+std::to_string(std::random_device{}()));
    ~Temp(){std::error_code ec;std::filesystem::remove_all(path,ec);}
  } temp;
  std::filesystem::create_directories(temp.path);
  ResourceManager manager;assets::registerLoaders(manager);
  auto mount=std::make_shared<MemoryMount>();
  Package package;package.file="fonts.lbp";package.policy="startup";
  auto write=[&](std::string key,View bytes,Policy policy={}) {
    mount->write(key,bytes);package.entries.emplace(key,policy);
  };
  auto css=[&](std::string key,std::string_view text){write(key,std::as_bytes(std::span(text)));};
  css("main.css",R"css(@layer reset,theme;
    @import "theme/fonts.css" layer(theme);
    @layer reset { @font-face {font-family:Alias;src:url(fallback.ttf)} }
    Label {font-family:Alias})css");
  css("theme/fonts.css","@font-face {font-family:Alias;src:url(winner.ttf)}");
  css("bad.css","@font-face {font-family:Alias;src:url(bad.ttf)}");
  css("manual.css","@font-face {font-family:Alias;src:url(manual.ttf)}");
  const auto file=std::filesystem::path(TEST_FONT);
  auto bytes=DirectoryMount(file.parent_path()).open(file.filename().string())->read();
  Policy fontPolicy;fontPolicy.unpack="extract_on_demand";
  write("theme/winner.ttf",bytes,fontPolicy);
  write("fallback.ttf",bytes,fontPolicy);
  write("bad.ttf",std::as_bytes(std::span(std::string_view("not a font"))),fontPolicy);
  auto manual=fontPolicy;manual.load="manual";write("manual.ttf",bytes,manual);
  Bundle bundle;bundle.catalog.packages.emplace("fonts",package);bundle.loose.emplace("fonts",mount);
  manager.extractionRoot("cache://",temp.path,true);manager.initialize(std::move(bundle),temp.path);
  ui::Context context;assets::bindStyles(context,manager);
  context.attachStyleSheet("app://main.css");
  auto& label=context.createElement<ui::Label>();
  CHECK(label.style().font.family!="Alias");
  CHECK(manager.state("app://theme/winner.ttf",typeid(assets::Font))==ResourceState::Ready);
  CHECK(manager.state("app://fallback.ttf",typeid(assets::Font))==ResourceState::Unloaded);
  context.attachStyleSheet("app://bad.css");
  context.attachStyleSheet("app://manual.css");
  CHECK(label.style().font.family!="Alias");
  CHECK(manager.state("app://bad.ttf",typeid(assets::Font))==ResourceState::Failed);
  CHECK(manager.state("app://manual.ttf",typeid(assets::Font))==ResourceState::Unloaded);
  CHECK(manager.state("app://fallback.ttf",typeid(assets::Font))==ResourceState::Unloaded);
}
#endif

TEST_CASE("Nested imported declarations keep resource paths and layer priority") {
  ResourceManager manager;assets::registerLoaders(manager);
  manager.vfs.mount("app://",std::make_shared<MemoryMount>());
  auto write=[&](std::string key,std::string_view css){manager.vfs.write(key,std::as_bytes(std::span(css)));};
  write("app://main.css","@layer reset,theme;@import 'parts/nested.css' layer(reset);@layer theme {Panel > Label{background-image:none;color:blue}}");
  write("app://parts/nested.css","Panel { > Label {background-image:url(image.png);color:red} }");
  write("app://parts/image.png","invalid image");
  auto sheet=manager.load<assets::Stylesheet>("app://main.css");
  REQUIRE(sheet->images.size()==1);
  CHECK(sheet->images.front()=="app://parts/image.png");
  ui::Context context;assets::bindStyles(context,manager);context.attachStyleSheet(sheet->uri);
  auto& root=context.createElement<ui::Panel>();auto& label=root.createElement<ui::Label>();
  CHECK(label.style().foreground==(graphics::Color{0,0,255}));
  CHECK(manager.state("app://parts/image.png",typeid(graphics::ImageData))==ResourceState::Unloaded);
}

TEST_CASE("Packaged conditional font metadata retains stable source ordinals") {
  ResourceManager manager;assets::registerLoaders(manager);
  manager.vfs.mount("app://",std::make_shared<MemoryMount>());
  auto write=[&](std::string key,std::string_view text){manager.vfs.write(key,std::as_bytes(std::span(text)));};
  write("app://styles/media.css",R"CSS(
    @media (width >= 700px) {
      @layer high { @font-face {font-family:Alias;src:url(wide.ttf)} }
    }
    Label {font-family:Alias}
    @media (width < 700px) {
      @font-face {font-family:Alias;src:url(narrow.ttf)}
    }
  )CSS");
  auto sheet=manager.load<assets::Stylesheet>("app://styles/media.css");
  REQUIRE(sheet->fonts.size()==2);
  CHECK(sheet->fonts[0].uri=="app://styles/wide.ttf");
  CHECK(sheet->fonts[1].uri=="app://styles/narrow.ttf");
  CHECK(sheet->fonts[0].layerOrdinal==0);
  CHECK(sheet->fonts[1].layerOrdinal==2);
  css::LayerRegistry wide,narrow;
  auto w=wide.append(sheet->styles,css::MediaEnvironment{{800,600}});
  auto n=narrow.append(sheet->styles,css::MediaEnvironment{{600,800}});
  REQUIRE(w.size()==2);REQUIRE(n.size()==2);
  CHECK(w[0].sourceOrdinal==sheet->fonts[0].layerOrdinal);
  CHECK(n[1].sourceOrdinal==sheet->fonts[1].layerOrdinal);
}

TEST_CASE("Package media imports activate child declarations and layer order on resize") {
  ResourceManager manager;assets::registerLoaders(manager);
  manager.vfs.mount("app://",std::make_shared<MemoryMount>());
  auto write=[&](std::string key,std::string_view text){manager.vfs.write(key,std::as_bytes(std::span(text)));};
  write("app://styles/main.css",R"CSS(
    @import "parts/responsive.css" layer(high) (width >= 700px);
    @layer low {#target{color:red}}
    @layer high {#target{color:blue}}
    #target{width:var(--import-size,15px);height:30px}
  )CSS");
  write("app://styles/parts/responsive.css",R"CSS(
    #target{padding:9px}
    @property --import-size {syntax:"<length>";inherits:false;initial-value:21px}
    @font-face {font-family:Alias;src:url(face.ttf)}
  )CSS");
  auto sheet=manager.load<assets::Stylesheet>("app://styles/main.css");
  REQUIRE(sheet->fonts.size()==1);
  CHECK(sheet->fonts[0].uri=="app://styles/parts/face.ttf");
  CHECK(sheet->fonts[0].layerOrdinal==2);
  ui::Context context;assets::bindStyles(context,manager);context.attachStyleSheet(sheet->uri);
  auto& panel=context.createElement<ui::Panel>();panel.setId("target");
  context.resize({800,600});context.layout();
  CHECK(panel.style().foreground==graphics::Color{255,0,0});CHECK(panel.style().padding.left==9.f);CHECK(panel.style().width==21.f);
  context.resize({600,800});context.layout();
  CHECK(panel.style().foreground==graphics::Color{0,0,255});CHECK(panel.style().padding.left!=9.f);CHECK(panel.style().width==15.f);
  context.resize({800,600});context.layout();
  CHECK(panel.style().foreground==graphics::Color{255,0,0});CHECK(panel.style().padding.left==9.f);CHECK(panel.style().width==21.f);
}

TEST_CASE("Package supports conditions exclude unavailable resources and preserve font ordinals") {
  ResourceManager manager;assets::registerLoaders(manager);
  manager.vfs.mount("app://",std::make_shared<MemoryMount>());
  auto write=[&](std::string key,std::string_view text){manager.vfs.write(key,std::as_bytes(std::span(text)));};
  write("app://styles/supports.css",R"CSS(
    @supports (display:grid) {
      @layer high;
      @font-face {unsupported-descriptor:bad}
      UnknownWidget{background-image:linear-gradient(red,blue)}
      #target{background-image:url(missing.png)}
    }
    @layer low{#target{color:red}} @layer high{#target{color:blue}}
    @supports (color:red) {
      @media (width >= 700px) {
        @font-face {font-family:Alias;src:url(wide.ttf)}
        @property --supported-size{syntax:"<length>";inherits:false;initial-value:21px}
        #target{padding:9px}
      }
      @media (width < 700px) {
        @font-face {font-family:Alias;src:url(narrow.ttf)}
      }
    }
    #target{width:var(--supported-size,15px);height:30px}
  )CSS");
  auto sheet=manager.load<assets::Stylesheet>("app://styles/supports.css");
  CHECK(sheet->images.empty());REQUIRE(sheet->fonts.size()==2);
  CHECK(sheet->fonts[0].uri=="app://styles/wide.ttf");CHECK(sheet->fonts[0].layerOrdinal==5);
  CHECK(sheet->fonts[1].uri=="app://styles/narrow.ttf");CHECK(sheet->fonts[1].layerOrdinal==8);
  ui::Context context;assets::bindStyles(context,manager);context.attachStyleSheet(sheet->uri);
  auto& panel=context.createElement<ui::Panel>();panel.setId("target");
  context.resize({800,600});context.layout();
  CHECK(panel.style().foreground==graphics::Color{0,0,255});
  CHECK(panel.style().width==21.f);CHECK(panel.style().padding.left==9.f);
  context.resize({600,800});context.layout();
  CHECK(panel.style().width==15.f);CHECK(panel.style().padding.left!=9.f);
  context.resize({800,600});context.layout();CHECK(panel.style().width==21.f);
}

TEST_CASE("Package feature-conditioned imports skip absent children and activate resources on resize") {
  ResourceManager manager;assets::registerLoaders(manager);
  manager.vfs.mount("app://",std::make_shared<MemoryMount>());
  auto write=[&](std::string key,std::string_view text){manager.vfs.write(key,std::as_bytes(std::span(text)));};
  write("app://styles/main.css",R"CSS(
    @import "absent.css" layer(low) supports(forced-color-adjust:bogus);
    @import "parts/active.css" layer(high) supports((background-image:url(unavailable.png)) and selector(Panel) and (forced-color-adjust:preserve-parent-color)) (width >= 700px);
    @layer low{#target{color:red}} @layer high{#target{color:blue}}
    #target{width:var(--import-size,15px);height:30px}
  )CSS");
  write("app://styles/parts/active.css",R"CSS(
    #target{padding:9px}
    @property --import-size{syntax:"<length>";inherits:false;initial-value:21px}
    @font-face {font-family:Alias;src:url(face.ttf)}
  )CSS");
  auto sheet=manager.load<assets::Stylesheet>("app://styles/main.css");
  REQUIRE(sheet->imports.size()==1);
  CHECK(manager.state("app://styles/absent.css",typeid(assets::Stylesheet))==ResourceState::Unloaded);
  CHECK(manager.state("app://styles/unavailable.png",typeid(graphics::ImageData))==ResourceState::Unloaded);
  REQUIRE(sheet->fonts.size()==1);CHECK(sheet->fonts[0].uri=="app://styles/parts/face.ttf");
  CHECK(sheet->fonts[0].layerOrdinal==2);
  ui::Context context;assets::bindStyles(context,manager);context.attachStyleSheet(sheet->uri);
  auto& panel=context.createElement<ui::Panel>();panel.setId("target");
  context.resize({800,600});context.layout();
  CHECK(panel.style().foreground==graphics::Color{255,0,0});CHECK(panel.style().padding.left==9.f);CHECK(panel.style().width==21.f);
  context.resize({600,800});context.layout();
  CHECK(panel.style().foreground==graphics::Color{0,0,255});CHECK(panel.style().width==15.f);
  context.resize({800,600});context.layout();CHECK(panel.style().width==21.f);
}
