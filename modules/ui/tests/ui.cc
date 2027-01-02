#include <ladybyte/ui.h>
#include <ladybyte/css.h>
#include <ladybyte/ui/menu/menu_bar.h>
#include <ladybyte/ui/detail/font_metrics.h>
#include <ladybyte/ui/detail/zero_text_projection.h>
#include <ladybyte/ui/detail/rich_css.h>
#include <ladybyte/ui/detail/system_colors.h>
#include <ladybyte/ui/detail/forced_colors.h>
#include "../src/forced_palette_access.h"
#include <ladybyte/ui/detail/registered_css.h>

#include <catch2/catch_test_macros.hpp>
using namespace ladybyte;

TEST_CASE("Forced color adjustment is computed and inherited before renderer activation","[css]") {
  using namespace ui;using namespace ui::detail;
  using A=ForcedColorAdjust;
  Context c;auto& root=c.createElement<Panel>();auto& leaf=root.createElement<Panel>();
  auto& inner=leaf.createElement<Panel>();leaf.setId("leaf");inner.setId("inner");
  c.setStyleSheet(R"CSS(
    :root{forced-color-adjust:none}
    @layer base{#leaf{forced-color-adjust:preserve-parent-color}}
    @layer top{#leaf{forced-color-adjust:auto;forced-color-adjust:revert-layer}}
    #inner{color:red;background:blue}
  )CSS");
  CHECK(root.style().forcedColorAdjust==A::None);
  CHECK(leaf.style().forcedColorAdjust==A::PreserveParentColor);
  CHECK(inner.style().forcedColorAdjust==A::PreserveParentColor);
  CHECK(inner.style().foreground==graphics::Color{255,0,0});
  CHECK(inner.style().background==graphics::Color{0,0,255});
  leaf.setCss("forced-color-adjust: AUTO");CHECK(inner.style().forcedColorAdjust==A::Auto);
  leaf.setCss("forced-color-adjust:inherit");CHECK(inner.style().forcedColorAdjust==A::None);
  leaf.setCss("forced-color-adjust:initial");CHECK(inner.style().forcedColorAdjust==A::Auto);
  leaf.setCss("forced-color-adjust:unset");CHECK(inner.style().forcedColorAdjust==A::None);
  leaf.setCss("forced-color-adjust:revert");CHECK(inner.style().forcedColorAdjust==A::None);
  leaf.setCss("--mode:preserve-parent-color;forced-color-adjust:var(--mode)");
  CHECK(inner.style().forcedColorAdjust==A::PreserveParentColor);
  leaf.setCss("forced-color-adjust:var(--missing)");CHECK(inner.style().forcedColorAdjust==A::None);
  leaf.setCss("forced-color-adjust:var(--bad, 42)");CHECK(inner.style().forcedColorAdjust==A::None);
  leaf.setCss("forced-color-adjust:none;all:initial");CHECK(leaf.style().forcedColorAdjust==A::Auto);
  for(auto invalid:{"auto none","42","inherit auto","preserve","\"none\"","auto()"}) {
    CHECK_THROWS_AS(leaf.setCss(std::string("forced-color-adjust:")+invalid),std::invalid_argument);
    CHECK(leaf.style().forcedColorAdjust==A::Auto);
  }
  // Portable Apple is conservative; SDL implements the property even
  // when the host does not activate forced colors.
  CHECK_FALSE(basicSupportsEnvironment().declaration("forced-color-adjust","none"));
  CHECK(sdlSupportsEnvironment().declaration("forced-color-adjust","none"));
  using RT=core::RichText;using Tag=core::InlineTag;
  auto span=[](std::string id,std::string css,RT content) {
    return RT::mark(Tag::Span,std::move(content),{{"id",std::move(id)},{"style",std::move(css)}});
  };
  auto rich=span("outer","forced-color-adjust:none;color:blue",RT::join(
    span("child","",RT::text("Inherited")),
    span("preserve","forced-color-adjust:preserve-parent-color",RT::text("Preserve")),
    span("reset","forced-color-adjust:initial",RT::text("Auto"))));
  RichFontBase base{16};base.forcedColorAdjust=A::Auto;
  auto colors=std::make_shared<RichColorStates>();
  auto runs=rich.runs(true,richCssResolver(base,{},{},colors));
  auto state=[&](std::string_view id) {
    auto it=std::ranges::find_if(*colors,[&](const auto& pair){return pair.first->attribute("id")==id;});
    REQUIRE(it!=colors->end());return it->second.forcedColorAdjust;
  };
  CHECK(state("outer")==A::None);CHECK(state("child")==A::None);
  CHECK(state("preserve")==A::PreserveParentColor);CHECK(state("reset")==A::Auto);
  CHECK(runs.size()>0);
}

TEST_CASE("Forced palette used-color projection preserves author values and semantic pairs","[css]") {
  using namespace ui::detail;using graphics::Color;
  using A=ForcedColorAdjust;using C=SystemColor;using K=ForcedInkKind;
  ForcedPalette p;
  CHECK_FALSE(p.complete());CHECK_FALSE(p.canvasDark());
  const Color arbitrary{100,30,50,128};
  CHECK_FALSE(forcedInk(p,A::Auto,arbitrary,{},K::Canvas));
  for(std::size_t i=0;i<ForcedPalette::size;++i)p.set(static_cast<C>(i),Color{static_cast<std::uint8_t>(i+1),0,0});
  p.set(C::Canvas,Color{255,255,255});p.set(C::CanvasText,Color{0,0,0});
  CHECK(p.complete());CHECK(p.canvasDark()==false);
  p.set(C::Canvas,Color{0,0,0});CHECK(p.canvasDark()==true);
  p.set(C::Canvas,Color{128,128,128});CHECK_FALSE(p.canvasDark());
  p.set(C::Canvas,Color{0,0,0,100});CHECK_FALSE(p.complete());
  CHECK_FALSE(p.canvasDark());p.set(C::Canvas,Color{255,255,255});
  auto ink=forcedInk(p,A::Auto,arbitrary,{},K::Button);REQUIRE(ink);
  CHECK(ink->role==C::ButtonText);CHECK(ink->color==p.get(C::ButtonText));
  auto backdrop=forcedBackground(p,A::Auto,arbitrary,{},*ink);REQUIRE(backdrop);
  CHECK(backdrop->role==C::ButtonFace);CHECK(backdrop->color.alpha==128);
  CHECK(backdrop->color.red==p.get(C::ButtonFace)->red);
  auto transparent=forcedBackground(p,A::Auto,Color{0,0,0,0},{},*ink);
  REQUIRE(transparent);CHECK(transparent->color.alpha==0);
  auto inherited=forcedInk(p,A::Auto,arbitrary,{},K::Canvas,true,ink);
  CHECK(inherited==ink);
  auto explicitRole=forcedInk(p,A::Auto,arbitrary,C::LinkText,K::Canvas,true,ink);
  REQUIRE(explicitRole);CHECK(explicitRole->role==C::LinkText);
  auto optout=forcedInk(p,A::None,arbitrary,{},K::Canvas,true,ink);
  REQUIRE(optout);CHECK(optout->color==arbitrary);CHECK_FALSE(optout->role);
  CHECK(forcedBackground(p,A::None,arbitrary,{},*ink)->color==arbitrary);
  CHECK(forcedInk(p,A::PreserveParentColor,arbitrary,{},K::Canvas,true,ink)==ink);
  CHECK(forcedInk(p,A::PreserveParentColor,arbitrary,{},K::Canvas,false,ink)==optout);
  CHECK(forcedInk(p,A::None,arbitrary,C::LinkText,K::Canvas)==explicitRole);
  const auto disabled=forcedInk(p,A::Auto,arbitrary,{},K::Disabled);
  REQUIRE(disabled);CHECK(disabled->role==C::GrayText);
  CHECK(forcedBackground(p,A::Auto,arbitrary,{},*disabled,K::Field)->role==C::Field);
  CHECK(forceBackgroundRole(C::HighlightText)==C::Highlight);
  CHECK(forceBackgroundRole(C::Canvas)==C::CanvasText);
  CHECK(forceBackgroundRole(C::AccentColor)==C::AccentColorText);
  CHECK(forceBackgroundRole(C::VisitedText)==C::Canvas);
  CHECK(arbitrary==Color{100,30,50,128});
}

TEST_CASE("Explicit system color roles survive ordinary cascade without changing author colors","[css]") {
  using namespace ui;using C=detail::SystemColor;
  Context c;auto& root=c.createElement<Panel>();auto& child=root.createElement<Panel>();
  root.setCss("color:CanvasText;background:Canvas;border:2px solid ButtonBorder");
  child.setCss("color:inherit;background:Field;outline:1px solid Highlight");
  const auto parent=root.style(),inherited=child.style();
  CHECK(parent.foregroundComputedSystem==C::CanvasText);
  CHECK(parent.backgroundComputedSystem==C::Canvas);
  CHECK(parent.frame.sides[0].computedSystem==C::ButtonBorder);
  CHECK(inherited.foregroundComputedSystem==C::CanvasText);
  CHECK(inherited.foregroundInherits);
  CHECK(inherited.foreground==parent.foreground);
  CHECK(inherited.backgroundComputedSystem==C::Field);
  CHECK(inherited.frame.outline.computedSystem==C::Highlight);
  child.setCss("color:currentColor;background-color:inherit");
  CHECK(child.style().foregroundComputedSystem==C::CanvasText);
  CHECK(child.style().backgroundComputedSystem==C::Canvas);
  child.setCss("color:rgb(32,39,52);background:color-mix(in srgb,Canvas,Canvas)");
  CHECK_FALSE(child.style().foregroundComputedSystem);
  CHECK_FALSE(child.style().foregroundInherits);
  CHECK_FALSE(child.style().backgroundComputedSystem);
  child.setCss("border:2px solid ButtonBorder;border-top-color:red;outline:1px solid FieldText;outline-color:blue");
  CHECK_FALSE(child.style().frame.sides[0].computedSystem);
  CHECK(child.style().frame.sides[1].computedSystem==C::ButtonBorder);
  CHECK_FALSE(child.style().frame.outline.computedSystem);
}

TEST_CASE("Injected palette changes actual SDL ordinary fill and glyph paint while author opt-outs survive","[css]") {
  using namespace ui;using namespace ui::detail;
  using graphics::Color;using C=SystemColor;
  Context c;c.resize({640,480});
  auto& root=c.createElement<Panel>();root.setId("root");
  auto& normal=root.createElement<Label>("Normal");normal.setId("normal");
  auto& optout=root.createElement<Label>("Optout");optout.setId("optout");
  auto& preserve=root.createElement<Label>("Preserve");preserve.setId("preserve");
  auto& system=root.createElement<Label>("System");system.setId("system");
  c.setStyleSheet(R"CSS(
    #root{color:#c8141e;background:#0ac81e;width:200px;height:200px}
    #optout{forced-color-adjust:none;background:#15304a}
    #preserve{forced-color-adjust:preserve-parent-color;background:#213243}
    #system{forced-color-adjust:none;color:LinkText;background:Canvas}
    @media (forced-colors:active){#root{width:333px}}
  )CSS");
  const Color authorInk{200,20,30},authorFill{10,200,30},canvas{12,34,56},canvasInk{221,232,243},link{100,140,220};
  CHECK(root.style().foreground==authorInk);CHECK(root.style().background==authorFill);
  const auto initialSystem=system.style().foreground;
  auto palette=std::make_shared<ForcedPalette>();
  CHECK_FALSE(ForcedPaletteAccess::setForTesting(c,palette));
  for(std::size_t i=0;i<ForcedPalette::size;++i)palette->set(static_cast<C>(i),Color{static_cast<std::uint8_t>(i+1),0,0});
  palette->set(C::Canvas,canvas);palette->set(C::CanvasText,canvasInk);palette->set(C::LinkText,link);
  REQUIRE(ForcedPaletteAccess::setForTesting(c,palette));c.layout();
  CHECK(root.style().foreground==canvasInk);CHECK(root.style().background==canvas);
  CHECK(root.style().width==200.f); // partial paint path is not a global forced mode
  CHECK(normal.style().foreground==canvasInk);CHECK(normal.style().forcedUsedInkRole==C::CanvasText);
  CHECK(optout.style().foreground==authorInk);CHECK(optout.style().background==Color{21,48,74});
  CHECK(preserve.style().foreground==canvasInk);CHECK(preserve.style().background==Color{33,50,67});
  CHECK(system.style().foreground==link);CHECK(system.style().background==canvas);
  graphics::DisplayList paints;graphics::Canvas viewport(paints);c.paint(viewport);
  bool surface=false,normalText=false,authorText=false,linkText=false;
  std::string observed;unsigned count=0;
  for(const auto& command:paints.commands()) {
    if(auto r=std::get_if<graphics::DrawRect>(&command);r&&r->paint.color==canvas)surface=true;
    if(auto g=std::get_if<graphics::DrawGlyphRun>(&command)) {
      const auto ink=g->run.foreground.value_or(inlineColor(g->color));
      ++count;observed+=std::to_string(ink.red)+","+std::to_string(ink.green)+","+std::to_string(ink.blue)+"; ";
      normalText|=ink==inlineColor(canvasInk);
      authorText|=ink==inlineColor(authorInk);
      linkText|=ink==inlineColor(link);
    }
  }
  INFO("Glyph count: "<<count<<"; colors: "<<observed);
  CAPTURE(normal.bounds().width,normal.bounds().height,optout.bounds().height,system.bounds().height);
  CHECK(surface);CHECK(normalText);CHECK(authorText);CHECK(linkText);
  REQUIRE(ForcedPaletteAccess::setForTesting(c,{}));c.layout();
  CHECK(root.style().foreground==authorInk);CHECK(root.style().background==authorFill);
  CHECK(system.style().foreground==initialSystem);
  CHECK_FALSE(root.style().forcedUsedInkRole);
}

TEST_CASE("Actual host palette drives ordinary rich and pseudo media cascades together","[css]") {
  using namespace ui;using namespace ui::detail;
  using graphics::Color;using C=SystemColor;
  Context c;c.resize({640,480});
  auto& root=c.createElement<Panel>();root.setId("scene");
  auto& rich=root.createElement<P>();rich.setId("rich");
  rich.setRichText(core::RichText::mark(core::InlineTag::Span,core::RichText::text("Host")));
  auto& opt=root.createElement<Label>("Optout");opt.setId("opt");
  c.setStyleSheet(R"CSS(
    #scene{color:#c8141e;background:#0ac81e;width:200px;height:200px}
    #opt{forced-color-adjust:none;color-scheme:light dark;color:light-dark(#14283c,#5a7896)}
    #rich Span{font-size:17px;color:#010203}
    @supports (forced-color-adjust:none) {
      @media (forced-colors:active) {
        @layer active{#scene{border-radius:8px}}
        #rich Span{font-size:23px;color:LinkText}
        Panel#scene::before{content:"";width:12px;height:7px;background-color:Highlight}
      }
    }
    @supports not (forced-color-adjust:auto) {#scene{width:999px}}
    @supports (forced-color-adjust:bogus) {#scene{width:998px}}
    @media (forced-colors:active) and (prefers-contrast:custom){#scene{width:333px}}
    @media (forced-colors:active) and (prefers-color-scheme:dark){#scene{height:250px}}
  )CSS");
  auto painted=[&](float size,core::InlineColor color){
    graphics::DisplayList paints;graphics::Canvas canvas(paints);c.paint(canvas);
    return std::ranges::any_of(paints.commands(),[&](const auto& command){
      const auto* glyph=std::get_if<graphics::DrawGlyphRun>(&command);
      return glyph&&glyph->run.foreground==color&&glyph->run.fontSize==size;
    });
  };
  c.layout();
  CHECK(root.style().width==200.f);CHECK(root.style().height==200.f);
  CHECK_FALSE(root.style().generatedText[0].present);
  CHECK(painted(17,{1,2,3,255}));
  const auto originalOpt=opt.style().foreground;
  auto palette=std::make_shared<ForcedPalette>();
  CHECK_FALSE(ForcedPaletteAccess::setFromHost(c,palette));
  for(std::size_t i=0;i<ForcedPalette::size;++i)palette->set(static_cast<C>(i),Color{static_cast<std::uint8_t>(i+1),0,0});
  const Color canvas{12,34,56},ink{221,232,243},link{100,140,220},mark{60,100,140};
  palette->set(C::Canvas,canvas);palette->set(C::CanvasText,ink);palette->set(C::LinkText,link);palette->set(C::Highlight,mark);
  palette->contrast=css::MediaContrast::Custom;
  REQUIRE(ForcedPaletteAccess::setFromHost(c,palette));c.layout();
  CHECK(root.style().width==333.f);CHECK(root.style().height==250.f);CHECK(root.style().radius==8.f);
  CHECK(root.style().foreground==ink);CHECK(root.style().background==canvas);
  CHECK(root.style().generatedText[0].present);CHECK(root.style().generatedText[0].width==12.f);
  CHECK(root.style().generatedText[0].background==mark);
  CHECK(opt.style().foreground==Color{90,120,150});
  CHECK(painted(23,inlineColor(link)));
  auto next=std::make_shared<ForcedPalette>(*palette);
  next->set(C::Canvas,{255,255,255});next->set(C::LinkText,{30,40,50});
  next->contrast=css::MediaContrast::More;
  REQUIRE(ForcedPaletteAccess::setFromHost(c,next));c.layout();
  CHECK(root.style().width==200.f);CHECK(root.style().height==200.f);
  CHECK(root.style().background==Color{255,255,255});
  CHECK(opt.style().foreground==Color{20,40,60});
  CHECK(painted(23,{30,40,50,255}));
  REQUIRE(ForcedPaletteAccess::setFromHost(c,{}));c.layout();
  CHECK(root.style().width==200.f);CHECK(root.style().height==200.f);
  CHECK(root.style().radius==0.f);CHECK_FALSE(root.style().generatedText[0].present);
  CHECK(root.style().foreground==Color{200,20,30});CHECK(root.style().background==Color{10,200,30});
  CHECK(opt.style().foreground==originalOpt);
  CHECK(painted(17,{1,2,3,255}));
}

TEST_CASE("Forced ordinary controls keep semantic ink and surface despite inherited author color","[css]") {
  using namespace ui;using namespace ui::detail;
  using graphics::Color;using C=SystemColor;
  Context c;c.resize({640,480});c.setTheme(MaterialTheme("light"));
  auto& root=c.createElement<Panel>();root.setCss("color:#c8141e");
  auto& button=root.createElement<Button>("Button");
  auto& disabled=root.createElement<Button>("Disabled");disabled.setEnabled(false);
  auto& field=root.createElement<TextInput>();field.setCss("color:inherit;background-color:rgba(20,30,40,.5)");
  auto& system=root.createElement<Button>("System");system.setCss("color:LinkText;background-color:red");
  auto& explicitFill=root.createElement<Button>("Explicit");explicitFill.setCss("background-color:Field");
  auto& opt=root.createElement<Button>("Opt");opt.setCss("color:inherit;forced-color-adjust:none;background-color:red");
  auto& preserve=root.createElement<Button>("Preserve");preserve.setCss("color:inherit;forced-color-adjust:preserve-parent-color;background-color:red");
  auto& parent=root.createElement<Panel>();parent.setCss("color:LinkText");
  auto& inherited=parent.createElement<Button>("Inherited system");inherited.setCss("color:inherit;background-color:red");
  button.setCss("color:inherit;background-color:red");
  disabled.setCss("color:inherit;background-color:red");
  auto palette=std::make_shared<ForcedPalette>();
  for(std::size_t n=0;n<ForcedPalette::size;++n)
    palette->set(static_cast<C>(n),Color{static_cast<std::uint8_t>(n+1),31,71});
  REQUIRE(ForcedPaletteAccess::setForTesting(c,palette));c.layout();
  CHECK(button.style().foreground==palette->get(C::ButtonText));
  CHECK(button.style().background==palette->get(C::ButtonFace));
  CHECK(disabled.style().foreground==palette->get(C::GrayText));
  CHECK(disabled.style().background==palette->get(C::ButtonFace));
  CHECK(field.style().foreground==palette->get(C::FieldText));
  auto translucent=*palette->get(C::Field);translucent.alpha=128;
  CHECK(field.style().background==translucent);
  CHECK(system.style().foreground==palette->get(C::LinkText));
  CHECK(system.style().background==palette->get(C::ButtonFace));
  CHECK(explicitFill.style().background==palette->get(C::Field));
  CHECK(opt.style().foreground==Color{200,20,30});CHECK(opt.style().background==Color{255,0,0});
  CHECK(preserve.style().foreground==palette->get(C::CanvasText));CHECK(preserve.style().background==Color{255,0,0});
  CHECK(inherited.style().foreground==palette->get(C::LinkText));
  CHECK(inherited.style().background==palette->get(C::ButtonFace));
  graphics::DisplayList paints;graphics::Canvas viewport(paints);button.paint(viewport);
  bool fill=false,ink=false;
  for(const auto& command:paints.commands()) {
    if(auto r=std::get_if<graphics::DrawRect>(&command);r&&r->paint.color==palette->get(C::ButtonFace))fill=true;
    if(auto r=std::get_if<graphics::DrawPath>(&command);r&&r->paint.color==palette->get(C::ButtonFace))fill=true;
    if(auto g=std::get_if<graphics::DrawGlyphRun>(&command))
      ink|=g->run.foreground.value_or(inlineColor(g->color))==inlineColor(*palette->get(C::ButtonText));
  }
  CHECK(fill);CHECK(ink);
  REQUIRE(ForcedPaletteAccess::setForTesting(c,{}));c.layout();
  CHECK(button.style().foreground==Color{200,20,30});CHECK(button.style().background==Color{255,0,0});
}

TEST_CASE("Forced palette paints each border and native focus ring without changing geometry","[css]") {
  using namespace ui;using namespace ui::detail;
  using graphics::Color;using C=SystemColor;
  Context c;c.resize({640,480});
  c.setTheme(MaterialTheme("light"));
  auto& root=c.createElement<Panel>();
  auto& button=root.createElement<Button>("Focus");
  auto& styled=root.createElement<Button>("Styled");
  styled.setCss("border:2px solid red;border-right:3px dashed currentColor;"
    "border-bottom-color:AccentColor;outline:1px dotted LinkText;outline-offset:3px;border-radius:4px");
  const auto ordinary=styled.style();
  auto palette=std::make_shared<ForcedPalette>();
  for(std::size_t i=0;i<ForcedPalette::size;++i)palette->set(static_cast<C>(i),Color{static_cast<std::uint8_t>(i+1),31,71});
  palette->set(C::Canvas,{240,240,240});palette->set(C::CanvasText,{18,19,20});
  palette->set(C::ButtonFace,{220,221,222});palette->set(C::ButtonText,{21,22,23});
  palette->set(C::FieldText,{61,62,63});
  palette->set(C::ButtonBorder,{90,91,92});palette->set(C::Highlight,{12,101,88});
  palette->set(C::AccentColor,{85,11,101});palette->set(C::LinkText,{23,70,130});
  REQUIRE(ForcedPaletteAccess::setForTesting(c,palette));c.layout();
  REQUIRE(button.requestFocus());c.layout();
  auto focus=button.style();CHECK(focus.frame.outline.width==2);
  CHECK(focus.frame.outline.color==palette->get(C::Highlight));
  const auto frame=styled.style();
  CHECK(frame.borderWidth==ordinary.borderWidth);CHECK(frame.radius==ordinary.radius);
  CHECK(frame.frame.sides[1].width==ordinary.frame.sides[1].width);
  CHECK(frame.frame.sides[1].style==BorderStyle::Dashed);
  CHECK(frame.frame.offset==ordinary.frame.offset);
  CHECK(frame.border==palette->get(C::ButtonBorder));
  CHECK(frame.frame.sides[1].currentColor);
  CHECK(frame.foreground==palette->get(C::ButtonText));
  CHECK(frame.frame.sides[2].color==palette->get(C::AccentColor));
  CHECK(frame.frame.outline.color==palette->get(C::LinkText));
  auto paints=[&](Element& element) {
    graphics::DisplayList l;graphics::Canvas recorder(l);element.paint(recorder);return l;
  };
  auto has=[&](const graphics::DisplayList& l,Color wanted,bool stroke=false) {
    for(const auto& cmd:l.commands()) {
      const graphics::Paint* p=nullptr;
      if(auto d=std::get_if<graphics::DrawRect>(&cmd))p=&d->paint;
      if(auto d=std::get_if<graphics::DrawPath>(&cmd))p=&d->paint;
      if(auto d=std::get_if<graphics::DrawEllipse>(&cmd))p=&d->paint;
      if(p&&p->color==wanted&&(!stroke||p->style==graphics::PaintStyle::Stroke))return true;
    }
    return false;
  };
  auto rendered=paints(styled);
  CHECK(has(rendered,*palette->get(C::ButtonBorder)));
  CHECK(has(rendered,*palette->get(C::ButtonText),true));
  CHECK(has(rendered,*palette->get(C::AccentColor)));
  CHECK(has(rendered,*palette->get(C::LinkText),true));
  CHECK(has(paints(button),*palette->get(C::Highlight),true));
  // Swap the complete palette while focus and viewport stay unchanged.
  auto replacement=std::make_shared<ForcedPalette>(*palette);
  replacement->set(C::Canvas,{10,11,12});replacement->set(C::CanvasText,{240,241,242});
  replacement->set(C::ButtonText,{241,221,201});replacement->set(C::ButtonBorder,{100,210,220});
  replacement->set(C::Highlight,{221,190,10});
  const auto viewport=c.viewport();
  REQUIRE(ForcedPaletteAccess::setForTesting(c,replacement));c.layout();
  CHECK(c.viewport()==viewport);CHECK(button.focusVisible());
  CHECK(styled.style().border==replacement->get(C::ButtonBorder));
  CHECK(has(paints(button),*replacement->get(C::Highlight),true));
  CHECK_FALSE(has(paints(button),*palette->get(C::Highlight),true));
  styled.setCss("forced-color-adjust:none;border:2px solid red;outline:1px dotted blue");
  c.layout();CHECK(styled.style().border==Color{255,0,0});
  CHECK(styled.style().frame.outline.color==Color{0,0,255});
  CHECK(has(paints(styled),Color{255,0,0}));CHECK(has(paints(styled),Color{0,0,255},true));
  REQUIRE(ForcedPaletteAccess::setForTesting(c,{}));c.layout();
  CHECK(button.style().frame.outline.color==materialTokens("light").primary);
  CHECK(c.viewport()==viewport);
}

TEST_CASE("Forced palette uses distinct toggle and range paint roles in legacy and token themes","[css]") {
  using namespace ui;using namespace ui::detail;
  using graphics::Color;using C=SystemColor;
  Context c;c.resize({640,480});auto& root=c.createElement<Panel>();
  auto& checkbox=root.createElement<CheckBox>("Checked",true);
  auto& toggle=root.createElement<Switch>("On",true);
  auto& slider=root.createElement<Slider>();slider.setValue(50);
  auto& progress=root.createElement<ProgressBar>();progress.setValue(50);
  auto& field=root.createElement<TextInput>();field.setPlaceholder("Hint");
  auto palette=std::make_shared<ForcedPalette>();
  for(std::size_t i=0;i<ForcedPalette::size;++i)palette->set(static_cast<C>(i),Color{static_cast<std::uint8_t>(i+1),44,81});
  const Color active{80,90,100},onActive{201,211,221},border{150,160,170},gray{38,45,57};
  palette->set(C::Highlight,active);palette->set(C::HighlightText,onActive);
  palette->set(C::ButtonBorder,border);palette->set(C::GrayText,gray);
  REQUIRE(ForcedPaletteAccess::setForTesting(c,palette));
  auto has=[&](Element& element,Color color) {
    graphics::DisplayList list;graphics::Canvas canvas(list);element.paint(canvas);
    return std::ranges::any_of(list.commands(),[&](const auto& cmd) {
      if(auto d=std::get_if<graphics::DrawRect>(&cmd))return d->paint.color==color;
      if(auto d=std::get_if<graphics::DrawPath>(&cmd))return d->paint.color==color;
      if(auto d=std::get_if<graphics::DrawEllipse>(&cmd))return d->paint.color==color;
      return false;
    });
  };
  for(bool token:{false,true}) {
    if(token)c.setTheme(MaterialTheme("light"));else c.setTheme(Theme{});
    c.layout();
    CHECK(checkbox.style().foreground==palette->get(C::ButtonText));
    CHECK(field.style().foreground==palette->get(C::FieldText));
    CHECK(field.style().placeholder==gray);
    CHECK(has(checkbox,active));CHECK(has(checkbox,onActive));
    CHECK(has(toggle,active));CHECK(has(toggle,onActive));
    CHECK(has(slider,border));CHECK(has(slider,active));
    CHECK(has(progress,border));CHECK(has(progress,active));
    progress.setIndeterminate(true);CHECK(has(progress,active));progress.setIndeterminate(false);
    checkbox.setEnabled(false);c.layout();CHECK(has(checkbox,gray));CHECK_FALSE(has(checkbox,active));
    checkbox.setEnabled(true);
  }
  checkbox.setCss("forced-color-adjust:none");c.layout();CHECK_FALSE(has(checkbox,active));
  CHECK(checkbox.style().widgetTheme->indicator==materialTokens("light").primary);
  REQUIRE(ForcedPaletteAccess::setForTesting(c,{}));c.layout();
  CHECK_FALSE(has(toggle,active));CHECK_FALSE(has(slider,active));
}

TEST_CASE("Forced editor selection paints paired highlight ink only inside selected glyph clips","[css]") {
  using namespace ui;using namespace ui::detail;
  using graphics::Color;using C=SystemColor;
  Context c;c.resize({400,250});auto& root=c.createElement<Panel>();
  auto& input=root.createElement<TextInput>();input.setValue("ABCDE");
  input.setCss("width:180px;color:#0f2233");
  auto palette=std::make_shared<ForcedPalette>();
  for(std::size_t n=0;n<ForcedPalette::size;++n)palette->set(static_cast<C>(n),Color{static_cast<std::uint8_t>(n+1),31,71});
  const Color highlight{45,95,160},onHighlight{255,240,230},fieldInk{15,45,75},author{15,34,51};
  palette->set(C::FieldText,fieldInk);palette->set(C::Highlight,highlight);palette->set(C::HighlightText,onHighlight);
  REQUIRE(ForcedPaletteAccess::setForTesting(c,palette));c.layout();
  REQUIRE(input.requestFocus());input.select(1,3);c.layout();
  auto record=[&]() {graphics::DisplayList l;graphics::Canvas canvas(l);input.paint(canvas);return l;};
  auto checkColors=[&](const graphics::DisplayList& l,Color selectedColor,Color ordinaryColor) {
    bool fill=false,ordinary=false,selected=false;
    float clip=-1;
    for(const auto& cmd:l.commands()) {
      if(auto d=std::get_if<graphics::DrawRect>(&cmd);d&&d->paint.color==highlight&&
         d->rect.width>1&&d->rect.width<input.bounds().width)fill=true;
      if(auto r=std::get_if<graphics::ClipRect>(&cmd))clip=r->rect.width;
      if(auto g=std::get_if<graphics::DrawGlyphRun>(&cmd)) {
        const auto ink=g->run.foreground.value_or(inlineColor(g->color));
        if(ink==inlineColor(ordinaryColor))ordinary=true;
        if(ink==inlineColor(selectedColor)) {
          selected=true;CHECK(clip>0);CHECK(clip<input.bounds().width);
        }
      }
    }
    CHECK(fill);CHECK(ordinary);CHECK(selected);
  };
  checkColors(record(),onHighlight,fieldInk);
  input.select(2,2);c.layout();
  auto hasInk=[](const graphics::DisplayList& l,Color color) {
    return std::ranges::any_of(l.commands(),[&](const auto& cmd) {
      auto g=std::get_if<graphics::DrawGlyphRun>(&cmd);
      return g&&g->run.foreground.value_or(inlineColor(g->color))==inlineColor(color);
    });
  };
  CHECK_FALSE(hasInk(record(),onHighlight));CHECK(hasInk(record(),fieldInk));
  input.setReadOnly(true);input.select(0,2);c.layout();
  checkColors(record(),onHighlight,fieldInk);
  input.setCss("width:180px;color:#0f2233;forced-color-adjust:none");c.layout();
  auto opted=record();CHECK(hasInk(opted,author));CHECK_FALSE(hasInk(opted,onHighlight));
  REQUIRE(ForcedPaletteAccess::setForTesting(c,{}));c.layout();
  CHECK(hasInk(record(),author));
}

TEST_CASE("Forced popup options retain distinct normal highlighted and disabled text palettes","[css]") {
  using namespace ui;using namespace ui::detail;
  using graphics::Color;using C=SystemColor;
  Context c;c.resize({420,420});auto& root=c.createElement<Panel>();
  auto& combo=root.createElement<ComboBox>();
  combo.setOptions({Option("First"),Option("Disabled").disabled(),Option("Third")});
  auto& input=root.createElement<TextInput>();
  input.setSuggestions(Datalist({Option("Suggest"),Option("Inactive").disabled(),Option("Other")}));
  input.setValue("free");
  auto palette=std::make_shared<ForcedPalette>();
  for(std::size_t n=0;n<ForcedPalette::size;++n)palette->set(static_cast<C>(n),Color{static_cast<std::uint8_t>(n+1),31,71});
  const Color field{230,235,240},fieldInk{15,45,75},highlight{45,95,160},onHighlight{255,240,230},gray{95,96,98};
  palette->set(C::Field,field);palette->set(C::FieldText,fieldInk);
  palette->set(C::Highlight,highlight);palette->set(C::HighlightText,onHighlight);palette->set(C::GrayText,gray);
  REQUIRE(ForcedPaletteAccess::setForTesting(c,palette));c.layout();
  auto display=[&](){graphics::DisplayList l;graphics::Canvas canvas(l);c.paint(canvas);return l;};
  auto hasFill=[](const graphics::DisplayList& l,Color color) {
    return std::ranges::any_of(l.commands(),[&](const auto& cmd) {
      auto r=std::get_if<graphics::DrawRect>(&cmd);return r&&r->paint.color==color;
    });
  };
  auto hasInk=[](const graphics::DisplayList& l,Color color) {
    return std::ranges::any_of(l.commands(),[&](const auto& cmd) {
      auto g=std::get_if<graphics::DrawGlyphRun>(&cmd);
      return g&&g->run.foreground.value_or(inlineColor(g->color))==inlineColor(color);
    });
  };
  auto check=[&](const graphics::DisplayList& l) {
    CHECK(hasFill(l,field));CHECK(hasFill(l,highlight));
    CHECK(hasInk(l,fieldInk));CHECK(hasInk(l,onHighlight));CHECK(hasInk(l,gray));
  };
  REQUIRE(combo.requestFocus());
  c.dispatchEvent(Input{Action::KeyDown,{},13});REQUIRE(combo.isOpen());
  check(display());
  combo.setCss("forced-color-adjust:none");c.layout();
  CHECK_FALSE(hasInk(display(),onHighlight));CHECK_FALSE(hasInk(display(),gray));
  c.dispatchEvent(Input{Action::KeyDown,{},27});CHECK_FALSE(combo.isOpen());
  REQUIRE(input.requestFocus());c.dispatchEvent(Input{Action::KeyDown,{},0x40000051});
  REQUIRE(input.suggestionsOpen());check(display());
  input.setCss("forced-color-adjust:none");c.layout();
  CHECK_FALSE(hasInk(display(),onHighlight));CHECK_FALSE(hasInk(display(),gray));
  CHECK(input.value()=="free");
  c.dispatchEvent(Input{Action::KeyDown,{},27});CHECK_FALSE(input.suggestionsOpen());
  REQUIRE(ForcedPaletteAccess::setForTesting(c,{}));c.layout();
  CHECK_FALSE(hasInk(display(),onHighlight));
}

TEST_CASE("Forced menu and picker popup surfaces use paired system roles without changing color data","[css]") {
  using namespace ui;using namespace ui::detail;
  using graphics::Color;using C=SystemColor;
  Context c;c.resize({640,480});
  auto& root=c.createElement<Panel>();
  auto& bar=root.createElement<MenuBar>();
  auto& menu=bar.addMenu("File");
  auto& checked=menu.addItem("Checked",MenuItemType::Checkable);checked.setChecked(true);
  menu.addItem("Disabled").setEnabled(false);menu.addSeparator();menu.addItem("Normal");
  auto& date=root.createElement<DatePicker>(std::chrono::year{2026}/12/15);
  auto& picker=root.createElement<ColorPicker>(Color{255,0,0});
  auto palette=std::make_shared<ForcedPalette>();
  for(std::size_t n=0;n<ForcedPalette::size;++n)palette->set(static_cast<C>(n),Color{static_cast<std::uint8_t>(n+1),31,71});
  const Color canvasColor{230,235,240},canvasInk{17,26,38},field{215,220,225},fieldInk{15,45,75},
    highlight{45,95,160},onHighlight{255,240,230},gray{95,96,98},border{120,130,140};
  palette->set(C::Canvas,canvasColor);palette->set(C::CanvasText,canvasInk);
  palette->set(C::Field,field);palette->set(C::FieldText,fieldInk);
  palette->set(C::Highlight,highlight);palette->set(C::HighlightText,onHighlight);
  palette->set(C::GrayText,gray);palette->set(C::ButtonBorder,border);
  REQUIRE(ForcedPaletteAccess::setForTesting(c,palette));c.layout();
  auto display=[&](){graphics::DisplayList l;graphics::Canvas canvas(l);c.paint(canvas);return l;};
  auto hasFill=[](const graphics::DisplayList& l,Color color) {
    return std::ranges::any_of(l.commands(),[&](const auto& cmd) {
      auto r=std::get_if<graphics::DrawRect>(&cmd);return r&&r->paint.color==color;
    });
  };
  auto hasInk=[](const graphics::DisplayList& l,Color color) {
    return std::ranges::any_of(l.commands(),[&](const auto& cmd) {
      auto g=std::get_if<graphics::DrawGlyphRun>(&cmd);
      return g&&g->run.foreground.value_or(inlineColor(g->color))==inlineColor(color);
    });
  };
  const auto top=bar.bounds();
  const Vec2 tab{top.x+16,top.y+8};
  REQUIRE(c.dispatchEvent(Input{Action::Down,tab}));
  REQUIRE(c.dispatchEvent(Input{Action::Up,tab}));
  c.dispatchEvent(Input{Action::Move,{top.x+16,top.y+top.height+8}});
  auto menuPaint=display();
  CHECK(hasFill(menuPaint,canvasColor));CHECK(hasFill(menuPaint,highlight));CHECK(hasFill(menuPaint,border));
  CHECK(hasInk(menuPaint,canvasInk));CHECK(hasInk(menuPaint,onHighlight));CHECK(hasInk(menuPaint,gray));
  CHECK_THROWS_AS(bar.setCss("forced-color-adjust:auto"),std::invalid_argument);
  root.setCss("forced-color-adjust:none");c.layout();
  auto opted=display();CHECK_FALSE(hasInk(opted,onHighlight));CHECK_FALSE(hasInk(opted,gray));
  root.setCss("");c.layout();CHECK(hasInk(display(),onHighlight));
  c.dispatchEvent(Input{Action::KeyDown,{},27});
  REQUIRE(date.requestFocus());c.dispatchEvent(Input{Action::KeyDown,{},13});REQUIRE(date.isOpen());
  auto datePaint=display();
  CHECK(hasFill(datePaint,field));CHECK(hasFill(datePaint,highlight));CHECK(hasInk(datePaint,fieldInk));CHECK(hasInk(datePaint,onHighlight));
  date.setCss("forced-color-adjust:none");c.layout();
  CHECK_FALSE(hasInk(display(),onHighlight));
  date.setCss("");c.dispatchEvent(Input{Action::KeyDown,{},27});CHECK_FALSE(date.isOpen());
  REQUIRE(picker.requestFocus());c.dispatchEvent(Input{Action::KeyDown,{},13});REQUIRE(picker.isOpen());
  auto colorPaint=display();CHECK(hasFill(colorPaint,field));CHECK(hasFill(colorPaint,highlight));CHECK(hasFill(colorPaint,Color{255,0,0}));CHECK(hasFill(colorPaint,Color{0,255,255}));
  CHECK(picker.value()==Color{255,0,0});
  picker.setCss("forced-color-adjust:none");c.layout();CHECK_FALSE(hasFill(display(),highlight));CHECK(hasFill(display(),Color{0,255,255}));
  REQUIRE(ForcedPaletteAccess::setForTesting(c,{}));c.layout();
  CHECK(hasFill(display(),Color{255,0,0}));
}

TEST_CASE("Forced rich inline runs retain author colors and project distinct semantic ink","[css]") {
  using namespace ui;using namespace ui::detail;
  using graphics::Color;using C=SystemColor;using RT=core::RichText;using Tag=core::InlineTag;
  auto span=[](std::string id,std::string css,RT child) {
    return RT::mark(Tag::Span,std::move(child),{{"id",std::move(id)},{"style",std::move(css)}});
  };
  auto rich=RT::join(
    span("parent","color:#a12030;background-color:#f0b0c0",RT::join("Outer ",
      span("opt","forced-color-adjust:none",RT::text("Opt ")),
      span("preserve","forced-color-adjust:preserve-parent-color",RT::text("Preserve ")),
      span("nested","forced-color-adjust:none;color:#405060",RT::join("Custom ",
        span("reset","forced-color-adjust:auto",RT::text("Reset ")))))),
    RT::mark(Tag::A,RT::text("Link "),{{"href","#next"},{"id","link"}}),
    RT::mark(Tag::Mark,RT::text("Marked "),{{"id","mark"}}),
    span("system","color:FieldText;background-color:Field",RT::text("System")));
  auto palette=std::make_shared<ForcedPalette>();
  for(std::size_t n=0;n<ForcedPalette::size;++n)palette->set(static_cast<C>(n),Color{static_cast<std::uint8_t>(n+1),31,71});
  const Color canvasText{15,45,75},canvas{235,240,245},linkText{40,90,160},mark{255,240,120},markText{45,22,10},
    field{215,220,225},fieldText{60,70,80},buttonText{100,110,120};
  palette->set(C::CanvasText,canvasText);palette->set(C::Canvas,canvas);
  palette->set(C::LinkText,linkText);palette->set(C::Mark,mark);palette->set(C::MarkText,markText);
  palette->set(C::Field,field);palette->set(C::FieldText,fieldText);palette->set(C::ButtonText,buttonText);
  RichFontBase base{16};base.effectiveForeground=Color{17,18,19};base.foregroundValue=computedSrgb(base.effectiveForeground);
  base.forcedPalette=palette.get();base.hostUsedInk=ForcedPaintColor{canvasText,C::CanvasText};
  base.systemColors=[&](C role){return palette->get(role);};
  auto states=std::make_shared<RichColorStates>();
  auto runs=rich.runs(true,richCssResolver(base,{},{},states));
  auto state=[&](std::string_view id)->const RichComputedColors& {
    auto it=std::ranges::find_if(*states,[&](const auto& pair){return pair.first->attribute("id")==id;});
    REQUIRE(it!=states->end());return it->second;
  };
  CHECK(state("parent").authorForegroundPaint==Color{161,32,48});
  CHECK(state("opt").authorForegroundPaint==Color{161,32,48});
  CHECK(state("opt").usedInk->color==Color{161,32,48});
  CHECK(state("preserve").usedInk->role==C::CanvasText);
  CHECK(state("nested").usedInk->color==Color{64,80,96});
  CHECK(state("reset").authorForegroundPaint==Color{64,80,96});
  CHECK(state("reset").usedInk->role==C::CanvasText);
  CHECK(state("link").usedInk->role==C::LinkText);
  CHECK(state("mark").usedInk->role==C::MarkText);
  CHECK(state("system").usedInk->role==C::FieldText);
  CHECK(state("system").backgroundRole==C::Field);
  auto run=[&](std::string_view substring)->const core::RichText::Run& {
    auto it=std::ranges::find_if(runs,[&](const auto& r){return r.text.find(substring)!=std::string::npos;});
    REQUIRE(it!=runs.end());return *it;
  };
  CHECK(run("Outer").style.background==inlineColor(canvas));
  CHECK(run("Marked").style.background==inlineColor(mark));
  CHECK(run("System").style.background==inlineColor(field));
  Context c;c.resize({1000,250});auto& root=c.createElement<Panel>();
  auto& para=root.createElement<P>();para.setRichText(rich);para.setCss("color:#112233");
  auto& label=root.createElement<Label>("");label.setRichText(span("label","",RT::text("Label")));
  REQUIRE(ForcedPaletteAccess::setForTesting(c,palette));c.layout();
  auto display=[&](){graphics::DisplayList l;graphics::Canvas canvas(l);c.paint(canvas);return l;};
  auto hasInk=[](const graphics::DisplayList& l,Color color) {
    return std::ranges::any_of(l.commands(),[&](const auto& cmd) {
      auto g=std::get_if<graphics::DrawGlyphRun>(&cmd);
      return g&&g->run.foreground.value_or(inlineColor(g->color))==inlineColor(color);
    });
  };
  auto painted=display();
  for(auto ink:{canvasText,linkText,markText,fieldText,Color{161,32,48},Color{64,80,96}})
    CHECK(hasInk(painted,ink));
  auto hasBackground=[](const graphics::DisplayList& l,Color color) {
    return std::ranges::any_of(l.commands(),[&](const auto& cmd) {
      auto g=std::get_if<graphics::DrawGlyphRun>(&cmd);return g&&g->run.background==inlineColor(color);
    });
  };
  CHECK(hasBackground(painted,mark));CHECK(hasBackground(painted,field));CHECK(hasBackground(painted,canvas));
  auto replacement=std::make_shared<ForcedPalette>(*palette);replacement->set(C::LinkText,Color{41,91,161});
  REQUIRE(ForcedPaletteAccess::setForTesting(c,replacement));c.layout();CHECK(hasInk(display(),Color{41,91,161}));CHECK_FALSE(hasInk(display(),linkText));
  REQUIRE(ForcedPaletteAccess::setForTesting(c,{}));c.layout();CHECK(hasInk(display(),Color{161,32,48}));CHECK_FALSE(hasInk(display(),markText));
}

TEST_CASE("Forced pseudo presentation and root canvas preserve semantic roles and original opt-outs","[css]") {
  using namespace ui;using namespace ui::detail;
  using graphics::Color;using C=SystemColor;
  Context c;c.setViewportMetrics({{640,480},{12,24,16,8},1});
  auto& root=c.createElement<Panel>();root.setCss("background-color:transparent");
  auto& box=root.createElement<Panel>();box.setId("box");
  auto& label=box.createElement<Label>("Content");label.setId("label");
  auto& list=box.createElement<Ol>();auto& item=list.createElement<Li>();item.createElement<Label>("Row");
  auto& input=box.createElement<TextInput>();input.setPlaceholder("Hint");
  auto& inherited=box.createElement<TextInput>();inherited.setId("inherit");inherited.setPlaceholder("Inherited");
  auto& dialog=root.createElement<Dialog>();dialog.setModal(true);dialog.createElement<Label>("Dialog");
  c.setStyleSheet(R"CSS(
    Panel#box::before {content:"Before";color:LinkText;background-color:rgba(2,3,4,.5);padding:3px}
    Panel#box::after {content:"After";color:currentColor;background-color:Field;padding:3px}
    Label#label::before {content:"Prefix ";color:HighlightText}
    Li::marker {color:HighlightText}
    TextInput::placeholder {color:LinkText}
    TextInput#inherit::placeholder {color:inherit}
    Dialog:modal::backdrop {color:HighlightText;background-color:rgba(1,2,3,.4)}
    Dialog.system:modal::backdrop {background-color:Field}
    Dialog.current:modal::backdrop {color:inherit;background-color:currentColor}
  )CSS");
  auto palette=std::make_shared<ForcedPalette>();
  for(std::size_t n=0;n<ForcedPalette::size;++n)palette->set(static_cast<C>(n),Color{static_cast<std::uint8_t>(n+1),31,71});
  const Color canvasColor{235,240,245},canvasInk{17,26,38},link{40,90,160},field{215,220,225},
    fieldInk{60,70,80},gray{95,96,98},highlight{45,95,160},highlightText{255,240,230};
  palette->set(C::Canvas,canvasColor);palette->set(C::CanvasText,canvasInk);
  palette->set(C::LinkText,link);palette->set(C::Field,field);palette->set(C::FieldText,fieldInk);palette->set(C::GrayText,gray);
  palette->set(C::Highlight,highlight);palette->set(C::HighlightText,highlightText);
  REQUIRE(ForcedPaletteAccess::setForTesting(c,palette));c.layout();
  const auto b=box.style();
  CHECK(b.generatedText[0].colorRole==C::LinkText);
  CHECK(b.generatedText[0].color==link);CHECK(b.generatedText[0].background==Color{235,240,245,128});
  CHECK(b.generatedText[1].colorInherits);CHECK(b.generatedText[1].color==canvasInk);
  CHECK(b.generatedText[1].backgroundRole==C::Field);CHECK(b.generatedText[1].background==field);
  REQUIRE(b.generatedText[0].backgroundValue);CHECK(b.generatedText[0].backgroundValue->channels[0]==2./255.);
  CHECK(b.generatedText[0].backgroundValue->alpha==.5);
  CHECK(item.style().markerColor==highlightText);CHECK(item.style().markerComputedSystem==C::HighlightText);
  CHECK(input.style().placeholder==link);CHECK(inherited.style().placeholder==gray);
  auto display=[&](){graphics::DisplayList l;graphics::Canvas canvas(l);c.paint(canvas);return l;};
  auto hasInk=[](const graphics::DisplayList& l,Color color) {
    return std::ranges::any_of(l.commands(),[&](const auto& cmd) {
      auto g=std::get_if<graphics::DrawGlyphRun>(&cmd);
      return g&&g->run.foreground.value_or(inlineColor(g->color))==inlineColor(color);
    });
  };
  auto fullFill=[](const graphics::DisplayList& l,Color color) {
    return std::ranges::any_of(l.commands(),[&](const auto& cmd) {
      auto r=std::get_if<graphics::DrawRect>(&cmd);
      return r&&r->rect.x==0&&r->rect.y==0&&r->rect.width==640&&r->rect.height==480&&r->paint.color==color;
    });
  };
  auto painted=display();CHECK(fullFill(painted,canvasColor));
  CHECK(std::ranges::any_of(painted.commands(),[&](const auto& cmd) {
    auto r=std::get_if<graphics::DrawRect>(&cmd);return r&&r->paint.color==Color{235,240,245,128};
  }));
  CHECK(hasInk(painted,link));CHECK(hasInk(painted,highlightText));CHECK(hasInk(painted,gray));
  REQUIRE(root.style().background.alpha==0);
  dialog.setOpen(true);c.layout();
  CHECK(dialog.style().backdropColor==Color{45,95,160,102});
  CHECK(fullFill(display(),Color{45,95,160,102}));
  dialog.setClasses({"system"});c.layout();CHECK(dialog.style().backdropPresentation.role==C::Field);
  CHECK(fullFill(display(),field));
  dialog.setClasses({"current"});c.layout();CHECK(dialog.style().backdropPresentation.currentColor);CHECK(dialog.style().backdropColor==canvasColor);
  CHECK(fullFill(display(),canvasColor));
  dialog.setClasses({});c.layout();
  root.setCss("background-color:transparent;forced-color-adjust:none");c.layout();
  CHECK_FALSE(fullFill(display(),canvasColor));
  CHECK(box.style().generatedText[0].background==Color{2,3,4,128});
  CHECK(dialog.style().backdropColor==Color{1,2,3,102});
  CHECK(fullFill(display(),Color{1,2,3,102}));
  root.setCss("background-color:transparent");c.layout();
  auto replacement=std::make_shared<ForcedPalette>(*palette);replacement->set(C::Canvas,Color{250,251,252});
  REQUIRE(ForcedPaletteAccess::setForTesting(c,replacement));c.layout();
  CHECK(fullFill(display(),Color{250,251,252}));CHECK_FALSE(fullFill(display(),canvasColor));
  REQUIRE(ForcedPaletteAccess::setForTesting(c,{}));c.layout();
  CHECK_FALSE(fullFill(display(),Color{250,251,252}));CHECK(dialog.style().backdropColor==Color{1,2,3,102});
}

TEST_CASE("Direct pseudo adjustments follow author inheritance and browser applicability","[css]") {
  using namespace ui;using namespace ui::detail;
  using graphics::Color;using C=SystemColor;using A=ForcedColorAdjust;
  Context c;c.resize({640,480});
  auto& root=c.createElement<Panel>();
  auto& host=root.createElement<Panel>();host.setId("host");
  auto& reset=root.createElement<Panel>();reset.setId("reset");
  auto& layered=root.createElement<Label>("Layer");layered.setId("layered");
  auto& list=root.createElement<Ol>();auto& item=list.createElement<Li>();item.setId("marker");item.createElement<Label>("Row");
  auto& field=root.createElement<TextInput>();field.setId("hint");field.setPlaceholder("Hint");
  auto& resetHint=root.createElement<TextInput>();resetHint.setId("reset-hint");resetHint.setPlaceholder("Reset hint");
  auto& systemHint=root.createElement<TextInput>();systemHint.setId("system-hint");systemHint.setPlaceholder("System hint");
  auto& dialog=root.createElement<Dialog>();dialog.setModal(true);dialog.createElement<Label>("Dialog");
  c.setStyleSheet(R"CSS(
    Panel#host,Panel#reset,Label#layered,Li#marker,TextInput#hint,TextInput#reset-hint,Dialog {color:#c8141e}
    Panel#host {--adjust:none}
    Panel#host::before {content:"Opt out";forced-color-adjust:var(--adjust);color:inherit;background-color:#010203}
    Panel#host::after {content:"Preserve";forced-color-adjust:preserve-parent-color;color:inherit;background-color:currentColor}
    Panel#reset {forced-color-adjust:none}
    Panel#reset::before {content:"Auto reset";forced-color-adjust:initial;color:inherit}
    Panel#reset::after {content:"Inherited";forced-color-adjust:var(--missing);color:inherit}
    @layer early,late;
    @layer early { Label#layered::before {content:"Layer ";forced-color-adjust:none;color:inherit} }
    @layer late { Label#layered::before {forced-color-adjust:auto;forced-color-adjust:revert-layer} }
    Li#marker::marker {forced-color-adjust:none;color:#14283c}
    TextInput#hint::placeholder {forced-color-adjust:none;color:inherit}
    TextInput#reset-hint {forced-color-adjust:none}
    TextInput#reset-hint::placeholder {forced-color-adjust:auto;color:inherit}
    TextInput#system-hint {color:LinkText}
    TextInput#system-hint::placeholder {forced-color-adjust:auto;color:inherit}
    Dialog:modal::backdrop {forced-color-adjust:none;color:inherit;background-color:currentColor}
    Dialog.default:modal::backdrop {background-color:revert}
  )CSS");
  auto palette=std::make_shared<ForcedPalette>();
  for(std::size_t n=0;n<ForcedPalette::size;++n)palette->set(static_cast<C>(n),Color{static_cast<std::uint8_t>(n+1),31,71});
  const Color canvasText{15,45,75},gray{95,96,98},link{40,90,160},author{200,20,30};
  palette->set(C::CanvasText,canvasText);palette->set(C::GrayText,gray);palette->set(C::LinkText,link);
  REQUIRE(ForcedPaletteAccess::setForTesting(c,palette));c.layout();
  CHECK(host.style().foreground==canvasText);
  CHECK(host.style().generatedText[0].adjustment==A::None);
  CHECK(host.style().generatedText[0].color==author);
  CHECK(host.style().generatedText[0].background==Color{1,2,3});
  CHECK(host.style().generatedText[1].adjustment==A::PreserveParentColor);
  CHECK(host.style().generatedText[1].color==canvasText);
  CHECK(host.style().generatedText[1].background==canvasText);
  CHECK(reset.style().foreground==author);
  CHECK(reset.style().generatedText[0].adjustment==A::Auto);
  CHECK(reset.style().generatedText[0].color==canvasText);
  CHECK_FALSE(reset.style().generatedText[1].adjustment);
  CHECK(reset.style().generatedText[1].color==author);
  CHECK(layered.style().generatedText[0].adjustment==A::None);
  CHECK(layered.style().generatedText[0].color==author);
  CHECK(field.style().placeholder==author);
  CHECK(resetHint.style().placeholder==gray);
  CHECK(systemHint.style().placeholder==link);
  CHECK(item.style().markerColor==canvasText); // direct marker opt-out ignored
  item.setCss("forced-color-adjust:none");c.layout();
  CHECK(item.style().markerColor==Color{20,40,60});
  auto display=[&](){graphics::DisplayList l;graphics::Canvas canvas(l);c.paint(canvas);return l;};
  auto hasInk=[](const graphics::DisplayList& l,Color color) {
    return std::ranges::any_of(l.commands(),[&](const auto& cmd) {
      auto g=std::get_if<graphics::DrawGlyphRun>(&cmd);
      return g&&g->run.foreground.value_or(inlineColor(g->color))==inlineColor(color);
    });
  };
  auto painted=display();CHECK(hasInk(painted,author));CHECK(hasInk(painted,canvasText));CHECK(hasInk(painted,gray));
  dialog.setOpen(true);c.layout();
  CHECK(dialog.style().backdropColor==author);
  auto modal=display();CHECK(std::ranges::any_of(modal.commands(),[&](const auto& cmd) {
    auto r=std::get_if<graphics::DrawRect>(&cmd);return r&&r->rect.width==640&&r->rect.height==480&&r->paint.color==author;
  }));
  dialog.setClasses({"default"});c.layout();CHECK(dialog.style().backdropPresentation.adjustment==A::None);
  CHECK_FALSE(dialog.style().backdropColor); // native default scrim retained
  REQUIRE(ForcedPaletteAccess::setForTesting(c,{}));c.layout();
  CHECK(host.style().foreground==author);CHECK_FALSE(host.style().generatedText[0].color);
  CHECK(reset.style().generatedText[0].adjustment==A::Auto);
  CHECK(resetHint.style().placeholder==author);
  CHECK_THROWS(c.setStyleSheet("Panel::before{content:'bad';forced-color-adjust:unsupported}"));
}

TEST_CASE("Named CSS colors share native paint cascade and pseudo presentation", "[css]") {
  using namespace ui;using graphics::Color;
  Context c;auto& root=c.createElement<Panel>();auto& box=root.createElement<Panel>();box.setId("colors");
  auto& input=box.createElement<TextInput>();input.setPlaceholder("Hint");
  auto& list=box.createElement<Ol>();auto& item=list.createElement<Li>();
  item.createElement<Label>("Row");
  auto& dialog=root.createElement<Dialog>();dialog.setModal(true);
  auto& label=box.createElement<Label>();
  label.setRichText(core::RichText::mark(core::InlineTag::Span,core::RichText::text("Rich"),
    {{"style","color:Orchid;background-color:PapayaWhip"}}));
  c.setStyleSheet(R"css(:root{--ink:ReBeccAPurple;color:var(--ink)}
    #colors{background-color:AliceBlue;border:2px solid DarkSlateGrey;outline:1px dotted Tomato}
    Panel#colors::before{content:"Before";color:GoldenRod;background-color:HoneyDew}
    TextInput::placeholder{color:LightSlateGrey}
    Li::marker{color:CornflowerBlue}
    Dialog:modal::backdrop{background-color:LavenderBlush}
  )css");
  c.resize({320,300});c.layout();
  CHECK(box.style().foreground==(Color{102,51,153}));
  CHECK(box.style().background==(Color{240,248,255}));
  CHECK(box.style().border==(Color{47,79,79}));
  CHECK(box.style().frame.outline.color==std::optional(Color{255,99,71}));
  CHECK(box.style().generatedText[0].color==std::optional(Color{218,165,32}));
  CHECK(box.style().generatedText[0].background==std::optional(Color{240,255,240}));
  CHECK(input.style().placeholder==(Color{119,136,153}));
  CHECK(item.style().markerColor==std::optional(Color{100,149,237}));
  dialog.setOpen(true);CHECK(dialog.style().backdropColor==std::optional(Color{255,240,245}));
  dialog.setOpen(false);c.layout();
  graphics::DisplayList paints;graphics::Canvas canvas(paints);c.paint(canvas);
  bool found=false;for(const auto& command:paints.commands())
    if(auto g=std::get_if<graphics::DrawGlyphRun>(&command);g&&g->run.foreground==core::InlineColor{218,112,214,255}) {
      found=true;CHECK(g->run.background==core::InlineColor{255,239,213,255});
    }
  CHECK(found);
  box.setCss(R"(color:r\65 beccapurple;background-color:#\31 234;border-color:CURRENT\63 olor)");
  CHECK(box.style().foreground==(Color{102,51,153}));
  CHECK(box.style().background==(Color{17,34,51,68}));
  CHECK(box.style().frame.sides[0].currentColor);
  CHECK_THROWS(box.setCss("background-color:alice/**/blue"));
  CHECK_THROWS(box.setCss("color:unknowncolor"));
}
TEST_CASE("Ordinary currentcolor resolves after cascade and inherits the actual theme color", "[css]") {
  using namespace ui;using graphics::Color;
  Context c;Theme theme;
  theme.panel.foreground={20,30,40};theme.label.foreground={70,80,90};
  c.setTheme(theme);
  auto& root=c.createElement<Panel>();auto& card=root.createElement<Panel>();card.setId("current");
  auto& child=card.createElement<Label>("text");child.setId("current-child");
  c.setStyleSheet(R"css(:root{color:currentColor}
    #current{background-color:currentColor;color:Orchid;padding:8px}
    #current-child{color:currentColor;background-color:inherit}
    #current.active{background-color:currentColor;color:Teal}
  )css");
  c.resize({280,200});c.layout();
  CHECK(root.style().foreground==(Color{20,30,40}));
  CHECK(card.style().foreground==(Color{218,112,214}));
  CHECK(card.style().background==(Color{218,112,214}));
  CHECK(child.style().foreground==(Color{218,112,214}));
  CHECK(child.style().background==(Color{218,112,214}));
  child.setCss("color:Tomato");c.layout();CHECK(child.style().background==(Color{255,99,71}));
  child.setCss("color:currentColor");card.setClasses({"active"});c.layout();
  CHECK(card.style().background==(Color{0,128,128}));
  CHECK(child.style().background==(Color{0,128,128}));
  graphics::DisplayList paints;graphics::Canvas canvas(paints);c.paint(canvas);
  bool found=false;for(const auto& command:paints.commands())
    if(auto r=std::get_if<graphics::DrawRect>(&command);r&&r->paint.color==Color{0,128,128})found=true;
  CHECK(found);
  card.setCss(R"css(--ink:currentcolor;background:var(--ink);color:var(--prev,CURRENT\63 olor))css");
  c.layout();CHECK(card.style().background==(Color{20,30,40}));
  child.setCss("color:initial;background-color:inherit");c.layout();
  CHECK(child.style().foreground==(Color{70,80,90}));
  CHECK(child.style().background==(Color{70,80,90}));
  card.setCss("background-color:currentcolor;background-color:gold");
  CHECK(card.style().background==(Color{255,215,0}));
  card.setCss("background-color:currentcolor;background-color:unset");
  CHECK(card.style().background==(Color{0,0,0,0}));
  c.setStyleSheet("@layer base {#current {color:purple;background-color:currentcolor}} @layer top {#current {background-color:red;background-color:revert-layer;color:green}}");
  card.setCss("");CHECK(card.style().background==(Color{0,128,0}));
  card.setCss("color:blue!important;background-color:currentcolor");CHECK(card.style().background==(Color{0,0,255}));
}

TEST_CASE("Functional colors resolve native paint and math against final element and inline metrics","[css]") {
  using namespace ui;using graphics::Color;
  Context c;auto& root=c.createElement<Panel>();auto& box=root.createElement<Panel>();box.setId("functional-colors");
  auto& input=box.createElement<TextInput>();input.setPlaceholder("Hint");
  auto& list=box.createElement<Ol>();auto& item=list.createElement<Li>();item.createElement<Label>("Row");
  auto& para=box.createElement<P>();
  para.setRichText(core::RichText::mark(core::InlineTag::Span,core::RichText::text("Calculated"),
    {{"style","color:rgb(calc(100 + 1em / 1px) 20 30);background-color:hsl(.5turn 100 50 / calc(1em / 100px));font-size:24px"}}));
  auto& dialog=root.createElement<Dialog>();dialog.setModal(true);dialog.createElement<Label>("Dialog");
  c.setStyleSheet(R"css(
    #functional-colors {color:rgb(calc(100 + 1em / 1px) 0 0);font-size:20px;
      background:rgba(50%,20%,0%,50%);border:2px solid hsl(120 100% 50%);
      outline:1px solid rgb(calc(10vw / 1px) 0 0);--r:90;}
    #functional-colors.large {font-size:30px;--r:120}
    Panel#functional-colors::before {content:"";width:20px;height:8px;
      color:rgb(calc(100 + 1em / 1px) 0 0);background-color:rgb(var(--r) 5 10 / 25%)}
    TextInput::placeholder {color:hsl(calc(1em / 1px * 6) 100% 50%)}
    Li::marker {color:rgba(12, 34, 56, .5)}
    Dialog {font-size:20px}
    Dialog:modal::backdrop {background-color:rgb(calc(1em / 1px) 20 30 / 50%)}
    Panel#functional-colors.gamut::before {color:oklch(90% .35 0);background-color:color(display-p3 1 1 0)}
    #functional-colors.gamut TextInput::placeholder {color:oklch(80% .35 30)}
    #functional-colors.gamut Li::marker {color:color(display-p3 1 0 0)}
    Dialog.gamut:modal::backdrop {background-color:oklch(80% .35 30 / 40%)}
  )css");
  c.resize({400,360});c.layout();
  CHECK(box.style().foreground==(Color{120,0,0}));
  CHECK(box.style().background==(Color{128,51,0,128}));
  CHECK(box.style().border==(Color{0,255,0}));
  CHECK(box.style().frame.outline.color==std::optional(Color{40,0,0}));
  CHECK(box.style().generatedText[0].color==std::optional(Color{120,0,0}));
  CHECK(box.style().generatedText[0].background==std::optional(Color{90,5,10,64}));
  CHECK(input.style().placeholder==(Color{0,255,0}));
  CHECK(item.style().markerColor==std::optional(Color{12,34,56,128}));
  graphics::DisplayList paints;graphics::Canvas canvas(paints);c.paint(canvas);
  bool found=false;for(const auto& command:paints.commands())
    if(auto g=std::get_if<graphics::DrawGlyphRun>(&command);g&&g->run.background==core::InlineColor{0,255,255,61}) {
      found=true;CHECK(g->run.foreground==(core::InlineColor{124,20,30,255}));
    }
  CHECK(found);
  box.setClasses({"large"});c.resize({600,360});c.layout();
  CHECK(box.style().foreground==(Color{130,0,0}));
  CHECK(box.style().frame.outline.color==std::optional(Color{60,0,0}));
  CHECK(box.style().generatedText[0].background==std::optional(Color{120,5,10,64}));
  CHECK(input.style().placeholder==(Color{0,255,255}));
  dialog.setOpen(true);c.layout();CHECK(dialog.style().backdropColor==std::optional(Color{20,20,30,128}));
  dialog.setOpen(false);
  box.setCss("color:hsl(240 100% 50%);background:currentColor");
  CHECK(box.style().background==(Color{0,0,255}));
  box.setCss("color:rgb(var(--missing) 0 0);background-color:rgb(10 20 30 / 40%)");
  CHECK(box.style().background==(Color{10,20,30,102}));
  CHECK(box.style().foreground!=Color{0,0,255});
  CHECK_THROWS(box.setCss("background-color:rgb(10%, 20, 30%)"));
  CHECK_THROWS(box.setCss("outline-color:hsl(0 10deg 50%)"));
  box.setCss("color:hwb(150 20% 10%);background:currentColor;border:2px solid hwb(45 40% 80%)");
  CHECK(box.style().foreground==(Color{51,230,140}));
  CHECK(box.style().background==(Color{51,230,140}));
  CHECK(box.style().border==(Color{85,85,85}));
  CHECK_THROWS(box.setCss("color:hwb(0,0%,0%)"));
  box.setCss("color:lab(44.35772% 36.0479 -58.9859);background:currentColor;border:2px solid oklab(.5 0 0)");
  CHECK(box.style().foreground==(Color{118,84,205}));CHECK(box.style().background==(Color{118,84,205}));
  CHECK(box.style().border==(Color{99,99,99}));
  box.setCss("color:oklch(.5443237 .1791460857 -67.6348536deg);background:lch(50 0 0 / 50%)");
  CHECK(box.style().foreground==(Color{118,84,205}));CHECK(box.style().background==(Color{119,119,119,128}));
  CHECK_THROWS(box.setCss("color:lab(50,0,0)"));
  box.setCss("color:color(xyz-d50 .2004941 .140872 .4470838);background:currentColor;border:2px solid color(rec2020 .5 .5 .5)");
  CHECK(box.style().foreground==(Color{118,84,205}));CHECK(box.style().background==(Color{118,84,205}));
  CHECK(box.style().border==(Color{120,120,120}));
  box.setCss("color:color(display-p3 .6 .6 .6);background:color(srgb-linear .5 .5 .5 / 50%)");
  CHECK(box.style().foreground==(Color{153,153,153}));CHECK(box.style().background==(Color{188,188,188,128}));
  CHECK_THROWS(box.setCss("color:color(srgb 0,0,0)"));
  box.setCss("color:oklch(80% .35 30);background:currentColor;border:2px solid oklch(90% .35 0 / 50%)");
  CHECK(box.style().foreground==(Color{255,154,136}));CHECK(box.style().background==(Color{255,154,136}));
  CHECK(box.style().border==(Color{255,200,220,128}));
  box.setCss("color:color(display-p3 1 0 0);background:color(display-p3 1 1 0)");
  CHECK(box.style().foreground==(Color{255,11,12}));CHECK(box.style().background==(Color{254,255,0}));
  box.setClasses({"gamut"});
  para.setRichText(core::RichText::mark(core::InlineTag::Span,core::RichText::text("Wide color"),
    {{"style","color:oklch(80% .35 30);background-color:color(display-p3 1 1 0)"}}));
  c.layout();
  CHECK(box.style().generatedText[0].color==std::optional(Color{255,200,220}));
  CHECK(box.style().generatedText[0].background==std::optional(Color{254,255,0}));
  CHECK(input.style().placeholder==(Color{255,154,136}));
  CHECK(item.style().markerColor==std::optional(Color{255,11,12}));
  graphics::DisplayList widePaint;graphics::Canvas wideCanvas(widePaint);c.paint(wideCanvas);
  bool wideGlyph=false;
  for(const auto& command:widePaint.commands())
    if(auto g=std::get_if<graphics::DrawGlyphRun>(&command);g&&g->run.background==core::InlineColor{254,255,0,255}) {
      wideGlyph=true;CHECK(g->run.foreground==(core::InlineColor{255,154,136,255}));
    }
  CHECK(wideGlyph);
  dialog.setClasses({"gamut"});dialog.setOpen(true);c.layout();
  CHECK(dialog.style().backdropColor==std::optional(Color{255,154,136,102}));
}

TEST_CASE("System colors use the final theme scheme and concrete inheritance throughout native paint", "[css]") {
  using namespace ui;using graphics::Color;
  auto dark=materialTokens("dark"),light=materialTokens("light");
  Context c;c.setTheme(std::make_shared<MaterialTheme>("system"));
  auto& root=c.createElement<Panel>();auto& box=root.createElement<Panel>();box.setId("system");
  auto& child=box.createElement<Panel>();child.setId("system-child");
  auto& input=box.createElement<TextInput>();input.setPlaceholder("Hint");
  auto& list=box.createElement<Ol>();auto& item=list.createElement<Li>();item.createElement<Label>("Row");
  auto& para=box.createElement<P>();
  para.setRichText(core::RichText::mark(core::InlineTag::Span,core::RichText::text("Mark"),
    {{"style","color:MarkText;background-color:Mark"}}));
  auto& dialog=root.createElement<Dialog>();dialog.setModal(true);dialog.createElement<Label>("Modal");
  c.setStyleSheet(R"css(
    #system {color:C\61 nvasText;background:Canvas;border:2px solid ButtonBorder;
      outline:1px solid AccentColor;--ink:AccentColor;color-scheme:dark;padding:4px;}
    #system.light {color-scheme:light}
    #system-child {color-scheme:light;background-color:inherit;border-color:inherit;color:currentColor}
    #system-child.own {color:CanvasText;background-color:currentColor}
    Panel#system::before {content:"";width:20px;height:8px;color:AccentColorText;background-color:var(--ink)}
    TextInput {placeholder-color:GrayText}
    TextInput::placeholder {color:FieldText}
    Li::marker {color:LinkText}
    Dialog {color-scheme:dark}
    Dialog:modal::backdrop {color:AccentColor;background-color:currentColor}
  )css");
  c.resize({480,360});c.layout();
  CHECK(box.style().foreground==dark.onSurface);
  CHECK(box.style().background==dark.surface);
  CHECK(box.style().border==dark.outline);
  CHECK(box.style().frame.outline.color==std::optional(dark.primary));
  CHECK(child.style().foreground==dark.onSurface);
  CHECK(child.style().background==dark.surface);
  CHECK(child.style().border==dark.outline);
  CHECK(box.style().generatedText[0].background==std::optional(dark.primary));
  CHECK(box.style().generatedText[0].color==std::optional(dark.onPrimary));
  CHECK(input.style().placeholder==dark.onSurface);
  CHECK(item.style().markerColor==std::optional(dark.primary));
  graphics::DisplayList paints;graphics::Canvas canvas(paints);c.paint(canvas);
  bool found=false;for(const auto& command:paints.commands())
    if(auto g=std::get_if<graphics::DrawGlyphRun>(&command);g&&g->run.background==detail::inlineColor(dark.secondaryContainer)) {
      found=true;CHECK(g->run.foreground==detail::inlineColor(dark.onSecondaryContainer));
    }
  CHECK(found);
  child.setClasses({"own"});CHECK(child.style().background==light.onSurface);
  box.setClasses({"light"});CHECK(box.style().background==light.surface);
  CHECK(box.style().generatedText[0].background==std::optional(light.primary));
  dialog.setOpen(true);c.layout();CHECK(dialog.style().backdropColor==std::optional(dark.primary));
  dialog.setOpen(false);
  box.setCss("color:ActiveCaption;background-color:InfoText;outline-color:ActiveBorder");
  CHECK(box.style().foreground==light.surface);CHECK(box.style().background==light.onSurface);
  CHECK(box.style().frame.outline.color==std::optional(light.outline));
  box.setCss("color:red;background:Canvas;background-color:var(--unknown);border-inline-start-color:ButtonText");
  CHECK(box.style().background==(Color{0,0,0,0}));CHECK(box.style().foreground==(Color{255,0,0}));
  CHECK(box.style().frame.sides[3].color==std::optional(light.onPrimary));
  box.setCss("color:CanvasText;background:Canvas;background-color:revert");
  CHECK(box.style().background==light.surface);
  Theme custom;custom.panel.background={13,22,31};custom.label.foreground={210,220,230};custom.focus={31,51,71};
  c.setTheme(custom);box.setCss("color:CanvasText;background:Canvas;outline-color:AccentColor");
  CHECK(box.style().foreground==custom.label.foreground);
  CHECK(box.style().background==custom.panel.background);
  CHECK(box.style().frame.outline.color==std::optional(custom.focus));
  CHECK_THROWS(box.setCss("color:Canvas Text"));
}

TEST_CASE("Deferred contextual color mixes resolve final and inherited foreground across native presentation", "[css]") {
  using namespace ui;
  Context c;auto& root=c.createElement<Panel>();root.setId("mix-root");
  auto& box=root.createElement<Panel>();box.setId("mixed-context");
  auto& child=box.createElement<Panel>();child.setId("mixed-child");
  auto& input=box.createElement<TextInput>();input.setPlaceholder("Hint");
  auto& para=box.createElement<P>();
  para.setRichText(core::RichText::mark(core::InlineTag::Span,core::RichText::text("Mixed"),
    {{"style","color:color-mix(in srgb,currentColor,white);background-color:color-mix(in srgb,currentColor,black)"}}));
  auto& list=box.createElement<Ol>();auto& item=list.createElement<Li>();item.createElement<Label>("Row");
  auto& dialog=root.createElement<Dialog>();dialog.setModal(true);dialog.createElement<Label>("Dialog");
  c.setStyleSheet(R"css(
    #mix-root {color:red}
    #mixed-context {background:color-mix(in srgb,currentColor,white);
      color:color-mix(in srgb,currentColor,blue);
      border:2px solid color-mix(in srgb,currentColor,black)}
    #mixed-child {color:lime;background-color:inherit}
    TextInput::placeholder {color:color-mix(in srgb,currentColor,white)}
    Panel#mixed-context::before {content:"";color:color-mix(in srgb,currentColor,white);background-color:color-mix(in srgb,currentColor,black);width:10px;height:8px}
    Li::marker {color:color-mix(in srgb,currentColor,white)}
    Dialog:modal::backdrop {color:color-mix(in srgb,currentColor,blue);background-color:color-mix(in srgb,currentColor,white)}
  )css");
  c.resize({420,350});c.layout();
  CHECK(box.style().foreground==Color{128,0,128});CHECK(box.style().background==Color{191,128,191});
  CHECK(box.style().border==Color{64,0,64});CHECK(child.style().background==Color{128,255,128});
  CHECK(input.style().placeholder==Color{191,128,191});CHECK(item.style().markerColor==Color{191,128,191});
  CHECK(box.style().generatedText[0].color==Color{191,128,191});
  CHECK(box.style().generatedText[0].background==Color{96,64,96});
  graphics::DisplayList paints;graphics::Canvas canvas(paints);c.paint(canvas);
  CHECK(std::ranges::any_of(paints.commands(),[](const auto& command){
    auto* glyph=std::get_if<graphics::DrawGlyphRun>(&command);
    return glyph&&glyph->run.foreground==core::InlineColor{191,128,191,255}&&glyph->run.background==core::InlineColor{96,64,96,255};
  }));
  dialog.setOpen(true);c.layout();CHECK(dialog.style().backdropColor==Color{191,128,191});dialog.setOpen(false);
  root.setCss("color:blue");c.layout();CHECK(box.style().foreground==Color{0,0,255});
  CHECK(box.style().background==Color{128,128,255});CHECK(child.style().background==Color{128,255,128});
}

TEST_CASE("Absolute color-mix resolves through native CSS cascade and presentation paint", "[css]") {
  using namespace ui;using Space=css::detail::FunctionalColorSpace;
  Context c;auto& root=c.createElement<Panel>();auto& box=root.createElement<Panel>();box.setId("mix");
  auto& input=box.createElement<TextInput>();input.setPlaceholder("Hint");
  auto& para=box.createElement<P>();
  para.setRichText(core::RichText::mark(core::InlineTag::Span,core::RichText::text("Mixed"),
    {{"style","color:color-mix(in srgb,red,blue);background-color:color-mix(in srgb,lime,blue)"}}));
  auto& list=box.createElement<Ol>();auto& item=list.createElement<Li>();item.createElement<Label>("Row");
  auto& dialog=root.createElement<Dialog>();dialog.setModal(true);dialog.createElement<Label>("Dialog");
  c.setStyleSheet(R"css(
    #mix {--ink:color-mix(in srgb, red 25%,blue);color:var(--ink);
      background:color-mix(in srgb,light-dark(red,blue),lime);color-scheme:dark;
      border:2px solid color-mix(in srgb-linear,red,blue);
      outline:1px dotted color-mix(in oklch,oklch(.6 .24 30),oklch(.8 .15 90))}
    Panel#mix::before {content:"";color:color-mix(in srgb,red,blue);background-color:currentColor;width:12px;height:8px}
    TextInput::placeholder {color:color-mix(in srgb,red,blue)}
    Li::marker {color:color-mix(in srgb,red,blue)}
    Dialog:modal::backdrop {background-color:color-mix(in srgb,red 30%,blue 30%)}
  )css");
  c.resize({420,350});c.layout();auto style=box.style();
  CHECK(style.foreground==Color{64,0,191});CHECK(style.background==Color{0,128,128});
  CHECK(style.border==Color{188,0,188});
  REQUIRE(style.frame.outline.colorValue);CHECK(style.frame.outline.colorValue->space==Space::Oklch);
  CHECK(std::abs(*style.frame.outline.colorValue->channels[0]-.7)<1e-10);CHECK(style.frame.outline.colorValue->channels[2]==60.);
  CHECK(style.generatedText[0].background==Color{128,0,128});
  CHECK(style.generatedText[0].colorValue==style.generatedText[0].backgroundValue);
  CHECK(input.style().placeholder==Color{128,0,128});CHECK(item.style().markerColor==Color{128,0,128});
  graphics::DisplayList paints;graphics::Canvas canvas(paints);c.paint(canvas);
  CHECK(std::ranges::any_of(paints.commands(),[](const auto& command){
    auto* glyph=std::get_if<graphics::DrawGlyphRun>(&command);
    return glyph&&glyph->run.foreground==core::InlineColor{128,0,128,255}&&glyph->run.background==core::InlineColor{0,128,128,255};
  }));
  dialog.setOpen(true);c.layout();CHECK(dialog.style().backdropColor==Color{128,0,128,153});
  root.setCss("color:red");box.setCss("color:color-mix(in srgb,currentColor,blue)");
  CHECK(box.style().foreground==Color{128,0,128});
}

TEST_CASE("Generated marker and backdrop colors retain exact computed values", "[css]") {
  using namespace ui;using namespace ui::detail;
  using Space=css::detail::FunctionalColorSpace;
  auto declaration=[](std::string key,std::string value) {
    return css::Node{css::NodeKind::Declaration,{},std::move(key),std::move(value)};
  };
  auto ranked=[](const std::vector<css::Node>& nodes) {
    std::vector<RankedCssNode> out;for(const auto& node:nodes)out.push_back({&node,{},false});return out;
  };
  BasicCssStyle origin;
  REQUIRE(applyBasicDeclaration(origin,declaration("color","color(display-p3 1.125 none .3167 / .422)")));
  REQUIRE(applyBasicDeclaration(origin,declaration("background-color","oklch(.65 .3125 62.125 / none)")));
  std::vector<css::Node> declarations{declaration("content","\"\""),declaration("color","inherit"),
    declaration("background-color","inherit")};
  auto generated=resolveGeneratedText(ranked(declarations),{},origin);
  CHECK(generated.present);CHECK(generated.colorValue==origin.foregroundValue);CHECK(generated.backgroundValue==origin.backgroundValue);
  declarations[1]=declaration("color","rgb(127.25 0 0 / .3167)");
  declarations[2]=declaration("background-color","currentColor");
  generated=resolveGeneratedText(ranked(declarations),{},origin);
  CHECK(generated.colorValue->channels[0]==127.25/255.);CHECK(generated.colorValue->alpha==.3167);
  CHECK(generated.backgroundValue==generated.colorValue);CHECK(generated.background==Color{127,0,0,81});
  const auto marker=resolvePseudoColor(ranked(std::vector<css::Node>{declaration("color","lab(56.25 109.9 none / .422)")}),{});
  CHECK(marker.specified);CHECK(marker.colorValue->space==Space::Lab);CHECK_FALSE(marker.colorValue->channels[2]);
  std::vector<css::Node> backdropDeclarations{declaration("background-color","currentColor")};
  auto backdrop=resolveBackdropColor(ranked(backdropDeclarations),{},origin);
  CHECK(backdrop.specified);CHECK(backdrop.colorValue==origin.foregroundValue);CHECK(backdrop.color==origin.foreground);
  backdropDeclarations[0]=declaration("background-color","inherit");
  backdrop=resolveBackdropColor(ranked(backdropDeclarations),{},origin);
  CHECK(backdrop.colorValue==origin.backgroundValue);
  backdropDeclarations[0]=declaration("background-color","var(--missing)");
  backdrop=resolveBackdropColor(ranked(backdropDeclarations),{},origin);
  CHECK(backdrop.colorValue==css::detail::srgbColorValue(0,0,0,0));
  Context c;auto& root=c.createElement<Panel>();auto& box=root.createElement<Panel>();box.setId("precise-pseudo");
  auto& list=box.createElement<Ol>();auto& item=list.createElement<Li>();item.createElement<Label>("Row");
  auto& dialog=root.createElement<Dialog>();dialog.setModal(true);dialog.createElement<Label>("Dialog");
  c.setStyleSheet(R"css(
    #precise-pseudo {color:color(display-p3 1.125 none .3167 / .422);
      background:oklch(.65 .3125 62.125 / none);color-scheme:dark}
    Panel#precise-pseudo::before {content:"";color:light-dark(red,rgb(127.25 0 0 / .3167));background-color:currentColor;width:10px;height:8px}
    Panel#precise-pseudo::after {content:"";color:inherit;background-color:inherit;width:10px;height:8px}
    Li::marker {color:rgb(127.25 0 0 / .3167)}
    Dialog:modal::backdrop {color:rgb(127.25 0 0 / .3167);background-color:currentColor}
  )css");
  c.resize({420,350});c.layout();auto style=box.style();
  CHECK(style.generatedText[0].colorValue->channels[0]==127.25/255.);
  CHECK(style.generatedText[0].backgroundValue==style.generatedText[0].colorValue);
  CHECK(style.generatedText[1].colorValue==origin.foregroundValue);
  CHECK(style.generatedText[1].backgroundValue==origin.backgroundValue);
  CHECK(item.style().markerColor==Color{127,0,0,81});
  dialog.setOpen(true);c.layout();CHECK(dialog.style().backdropColor==Color{127,0,0,81});
}

TEST_CASE("Rich inline colors retain exact inherited author values and preserve flattened paint", "[css]") {
  using namespace ui;using namespace ui::detail;
  using RT=core::RichText;using Tag=core::InlineTag;
  using Space=css::detail::FunctionalColorSpace;
  auto span=[](std::string id,std::string css,RT content) {
    return RT::mark(Tag::Span,std::move(content),{{"id",std::move(id)},{"style",std::move(css)}});
  };
  auto rich=RT::join(
    span("host","color:inherit;background-color:inherit",RT::text("Host")),
    span("outer","color:color(display-p3 1.125 none .3167 / .422);background-color:currentColor",
      RT::join(span("child","color:rgb(127.25 0 0 / .3167);background-color:inherit",RT::text("Child")),
        span("plain","",RT::text("Plain")),
        span("invalid","color:var(--missing);background-color:inherit",RT::text("Invalid")))),
    span("initial","color:initial;background-color:currentColor",RT::text("Initial")),
    RT::mark(Tag::Mark,RT::text("Mark"),{{"id","mark"}}),
    span("dark","color-scheme:dark;color:light-dark(red,lab(56.25 109.9 none / .422))",RT::text("Dark"))
  );
  RichFontBase base{16};base.effectiveForeground=Color{127,0,0};base.initialForeground=Color{13,27,42};
  base.foregroundValue=ComputedColor{Space::Srgb,{127.25/255.,0.,0.},1.};
  base.background=Color{30,40,50,128};
  base.backgroundValue=ComputedColor{Space::Srgb,{30.25/255.,40.25/255.,50.25/255.},.5};
  auto colors=std::make_shared<RichColorStates>();
  auto runs=rich.runs(true,richCssResolver(base,{},{},colors));
  auto state=[&](std::string_view id)->const RichComputedColors& {
    const auto it=std::ranges::find_if(*colors,[&](const auto& pair){return pair.first->attribute("id")==id;});
    REQUIRE(it!=colors->end());return it->second;
  };
  CHECK(state("host").foreground==base.foregroundValue);CHECK(state("host").background==base.backgroundValue);
  const auto& outer=state("outer");REQUIRE(outer.foreground);CHECK(outer.foreground->space==Space::DisplayP3);
  CHECK(outer.foreground->channels[0]==1.125);CHECK_FALSE(outer.foreground->channels[1]);
  CHECK(outer.foreground->alpha==.422);CHECK(outer.background==outer.foreground);
  CHECK(outer.backgroundCurrentColor);
  const auto& child=state("child");CHECK(child.foreground->channels[0]==127.25/255.);
  CHECK(child.foreground->alpha==.3167);CHECK(child.background==child.foreground);
  CHECK(state("plain").foreground==outer.foreground);CHECK_FALSE(state("plain").background);
  CHECK(state("invalid").foreground==outer.foreground);CHECK(state("invalid").background==outer.foreground);
  CHECK(state("initial").foreground==css::detail::srgbColorValue(13,27,42));
  CHECK(state("initial").background==state("initial").foreground);
  CHECK(state("mark").foreground==css::detail::srgbColorValue(0,0,0));
  CHECK(state("mark").background==css::detail::srgbColorValue(255,255,0));
  CHECK(state("dark").foreground->space==Space::Lab);CHECK_FALSE(state("dark").foreground->channels[2]);
  const auto found=std::ranges::find_if(runs,[](const auto& run){return run.text.find("Child")!=std::string::npos;});
  REQUIRE(found!=runs.end());CHECK(found->style.foreground==core::InlineColor{127,0,0,81});
  CHECK(found->style.background==core::InlineColor{127,0,0,81});
  Context c;auto& root=c.createElement<Panel>();auto& para=root.createElement<P>();para.setRichText(rich);
  para.setCss("color:rgb(127.25 0 0);background-color:rgb(30.25 40.25 50.25 / .5)");
  c.resize({800,200});c.layout();graphics::DisplayList paints;graphics::Canvas canvas(paints);c.paint(canvas);
  CHECK(std::ranges::any_of(paints.commands(),[](const auto& command){
    auto* glyph=std::get_if<graphics::DrawGlyphRun>(&command);
    return glyph&&glyph->run.foreground==core::InlineColor{127,0,0,81}&&glyph->run.background==core::InlineColor{127,0,0,81};
  }));
}

TEST_CASE("Exact frame and placeholder colors keep channels through native cascade", "[css]") {
  using namespace ui;using namespace ui::detail;
  using Space=css::detail::FunctionalColorSpace;
  auto declaration=[](std::string key,std::string value) {
    return css::Node{css::NodeKind::Declaration,{},std::move(key),std::move(value)};
  };
  BasicCssStyle parent,child;
  REQUIRE(applyBasicDeclaration(parent,declaration("border","2px solid color(display-p3 1.125 none .3167 / .422)")));
  const auto authored=parent.frame.sides[0].colorValue;
  REQUIRE(authored);CHECK(authored->space==Space::DisplayP3);
  CHECK(authored->channels[0]==1.125);CHECK_FALSE(authored->channels[1]);
  CHECK(authored->channels[2]==.3167);CHECK(authored->alpha==.422);
  for(const auto& side:parent.frame.sides)CHECK(side.colorValue==authored);
  REQUIRE(applyBasicDeclaration(parent,declaration("outline-color","oklch(.65 .3125 62.125 / none)")));
  REQUIRE(parent.frame.outline.colorValue);CHECK(parent.frame.outline.colorValue->channels[1]==.3125);
  CHECK_FALSE(parent.frame.outline.colorValue->alpha);
  REQUIRE(applyBasicDeclaration(parent,declaration("placeholder-color","rgb(127.25 0 0 / .3167)")));
  CHECK(parent.placeholder==Color{127,0,0,81});CHECK(parent.placeholderValue->channels[0]==127.25/255.);
  child.merge(parent);CHECK(child.frame.sides[1].colorValue==authored);
  CHECK(child.placeholderValue==parent.placeholderValue);
  REQUIRE(applyBasicDeclaration(child,declaration("border-right-width","7px")));
  CHECK(child.frame.sides[1].colorValue==authored);CHECK(child.frame.sides[1].width==7.f);
  REQUIRE(applyBasicDeclaration(child,declaration("border-right-color","currentColor")));
  CHECK(child.frame.sides[1].currentColor);CHECK_FALSE(child.frame.sides[1].colorValue);
  REQUIRE(applyBasicDeclaration(child,declaration("placeholder-color","currentColor")));
  CHECK_FALSE(child.placeholderValue);child.resolveContextColors(authored);
  CHECK(child.frame.sides[1].colorValue==authored);CHECK(child.placeholderValue==authored);
  REQUIRE(applyBasicDeclaration(child,declaration("outline-color","CanvasText")));
  CHECK_FALSE(child.frame.outline.colorValue);
  child.resolveSystemColors([](SystemColor){return std::optional(Color{13,27,42,255});});
  CHECK(child.frame.outline.colorValue==css::detail::srgbColorValue(13,27,42));
  applyComputedBasicDeclaration(child,parent,parent,declaration("border-right-color","inherit"),"inherit");
  CHECK(child.frame.sides[1].colorValue==authored);CHECK_FALSE(child.frame.sides[1].currentColor);
  applyComputedBasicDeclaration(child,parent,parent,declaration("border-right-color","initial"),"initial");
  CHECK(child.frame.sides[1].currentColor);CHECK_FALSE(child.frame.sides[1].colorValue);
  applyComputedBasicDeclaration(child,parent,parent,declaration("placeholder-color","var(--missing)"),{});
  CHECK_FALSE(child.placeholderValue);CHECK_FALSE(child.placeholderFromText);
  Context c;auto& root=c.createElement<Panel>();auto& box=root.createElement<Panel>();
  box.setId("precision-frame");auto& input=box.createElement<TextInput>();input.setPlaceholder("Find");
  c.setStyleSheet(R"css(
    #precision-frame {color:rgb(127.25 0 0);border:2px solid currentColor;
      outline:1px dotted color(display-p3 1.125 none .3167 / .422);
      direction:rtl;border-inline-start-color:light-dark(red,oklch(.65 .3125 62.125 / none));color-scheme:dark}
    TextInput {placeholder-color:rgb(127.25 0 0 / .3167)}
    TextInput::placeholder {color:rgb(64.25 32.5 0 / .7)}
  )css");
  c.resize({320,220});c.layout();const auto style=box.style();
  CHECK(style.border==Color{127,0,0});CHECK(style.frame.sides[0].colorValue->channels[0]==127.25/255.);
  CHECK(style.frame.sides[1].colorValue->space==Space::Oklch);
  CHECK_FALSE(style.frame.sides[1].colorValue->alpha);
  CHECK(style.frame.outline.colorValue==authored);
  CHECK(input.style().placeholder==Color{64,33,0,179});
}

TEST_CASE("Ordinary canvas colors preserve exact values through shared native cascade", "[css]") {
  using namespace ui;using namespace ui::detail;
  using Space=css::detail::FunctionalColorSpace;
  auto declaration=[](std::string key,std::string value) {
    return css::Node{css::NodeKind::Declaration,{},std::move(key),std::move(value)};
  };
  BasicCssStyle parent,child;
  REQUIRE(applyBasicDeclaration(parent,declaration("color","color(display-p3 1.125 none .3167 / .422)")));
  REQUIRE(parent.foregroundValue);CHECK(parent.foregroundValue->space==Space::DisplayP3);
  CHECK(parent.foregroundValue->channels[0]==1.125);CHECK_FALSE(parent.foregroundValue->channels[1]);
  CHECK(parent.foregroundValue->channels[2]==.3167);CHECK(parent.foregroundValue->alpha==.422);
  REQUIRE(applyBasicDeclaration(parent,declaration("background-color","oklch(.65 .3125 62.125 / none)")));
  REQUIRE(parent.backgroundValue);CHECK(parent.backgroundValue->channels[1]==.3125);CHECK_FALSE(parent.backgroundValue->alpha);
  child.inheritText(parent);CHECK(child.foregroundValue==parent.foregroundValue);CHECK_FALSE(child.backgroundValue);
  applyComputedBasicDeclaration(child,parent,parent,declaration("background-color","inherit"),"inherit");
  CHECK(child.backgroundValue==parent.backgroundValue);
  REQUIRE(applyBasicDeclaration(child,declaration("color","#1234")));
  CHECK(child.foregroundValue==css::detail::srgbColorValue(17,34,51,68));
  resetBasicDeclaration(child,parent,"color");CHECK(child.foregroundValue==parent.foregroundValue);
  REQUIRE(applyBasicDeclaration(child,declaration("color","rgb(127.25 0 0)")));
  CHECK(child.foreground==Color{127,0,0});CHECK(child.foregroundValue->channels[0]==127.25/255.);
  REQUIRE(applyBasicDeclaration(child,declaration("background-color","currentColor")));
  CHECK(child.backgroundCurrentColor);CHECK_FALSE(child.backgroundValue);CHECK_FALSE(child.background);
  REQUIRE(applyBasicDeclaration(child,declaration("color","CanvasText")));
  CHECK_FALSE(child.foregroundValue);CHECK(child.foregroundSystem);
  child.resolveSystemColors([](SystemColor){return std::optional(Color{13,27,42,255});});
  CHECK(child.foregroundValue==css::detail::srgbColorValue(13,27,42));
  applyComputedBasicDeclaration(child,parent,parent,declaration("color","var(--missing)"),{});
  CHECK(child.foregroundValue==parent.foregroundValue);
  applyComputedBasicDeclaration(child,parent,parent,declaration("background-color","initial"),"initial");
  CHECK(child.backgroundValue==css::detail::srgbColorValue(0,0,0,0));
  BasicCssStyle merged;merged.merge(parent);CHECK(merged.foregroundValue==parent.foregroundValue);
  CHECK(merged.backgroundValue==parent.backgroundValue);
  Context c;auto& root=c.createElement<Panel>();auto& label=root.createElement<Label>("Precision");
  c.setStyleSheet(":root {color:rgb(127.25 0 0)} Label {color:currentColor;background-color:currentColor}");
  c.resize({160,100});c.layout();
  CHECK(label.style().foreground==Color{127,0,0});CHECK(label.style().background==Color{127,0,0});
}

TEST_CASE("light-dark uses the final color scheme and inherits computed colors in native UI","[css]") {
  using namespace ui;using graphics::Color;
  Context c;c.setTheme(std::make_shared<MaterialTheme>("system"));
  auto& root=c.createElement<Panel>();root.setId("ld-root");
  auto& box=root.createElement<Panel>();box.setId("ld-box");
  auto& child=box.createElement<Panel>();child.setId("ld-child");
  auto& input=box.createElement<TextInput>();input.setPlaceholder("Hint");
  auto& list=box.createElement<Ol>();auto& item=list.createElement<Li>();item.createElement<Label>("Row");
  auto& para=box.createElement<P>();
  para.setRichText(core::RichText::mark(core::InlineTag::Span,core::RichText::text("Adaptive"),
    {{"style","color-scheme:light;color:light-dark(#123456,#fedcba);background-color:light-dark(#abcdef,#112233)"}}));
  auto& dialog=root.createElement<Dialog>();dialog.setModal(true);dialog.createElement<Label>("Dialog");
  c.setStyleSheet(R"css(
    #ld-root { color-scheme:light dark; --surface:light-dark(white,black); }
    #ld-box { color:light-dark(red,blue); background:var(--surface);
      border:2px solid light-dark(green,yellow); outline-color:light-dark(currentColor,CanvasText);
      color-scheme:dark; }
    #ld-box.light { color-scheme:light }
    #ld-box.auto { color-scheme:light dark }
    #ld-child { color-scheme:light; background-color:light-dark(currentColor,black) }
    Panel#ld-box::before { content:"";color:light-dark(red,blue); background-color:light-dark(green,yellow);width:10px;height:8px }
    TextInput::placeholder { color:light-dark(red,currentColor) }
    Li::marker { color:light-dark(red,blue) }
    Dialog { color-scheme:dark }
    Dialog:modal::backdrop { background-color:light-dark(#11111180,#22222280) }
  )css");
  c.resize({420,350});c.layout();
  CHECK(box.style().foreground==Color{0,0,255});CHECK(box.style().background==Color{0,0,0});
  CHECK(box.style().border==Color{255,255,0});
  CHECK(box.style().frame.outline.color==std::optional(materialTokens("dark").onSurface));
  CHECK(child.style().foreground==Color{0,0,255});CHECK(child.style().background==Color{0,0,255});
  CHECK(box.style().generatedText[0].color==std::optional(Color{0,0,255}));
  CHECK(box.style().generatedText[0].background==std::optional(Color{255,255,0}));
  CHECK(input.style().placeholder==input.style().foreground);
  CHECK(item.style().markerColor==std::optional(Color{0,0,255}));
  graphics::DisplayList paints;graphics::Canvas canvas(paints);c.paint(canvas);
  bool found=false;for(const auto& command:paints.commands())
    if(const auto* glyph=std::get_if<graphics::DrawGlyphRun>(&command);glyph&&glyph->run.background==core::InlineColor{171,205,239,255}) {
      found=true;CHECK(glyph->run.foreground==core::InlineColor{18,52,86,255});
    }
  CHECK(found);
  dialog.setOpen(true);c.layout();CHECK(dialog.style().backdropColor==std::optional(Color{34,34,34,128}));
  dialog.setOpen(false);
  box.setClasses({"light"});c.layout();
  CHECK(box.style().foreground==Color{255,0,0});CHECK(box.style().background==Color{255,255,255});
  CHECK(box.style().border==Color{0,128,0});
  CHECK(box.style().frame.outline.currentColor); // currentColor symbolic
  CHECK(box.style().generatedText[0].color==std::optional(Color{255,0,0}));
  CHECK(input.style().placeholder==Color{255,0,0});
  box.setClasses({"auto"});c.setTheme(MaterialTheme("dark"));c.layout();
  CHECK(box.style().foreground==Color{0,0,255});
  c.setTheme(MaterialTheme("light"));c.layout();CHECK(box.style().foreground==Color{255,0,0});
  box.setCss("color:light-dark(red,blue);color-scheme:dark;--invalid:1px;background-color:light-dark(white,var(--invalid))");
  CHECK(box.style().foreground==Color{0,0,255});CHECK(box.style().background==Color{0,0,0,0});
  CHECK_THROWS(box.setCss("color:light-dark(red,1px)"));
  CHECK_THROWS(box.setCss("font-family:light-dark(red,blue)"));
  c.setStyleSheet("@layer base { #ld-box {color-scheme:dark;color:light-dark(red,blue)} } @layer top {#ld-box {color-scheme:light;color-scheme:revert-layer}}");
  box.setCss("");CHECK(box.style().foreground==Color{0,0,255});
}

TEST_CASE("Pseudo currentcolor resolves final foreground and inherits modern backdrop context", "[css]") {
  using namespace ui;using graphics::Color;
  Context c;Theme theme;theme.panel.foreground={20,30,40};c.setTheme(theme);
  auto& root=c.createElement<Panel>();auto& box=root.createElement<Panel>();box.setId("pseudo");
  auto& input=box.createElement<TextInput>();input.setPlaceholder("Hint");
  auto& list=box.createElement<Ol>();auto& item=list.createElement<Li>();item.createElement<Label>("Row");
  auto& dialog=root.createElement<Dialog>();dialog.setModal(true);dialog.createElement<Label>("Dialog");
  const auto initialHint=input.style().foreground,initialMarker=item.style().foreground;
  c.setStyleSheet(R"css(
    #pseudo {color:teal;background-color:currentColor;--ink:tomato}
    Panel#pseudo::before {content:"Before";background-color:inherit;color:var(--ink);padding:3px}
    Panel#pseudo::after {content:"After";background-color:CURRENT\63 olor;color:currentColor}
    Panel#pseudo.active::before {color:initial}
    Panel#pseudo.active::after {color:var(--missing)}
    TextInput::placeholder,Li::marker {color:CURRENT\63 olor}
    TextInput.active::placeholder,Li.active::marker {color:var(--missing,initial)}
    Dialog {--scrim:#12345680;color:orchid;background-color:currentColor}
    Dialog:modal::backdrop {background-color:currentColor;color:var(--scrim)}
    Dialog.inherited::backdrop {background-color:inherit;color:tomato}
    Dialog.host::backdrop {color:currentColor}
    Dialog.clear::backdrop {background-color:var(--missing)}
    Dialog.reset::backdrop {background-color:revert}
  )css");
  c.resize({420,350});c.layout();
  CHECK(box.style().generatedText[0].background==std::optional(Color{255,99,71}));
  CHECK(box.style().generatedText[0].color==std::optional(Color{255,99,71}));
  CHECK(box.style().generatedText[1].background==std::optional(Color{0,128,128}));
  CHECK(input.style().placeholder==input.style().foreground);
  CHECK(!item.style().markerColor);
  graphics::DisplayList paints;graphics::Canvas canvas(paints);c.paint(canvas);
  CHECK(std::ranges::any_of(paints.commands(),[](const auto& command){
    auto r=std::get_if<graphics::DrawRect>(&command);return r&&r->paint.color==Color{255,99,71};
  }));
  box.setClasses({"active"});input.setClasses({"active"});item.setClasses({"active"});c.layout();
  CHECK(box.style().generatedText[0].color==std::optional(Color{20,30,40}));
  CHECK(box.style().generatedText[0].background==std::optional(Color{20,30,40}));
  CHECK(input.style().placeholder==initialHint);
  CHECK(item.style().markerColor==std::optional(initialMarker));
  box.setCss("color:blue");CHECK(box.style().generatedText[1].background==std::optional(Color{0,0,255}));
  dialog.setOpen(true);c.layout();
  CHECK(dialog.style().backdropColor==std::optional(Color{0x12,0x34,0x56,0x80}));
  auto scrimPaint=[&](Color color) {
    graphics::DisplayList list;graphics::Canvas canvas(list);c.paint(canvas);
    return std::ranges::any_of(list.commands(),[&](const auto& command){
      auto r=std::get_if<graphics::DrawRect>(&command);return r&&r->paint.color==color&&r->rect.width==420&&r->rect.height==350;
    });
  };
  CHECK(scrimPaint({0x12,0x34,0x56,0x80}));
  dialog.setClasses({"inherited"});c.layout();
  CHECK(dialog.style().backdropColor==std::optional(Color{255,99,71}));
  CHECK(scrimPaint({255,99,71}));
  dialog.setCss("background-color:gold");
  CHECK(dialog.style().backdropColor==std::optional(Color{255,215,0}));
  dialog.setClasses({"host"});CHECK(dialog.style().backdropColor==std::optional(Color{218,112,214}));
  dialog.setClasses({"clear"});CHECK(dialog.style().backdropColor==std::optional(Color{0,0,0,0}));
  dialog.setClasses({"reset"});CHECK(!dialog.style().backdropColor);CHECK(dialog.isOpen());
  c.setStyleSheet("@layer base {Dialog:modal::backdrop {background-color:currentColor;color:teal}} @layer later {Dialog:modal::backdrop {background-color:red;background-color:revert-layer;color:tomato}}");
  CHECK(dialog.style().backdropColor==std::optional(Color{255,99,71}));
}

TEST_CASE("Rich inline currentcolor preserves computed background inheritance and actual host ink", "[css]") {
  using namespace ui;using core::RichText;using core::InlineTag;using core::InlineColor;using graphics::Color;
  auto span=[](std::string value,RichText content) {
    return RichText::mark(InlineTag::Span,std::move(content),{{"style",std::move(value)}});
  };
  auto rich=RichText::join("Plain ",span("background-color:currentColor",RichText::text("Host ")),
    span("background-color:currentColor;color:red",RichText::join("Red ",
      span("color:blue",RichText::text("Blue ")),
      span("background-color:inherit;color:gold",RichText::text("Gold ")),
      span(R"(--ink:CURRENTCOLOR;background-color:var(--ink);color:currentColor)",RichText::text("Inherited ")),
      span("background-color:inherit;color:initial",RichText::text("Initial ")))),
    span("background-color:inherit;color:orchid",RichText::text("Paragraph ")));
  detail::RichFontBase base{16};base.effectiveForeground=Color{0,128,128};
  base.initialForeground=Color{20,30,40};base.backgroundCurrentColor=true;
  const auto runs=rich.runs(true,detail::richCssResolver(base,{}));
  auto run=[&](std::string_view text)->const core::RichText::Run& {
    const auto it=std::ranges::find_if(runs,[&](const auto& r){return r.text.find(text)!=std::string::npos;});
    REQUIRE(it!=runs.end());return *it;
  };
  CHECK_FALSE(run("Plain").style.foreground);CHECK_FALSE(run("Plain").style.background);
  CHECK_FALSE(run("Host").style.foreground);CHECK(run("Host").style.background==InlineColor{0,128,128,255});
  CHECK(run("Red").style.background==InlineColor{255,0,0,255});
  CHECK(run("Blue").style.foreground==InlineColor{0,0,255,255});CHECK(run("Blue").style.background==InlineColor{255,0,0,255});
  CHECK(run("Gold").style.background==InlineColor{255,215,0,255});
  CHECK(run("Inherited").style.foreground==InlineColor{255,0,0,255});
  CHECK(run("Inherited").style.background==InlineColor{255,0,0,255});
  CHECK(run("Initial").style.background==InlineColor{20,30,40,255});
  CHECK(run("Paragraph").style.background==InlineColor{218,112,214,255});
  Context c;Theme theme;theme.label.foreground={20,30,40};c.setTheme(theme);
  auto& root=c.createElement<Panel>();auto& para=root.createElement<P>();para.setRichText(rich);
  para.setCss("color:teal;background-color:currentColor");c.resize({800,200});c.layout();
  auto paints=[&](InlineColor bg) {
    c.layout();graphics::DisplayList display;graphics::Canvas canvas(display);c.paint(canvas);
    return std::ranges::any_of(display.commands(),[&](const auto& command) {
      auto r=std::get_if<graphics::DrawGlyphRun>(&command);return r&&r->run.background==bg;
    });
  };
  CHECK(paints({0,128,128,255}));CHECK(paints({255,215,0,255}));
  CHECK(paints({218,112,214,255}));CHECK(paints({20,30,40,255}));
  para.setCss("color:tomato;background-color:currentColor");
  CHECK(paints({255,99,71,255}));CHECK_FALSE(paints({0,128,128,255}));
}

TEST_CASE("CSS math computes known native geometry, relative fonts and pure percentages", "[css]") {
  using namespace ui;
  Context c;auto& root=c.createElement<Panel>();auto& card=root.createElement<Panel>();
  card.setId("math");auto& child=card.createElement<Label>("math");
  c.setStyleSheet(R"css(:root {font-size:16px;line-height:1.5;padding:0px}
    #math { --step:2px; font-size:calc(100% + 4px); line-height:calc(1.5 * 2);
      width:clamp(100px, 50vw, 280px); height:calc(50% * 2);
      padding:calc(1em + var(--step)) min(10px, 1rem);
      margin-inline:calc(2px + 3px) max(6px, 4px);
      border-radius:calc(4px + 2px) / calc(8px / 2);
      outline:solid calc(1px + 1px) red;
      outline-offset:calc(1px - 3px); }
    #math > Label {font-size:calc(50% + 2px); width:calc(50% / 2);}
    Panel#math::before {content:"";width:calc(1lh + 2px);height:min(2rem,30px)}
  )css");
  c.resize({600,400});c.layout();
  CHECK(card.style().font.size==20);
  CHECK(card.style().font.lineHeight==(text::LineHeight{text::LineHeight::Kind::Factor,3}));
  CHECK(card.style().width==280);CHECK(card.bounds().width==280);
  CHECK(card.style().padding.top==22);CHECK(card.style().padding.left==10);
  CHECK(card.style().margin.value_or(Insets{}).left==5);CHECK(card.style().margin.value_or(Insets{}).right==6);
  CHECK(card.style().generatedText[0].limits.min==(Size{62,30}));
  CHECK(child.style().font.size==12);CHECK(child.style().percentages.width==.25);
  c.resize({400,400});c.layout();CHECK(card.bounds().width==200);
  root.setCss("font-size:20px");c.layout();CHECK(card.style().font.size==24);CHECK(card.style().padding.top==26);
  CHECK_THROWS(card.setCss("width:calc(2px * 2px)"));
  card.setCss("width:calc(50% + 2px)");c.layout();CHECK(card.bounds().width==202);
  card.setCss("width:calc(1px - 30px)");c.layout();CHECK(card.style().width==0);
  card.setCss("width:calc(var(--missing) + 10px)");c.layout();CHECK(!card.style().width);
}

TEST_CASE("Mixed CSS size expressions reflow with real parent geometry", "[css]") {
  using namespace ui;
  Context c;auto& root=c.createElement<Panel>();auto& parent=root.createElement<Panel>();
  auto& child=parent.createElement<Label>("math");parent.setId("container");child.setId("mixed");
  c.setStyleSheet(R"css(:root {padding:0px;font-size:20px}
    #container {padding:0px;width:calc(100% - 40px);height:200px}
    @layer lower,upper;
    @layer lower {#mixed {inline-size:clamp(80px,calc(50% + 1em),200px);block-size:calc(50% - 10px)}}
    @layer upper {#mixed {width:40px;width:revert-layer}}
  )css");
  c.resize({400,400});c.layout();
  CHECK(parent.bounds().width==360);
  CHECK(child.bounds().width==200);CHECK(child.bounds().height==90);
  CHECK(child.style().percentages.widthMath);CHECK(!child.style().width);
  CHECK(!child.style().percentages.width);
  c.resize({300,400});c.layout();CHECK(parent.bounds().width==260);CHECK(child.bounds().width==150);
  root.setCss("font-size:24px;padding:0px");c.layout();CHECK(child.bounds().width==154);
  child.setCss("width:10px; min-inline-size:calc(25% + 15px);max-width:calc(50% - 10px);height:100px;max-height:calc(50% - 10px)");
  c.layout();CHECK(child.bounds().width==80);CHECK(child.bounds().height==90);
  child.setCss("--size:calc(100% - 24px);width:var(--size);height:20px");
  c.layout();CHECK(child.bounds().width==236);CHECK(!child.style().percentages.minWidthMath);
  child.setCss("width:42px;height:20px");c.layout();CHECK(child.bounds().width==42);CHECK(!child.style().percentages.widthMath);
  child.setCss("width:calc(10% - 100px);height:20px");c.layout();CHECK(child.bounds().width==0);
  child.setCss("width:revert;height:20px");c.layout();CHECK(!child.style().percentages.widthMath);
  child.setCss("font-size:16px;width:50%;height:auto");parent.setCss("padding:0px;height:auto");c.layout();const auto natural=child.bounds().height;
  child.setCss("font-size:16px;width:50%;height:calc(50% + 2px)");
  c.layout();CHECK(child.bounds().height==natural);
  parent.setCss("padding:0px;height:100px");c.layout();CHECK(child.bounds().height==52);
  parent.setCss("padding:0px;height:auto");c.layout();CHECK(child.bounds().height==natural);
}

TEST_CASE("Mixed generated box sizes use the originating content reference", "[css]") {
  using namespace ui;
  Context c;auto& root=c.createElement<Panel>();auto& child=root.createElement<Label>("Text");
  root.setCss("padding:10px;gap:4px");
  c.setStyleSheet("Panel::before {content:'';width:calc(100% - 24px);height:clamp(20px,calc(25% + 2px),60px);background-color:red}");
  auto check=[&](float w,float h) {
    c.layout();
    const auto computed=root.style();const auto& spec=computed.generatedText[0];
    CHECK(spec.relativeGeometry());CHECK(spec.resolvedLimits({w,h}).min==(Size{w-24,std::clamp(h*.25f+2,20.f,60.f)}));
    graphics::DisplayList list;graphics::Canvas canvas(list);c.paint(canvas);
    bool found=false;for(auto& command:list.commands())if(auto r=std::get_if<graphics::DrawRect>(&command);r&&r->paint.color==graphics::Color{255,0,0}) {
      found=true;CHECK(r->rect.width==w-24);CHECK(r->rect.height==std::clamp(h*.25f+2,20.f,60.f));
    }
    CHECK(found);CHECK(child.bounds().y==10+std::clamp(h*.25f+2,20.f,60.f)+4);
  };
  c.resize({240,200});check(220,180);
  c.resize({320,260});check(300,240);
}

TEST_CASE("Advanced CSS math retains stepped geometry and supports scalar font calculations", "[css]") {
  using namespace ui;
  Context c;auto& root=c.createElement<Panel>();auto& card=root.createElement<Panel>();card.setId("advanced");
  auto& label=card.createElement<Label>("math");
  c.setStyleSheet(R"css(:root{padding:0px;font-size:20px}
    #advanced {width:round(up,calc(50% + 10px),20px);height:hypot(60px,80px);padding:mod(calc(10% + 3px),10px);
      border-radius:abs(calc(20% - 25px));line-height:round(1.7)}
    #advanced > Label {font-size:round(up,calc(50% + 2px),5px)}
  )css");
  c.resize({420,300});c.layout();
  CHECK(card.bounds().width==220);CHECK(card.bounds().height==100);
  CHECK(card.style().padding.left==5);CHECK(label.style().font.size==15);
  CHECK(card.style().font.lineHeight==(text::LineHeight{text::LineHeight::Kind::Factor,2}));
  auto radius=detail::resolveCornerRadii(card.style().frame,{220,100});
  CHECK(radius[0]==(detail::CornerRadius{19,5}));
  c.resize({460,300});c.layout();CHECK(card.bounds().width==240);CHECK(card.style().padding.left==9);
  card.setCss("width:calc(20px * (1 + sign(50% - 200px)));padding:0px");
  c.resize({380,300});c.layout();CHECK(card.bounds().width==0);
  c.resize({460,300});c.layout();CHECK(card.bounds().width==40);
  CHECK_THROWS(card.setCss("width:sign(50% - 2px)"));
  CHECK_THROWS(card.setCss("padding:sign(50% - 2px)"));
  card.setCss("width:round(10px,0px)");c.layout();CHECK(card.bounds().width==0);
  card.setCss("width:rem(var(--unknown),2px)");c.layout();CHECK(!card.style().percentages.widthMath);
}
TEST_CASE("Exponential CSS calculations drive native geometry and font sizes", "[css]") {
  using namespace ui;
  Context c;auto& root=c.createElement<Panel>();auto& card=root.createElement<Panel>();
  card.setId("exponential");auto& label=card.createElement<Label>("math");
  c.setStyleSheet(R"css(:root{padding:0px;font-size:16px}
    #exponential {--ratio:2;width:calc(40px * pow(var(--ratio),sign(50% - 200px)));
      height:calc(25px * sqrt(16));line-height:log(8,2);padding:calc(1px * exp(log(4)))}
    #exponential > Label {font-size:calc(1rem * pow(2,1))}
  )css");
  c.resize({380,300});c.layout();CHECK(card.bounds().width==20);CHECK(card.bounds().height==100);
  CHECK(card.style().font.lineHeight==(text::LineHeight{text::LineHeight::Kind::Factor,3}));
  CHECK(card.style().padding.top==4);CHECK(label.style().font.size==32);
  c.resize({400,300});c.layout();CHECK(card.bounds().width==40);
  c.resize({460,300});c.layout();CHECK(card.bounds().width==80);
  card.setCss("width:calc(10px * round(pi));padding:0px");c.layout();CHECK(card.bounds().width==30);
  CHECK_THROWS(card.setCss("width:pow(2,sign(50% - 100px))"));
  card.setCss("width:calc(1px * sqrt(-1))");c.layout();CHECK(card.bounds().width==0);
  card.setCss("width:var(--unknown)");c.layout();CHECK(!card.style().percentages.widthMath);
}
TEST_CASE("Trigonometric CSS calculations reflow native geometry", "[css]") {
  using namespace ui;
  Context c;auto& root=c.createElement<Panel>();auto& card=root.createElement<Panel>();
  card.setId("trig");auto& label=card.createElement<Label>("math");
  c.setStyleSheet(R"css(:root{padding:0px;font-size:16px}
    #trig {--angle:.25turn;width:calc(100px * cos(atan2(50% - 100px,100px)));
      height:calc(80px * sin(var(--angle)));line-height:calc(1 + sin(90deg));
      padding:calc(8px * tan(45deg))}
    #trig > Label {font-size:calc(2rem * sin(100grad))}
  )css");
  c.resize({200,300});c.layout();CHECK(card.bounds().width==100);CHECK(card.bounds().height==80);
  CHECK(card.style().font.lineHeight==(text::LineHeight{text::LineHeight::Kind::Factor,2}));
  CHECK(card.style().padding.top==8);CHECK(label.style().font.size==32);
  c.resize({400,300});c.layout();CHECK(std::abs(card.bounds().width-70.710678f)<.01f);
  card.setCss("width:calc(20px * sin(asin(1)));padding:0px");c.layout();CHECK(card.bounds().width==20);
  CHECK_THROWS(card.setCss("width:atan2(50%,100px)"));
  CHECK_THROWS(card.setCss("height:calc(90deg)"));
  CHECK_THROWS(card.setCss("padding:asin(1)"));
  CHECK_THROWS(card.setCss("font-size:atan(1)"));
  CHECK_THROWS(card.setCss("line-height:acos(1)"));
  CHECK_THROWS(card.setCss("width:calc(1px * sin(1px))"));
  card.setCss("width:var(--unknown)");c.layout();CHECK(!card.style().percentages.widthMath);
}
TEST_CASE("Typed CSS dimensional ratios reflow native layout and font metrics", "[css]") {
  using namespace ui;
  Context c;auto& root=c.createElement<Panel>();auto& card=root.createElement<Panel>();
  card.setId("ratio");auto& label=card.createElement<Label>("math");
  c.setStyleSheet(R"css(:root{padding:0px;font-size:16px}
    #ratio {width:calc(10px * ((50% + 10px) / 10px));
      height:calc(40px * (.5turn / 90deg));padding:calc(2px * (50% / 25%));
      line-height:calc(24px / 16px)}
    #ratio > Label {font-size:calc(1rem * (100vw / 200px))}
  )css");
  c.resize({200,300});c.layout();CHECK(card.bounds().width==110);CHECK(card.bounds().height==80);
  CHECK(card.style().font.lineHeight==(text::LineHeight{text::LineHeight::Kind::Factor,1.5f}));
  CHECK(card.style().padding.top==4);CHECK(label.style().font.size==16);
  c.resize({400,300});c.layout();CHECK(card.bounds().width==210);CHECK(label.style().font.size==32);
  card.setCss("width:calc(10px * (100px / 50%));padding:0px");c.layout();CHECK(card.bounds().width==5);
  c.resize({200,300});c.layout();CHECK(card.bounds().width==10);
  CHECK_THROWS(card.setCss("width:calc(20px / 10px)"));
  CHECK_THROWS(card.setCss("width:calc(10px * (1deg / 1px))"));
  card.setCss("width:calc(10px * (1px / 0px))");c.layout();CHECK(card.style().width==262144);
  card.setCss("width:calc(20px * (50% / (50% - 100px)))");c.layout();
  CHECK(card.style().percentages.widthMath);CHECK(card.style().percentages.widthMath.resolve(200)==262144);
  c.resize({400,300});c.layout();CHECK(card.bounds().width==40);
  card.setCss("width:42px");c.layout();CHECK(card.bounds().width==42);CHECK(!card.style().percentages.widthMath);
}
TEST_CASE("Compound CSS dimensions cancel before native layout and font use", "[css]") {
  using namespace ui;
  Context c;auto& root=c.createElement<Panel>();auto& card=root.createElement<Panel>();
  card.setId("compound");auto& label=card.createElement<Label>("math");
  c.setStyleSheet(R"css(:root{padding:0px;font-size:16px}
    #compound {width:calc((50% * 10px + 10px * 10px) / 10px);
      height:calc(10px * 20px / 5px);padding:calc(10px * 2px / 5px);
      line-height:calc((24px * 1rad) / (16px * 1rad))}
    #compound > Label {font-size:calc(2rem * 10px / 20px)}
  )css");
  c.resize({200,300});c.layout();CHECK(card.bounds().width==110);CHECK(card.bounds().height==40);
  CHECK(card.style().font.lineHeight==(text::LineHeight{text::LineHeight::Kind::Factor,1.5f}));
  CHECK(card.style().padding.top==4);CHECK(label.style().font.size==16);
  c.resize({400,300});c.layout();CHECK(card.bounds().width==210);
  card.setCss("width:calc(10px * 20px / (50% * 2px) * 10px);padding:0px");
  c.layout();CHECK(card.bounds().width==5);
  c.resize({200,300});c.layout();CHECK(card.bounds().width==10);
  CHECK_THROWS(card.setCss("width:calc(20px * 10px)"));
  CHECK_THROWS(card.setCss("width:calc((1px * 1px + 1px * 1deg) / 1px)"));
  CHECK_THROWS(card.setCss("font-size:calc(1px * 1px)"));
  CHECK_THROWS(card.setCss("line-height:calc(1 / 1px)"));
  card.setCss("width:calc(2 * (1 / 4px) * 20px * 4px)");c.layout();CHECK(card.bounds().width==40);
  CHECK(!card.style().percentages.widthMath);
}
TEST_CASE("CSS omitted clamp bounds reflow native dimensions and fonts", "[css]") {
  using namespace ui;
  Context c;auto& root=c.createElement<Panel>();auto& card=root.createElement<Panel>();
  card.setId("unbounded");auto& label=card.createElement<Label>("math");
  c.setStyleSheet(R"css(:root{padding:0px;font-size:16px}
    #unbounded {--lower:none;width:clamp(var(--lower),50% + 10px,120px);
      height:clamp(80px,50%,none);font-size:clamp(16px,5vw,none);
      line-height:clamp(none,2,1.5);padding:clamp(none,4px,none)}
    #unbounded > Label {font-size:clamp(none,2rem,none)}
  )css");
  c.resize({200,300});c.layout();CHECK(card.bounds().width==110);CHECK(card.bounds().height==150);
  CHECK(card.style().font.size==16);CHECK(label.style().font.size==32);
  CHECK(card.style().font.lineHeight==(text::LineHeight{text::LineHeight::Kind::Factor,1.5f}));
  CHECK(card.style().padding.top==4);
  c.resize({400,100});c.layout();CHECK(card.bounds().width==120);CHECK(card.bounds().height==80);
  CHECK(card.style().font.size==20);
  card.setCss("width:clamp(none,50% + 10px,none)");c.layout();CHECK(card.bounds().width==210);
  CHECK(card.style().percentages.widthMath);
  card.setCss("width:clamp(250px,50%,none)");c.layout();CHECK(card.bounds().width==250);
  CHECK_THROWS(card.setCss("width:clamp(none,none,120px)"));
  CHECK_THROWS(card.setCss("width:clamp(none,5px,1)"));
  CHECK_THROWS(card.setCss("padding:clamp(none,1deg,none)"));
  card.setCss("width:42px");c.layout();CHECK(card.bounds().width==42);CHECK(!card.style().percentages.widthMath);
}
TEST_CASE("CSS nonfinite intermediate math stays isolated from native geometry", "[css]") {
  using namespace ui;
  Context c;auto& root=c.createElement<Panel>();auto& card=root.createElement<Panel>();
  card.setId("special");auto& label=card.createElement<Label>("math");
  c.setStyleSheet(R"css(:root{padding:0px;font-size:16px}
    #special {width:calc(20px * min(5,10px / (50% - 50px)));
      height:min(80px,1px / 0);padding:calc(10px / infinity);
      line-height:max(1.5,-infinity)}
    #special > Label {font-size:min(2rem,infinity * 1px)}
  )css");
  c.resize({100,300});c.layout();CHECK(card.bounds().width==100);CHECK(card.bounds().height==80);
  CHECK(card.style().padding.top==0);CHECK(label.style().font.size==32);
  CHECK(card.style().font.lineHeight==(text::LineHeight{text::LineHeight::Kind::Factor,1.5f}));
  c.resize({200,300});c.layout();CHECK(card.bounds().width==4);
  card.setCss("width:min(100px,50% + infinity * 1px)");c.layout();CHECK(card.bounds().width==100);
  card.setCss("width:calc(infinity * 1px);max-width:100px");c.layout();CHECK(card.style().width==262144);CHECK(card.bounds().width==100);
  card.setCss("width:calc(NaN * 1px)");c.layout();CHECK(card.bounds().width==0);
  CHECK_THROWS(card.setCss("font-size:calc(NaN)"));
  card.setCss("width:calc(50% + NaN * 1px)");c.layout();
  CHECK(card.style().percentages.widthMath);CHECK(card.style().percentages.widthMath.resolve(200)==0);
  CHECK(card.bounds().width==0);
  CHECK(std::isfinite(card.bounds().width));CHECK(std::isfinite(card.bounds().height));
  card.setCss("width:42px");c.layout();CHECK(card.bounds().width==42);CHECK(!card.style().percentages.widthMath);
}
TEST_CASE("CSS final NaN becomes typed native zero after layout resolution", "[css]") {
  using namespace ui;
  Context c;auto& root=c.createElement<Panel>();auto& card=root.createElement<Panel>();card.setId("nan");
  auto& label=card.createElement<Label>("math");
  c.setStyleSheet(R"css(:root{padding:0px;font-size:16px}
    #nan {width:calc(10px * sqrt(sign(50% - 50px)));height:calc(NaN * 1px);
      padding:round(4px,0px);line-height:calc(NaN);border-radius:calc(NaN * 1px)}
    #nan > Label {font-size:calc(1rem * (1 + sign(-1 * 0)))}
  )css");
  c.resize({50,300});c.layout();CHECK(card.bounds().width==0);CHECK(card.bounds().height==0);
  CHECK(card.style().padding.top==0);CHECK(label.style().font.size==16);
  CHECK(card.style().font.lineHeight==(text::LineHeight{text::LineHeight::Kind::Factor,0}));
  CHECK(detail::resolveCornerRadii(card.style().frame,{100,100})[0]==detail::CornerRadius{});
  c.resize({200,300});c.layout();CHECK(card.bounds().width==10);
  CHECK_THROWS(card.setCss("width:calc(NaN)")); // scalar NaN is a number, invalid for width
}
TEST_CASE("CSS geometry clamps infinite and oversized values at used-value boundaries", "[css]") {
  using namespace ui;
  Context c;auto& root=c.createElement<Panel>();auto& card=root.createElement<Panel>();card.setId("range");
  c.setStyleSheet(R"css(:root{padding:0px}
    #range {width:calc(infinity * 1px);max-width:120px;height:calc(-infinity * 1px);
      outline-offset:calc(-infinity * 1px);border-radius:calc(infinity * 1px)}
  )css");
  c.resize({400,300});c.layout();
  CHECK(card.style().width==262144);CHECK(card.bounds().width==120);CHECK(card.bounds().height==0);
  CHECK(card.style().frame.offset==-262144);
  CHECK(detail::resolveCornerRadii(card.style().frame,{80,40},card.style().radius)[0]==(detail::CornerRadius{20,20}));
  card.setCss("width:calc(infinity * 50%);height:40px;padding:calc(1e30px);margin:calc(-infinity * 1px);gap:calc(infinity * 1px)");
  c.layout();CHECK(card.style().percentages.widthMath.resolve(0)==0);
  CHECK(card.style().percentages.widthMath.resolve(200)==262144);
  CHECK(card.style().padding.top==262144);CHECK(card.style().margin.value_or(Insets{}).top==0);
  CHECK(card.style().gap==262144);
  card.setCss("width:100000000%;height:40px;padding:0px");c.layout();CHECK(card.bounds().width==120);
  card.setCss("width:40px;max-width:none");c.layout();CHECK(card.bounds().width==40);
  CHECK(card.style().maxWidth==unbounded); // distinct explicit sentinel
  card.setCss("font-size:calc(infinity * 1px)");c.layout();CHECK(card.style().font.size==1024);
}
TEST_CASE("CSS typography ranges distinguish inherited factors and lengths", "[css][text]") {
  using namespace ui;using LH=text::LineHeight;using Kind=LH::Kind;
  Context c;auto& root=c.createElement<Panel>();auto& card=root.createElement<Panel>();
  c.setStyleSheet(":root{font-size:16px;line-height:calc(infinity)}");
  c.resize({400,300});c.layout();
  CHECK(root.style().font.lineHeight==(LH{Kind::Factor,256}));
  CHECK(card.style().font.lineHeight==(LH{Kind::Factor,256}));
  card.setCss("font-size:calc(infinity * 50%);line-height:calc(infinity * 50%)");
  c.layout();CHECK(card.style().font.size==1024);
  CHECK(card.style().font.lineHeight==(LH{Kind::Length,262144}));
  card.setCss("font-size:1e30px;line-height:1e30");c.layout();
  CHECK(card.style().font.size==1024);CHECK(card.style().font.lineHeight==(LH{Kind::Factor,256}));
  card.setCss("font-size:200%;line-height:400px");c.layout();
  CHECK(card.style().font.size==32);CHECK(card.style().font.lineHeight==(LH{Kind::Length,400}));
  card.setCss("font-size:1rem;line-height:calc(-infinity * 1px)");c.layout();
  CHECK(card.style().font.lineHeight==(LH{Kind::Length,0}));
  card.setCss("line-height:calc(NaN)");c.layout();CHECK(card.style().font.lineHeight==(LH{Kind::Factor,0}));
  CHECK_THROWS(card.setCss("line-height:-2"));
  CHECK_THROWS(card.setCss("line-height:-2px"));
  CHECK_THROWS(card.setCss("font-size:-2px"));
  CHECK_THROWS(card.setCss("line-height:calc(infinity * 1deg)"));
  // Exercise actual text layout only with a moderate recovered value.
  card.setCss("font-size:min(20px,infinity * 1px);line-height:min(2,infinity)");c.layout();
  text::TextLayoutEngine engine;auto font=card.style().font;
  const auto laid=engine.layout("A\nB",font);
  REQUIRE(laid.runs.size()==2);
  CHECK(std::abs(laid.runs[1].origin.y-laid.runs[0].origin.y-40)<.01f);
}
TEST_CASE("Plain zero text projection matches SDL natural text line boxes", "[css][text]") {
  using LH=text::LineHeight;using Kind=LH::Kind;
  text::TextLayoutEngine engine;text::FontDescriptor font{"Sans",0};
  for(auto line:{LH{Kind::Normal,0},LH{Kind::Factor,2},LH{Kind::Length,20}}) {
    font.lineHeight=line;
    for(const std::string value:{"A水😀","one\ntwo","one\r\ntwo","first\nsecond\n"}) {
      const auto native=engine.layout(value,font);
      auto projection=ui::detail::plainZeroTextSize(0,line,false,value);
      REQUIRE(projection);CHECK(*projection==native.size);
      CHECK(native.runs.empty());
    }
  }
  CHECK(!ui::detail::plainZeroTextSize(16,{},false,"visible"));
  CHECK(!ui::detail::plainZeroTextSize(0,{},true,"positive rich descendants"));
}
TEST_CASE("Uniform rich zero caption projection agrees with native zero text layout", "[css][text]") {
  using core::RichText;using LH=text::LineHeight;using Kind=LH::Kind;
  using ui::detail::richRunFontSize;using ui::detail::uniformZeroRichTextSize;
  text::TextLayoutEngine engine;text::FontDescriptor font{"Sans",0};
  font.lineHeight=LH{Kind::Length,20};
  std::vector<RichText::Run> runs{{"plain ",{}},{"水😀\n",{.fontSize=0}},{"second",{.fontSize=0}}};
  auto projection=uniformZeroRichTextSize(0,font.lineHeight,runs);
  REQUIRE(projection);const auto zero=engine.layout(runs,font);
  CHECK(*projection==zero.size);CHECK(zero.runs.empty());CHECK(zero.size.height==40);
  runs.push_back({"positive",{.fontSize=24}});
  CHECK(!uniformZeroRichTextSize(0,font.lineHeight,runs));
  CHECK(richRunFontSize(0,runs.back().style)==24);
  const auto mixed=engine.layout(runs,font);REQUIRE(!mixed.runs.empty());
  CHECK(mixed.runs.back().fontSize==24);
  CHECK(!uniformZeroRichTextSize(16,font.lineHeight,runs));
  runs.pop_back();runs[1].style.lineHeight=LH{Kind::Length,30};
  CHECK(!uniformZeroRichTextSize(0,font.lineHeight,runs));
  runs[1].style.lineHeight.reset();runs[1].style.link=1;
  CHECK(!uniformZeroRichTextSize(0,font.lineHeight,runs));
}
TEST_CASE("Zero native font size retains text positions and independent line height", "[css][text]") {
  using LH=text::LineHeight;using Kind=LH::Kind;
  text::TextLayoutEngine engine;text::FontDescriptor font{"Sans",0};
  const std::string value="A水😀\nB";
  auto zero=engine.layout(value,font);
  CHECK(zero.size==(core::Size<float>{0,0}));CHECK(zero.runs.empty());
  CHECK(zero.cursor(value.size()).height==0);CHECK(zero.cursor(1).x==0);
  CHECK_THROWS(zero.cursor(2)); // UTF-8 byte in the middle of 水
  CHECK(zero.aligned(100).runs.empty());
  font.lineHeight=LH{Kind::Length,20};
  zero=engine.layout(value,font);
  CHECK(zero.size==(core::Size<float>{0,40}));CHECK(zero.runs.empty());
  CHECK(zero.cursor(value.size()).y>zero.cursor(0).y);
  font.size=16;font.lineHeight.reset();
  auto visible=engine.layout(value,font);
  CHECK(visible.size.width>0);CHECK(!visible.runs.empty());
}

TEST_CASE("Zero font-size CSS inherits computed metrics without hiding frames", "[css][text]") {
  using namespace ui;Context c;auto& root=c.createElement<Panel>();
  auto& card=root.createElement<Panel>();auto& label=card.createElement<Label>("A水😀");
  auto& recovered=card.createElement<Label>("Visible");
  root.setCss("font-size:16px;padding:0px");
  card.setCss("font-size:calc(NaN * 1px);padding:4px;gap:0px");
  label.setCss("font-size:200%;width:40px;height:20px;padding:1ch;line-height:2lh;background-color:red");
  recovered.setCss("font-size:1rem");
  c.resize({200,160});c.layout();
  CHECK(card.style().font.size==0);CHECK(label.style().font.size==0);
  CHECK(label.style().padding.top==0);CHECK(label.style().font.lineHeight==(text::LineHeight{text::LineHeight::Kind::Length,0}));
  CHECK(recovered.style().font.size==16);
  graphics::DisplayList list;graphics::Canvas canvas(list);c.paint(canvas);
  bool frame=false;size_t glyphs=0;
  for(const auto& command:list.commands()) {
    if(auto r=std::get_if<graphics::DrawRect>(&command);r&&r->paint.color==graphics::Color{255,0,0})frame=true;
    if(auto g=std::get_if<graphics::DrawGlyphRun>(&command)) {CHECK(g->run.fontSize>0);glyphs+=g->run.glyphs.size();}
  }
  CHECK(frame);CHECK(glyphs==7);
  card.setCss("font-size:calc(-infinity * 1px)");c.layout();CHECK(label.style().font.size==0);
  card.setCss("font-size:10px");c.layout();CHECK(label.style().font.size==20);CHECK(label.style().padding.top>0);
  root.setCss("font-size:0");card.setCss("font-size:1rem");c.layout();
  CHECK(card.style().font.size==0);CHECK(recovered.style().font.size==0);
}

TEST_CASE("Rich runs can collapse to zero and recover from a zero-sized paragraph", "[css][text]") {
  using core::RichText;using core::InlineTag;
  auto span=[](std::string value,RichText child) {
    return RichText::mark(InlineTag::Span,std::move(child),{{"style",std::move(value)}});
  };
  text::TextLayoutEngine engine;
  ui::detail::RichFontBase base{0};base.rootSize=16;
  base.measure=[&](text::FontDescriptor f){return ui::detail::cssFontMetrics(engine.fontMetrics(f),f.size);};
  auto rich=span("font-size:12px",span("font-size:2em",RichText::text("Visible")));
  const auto runs=rich.runs(true,ui::detail::richCssResolver(base,{}));
  REQUIRE(runs.size()==1);CHECK(runs[0].style.fontSize==24);
  text::FontDescriptor font{"Sans",0};
  auto laid=engine.layout(runs,font);
  REQUIRE(!laid.runs.empty());CHECK(laid.runs[0].fontSize==24);CHECK(laid.size.width>0);
  base.size=16;font.size=16;
  auto hidden=span("font-size:0",RichText::text("A水😀"));
  auto collapsed=hidden.runs(true,ui::detail::richCssResolver(base,{}));
  CHECK(collapsed[0].style.fontSize==0);
  laid=engine.layout(collapsed,font);
  CHECK(laid.runs.empty());CHECK(laid.size.width==0);
  auto mixed=RichText::join(RichText::text("A"),hidden,RichText::text("Z"));
  auto mixedRuns=mixed.runs(true,ui::detail::richCssResolver(base,{}));
  laid=engine.layout(mixedRuns,font);
  size_t glyphCount=0;for(const auto& run:laid.runs)for(const auto& glyph:run.glyphs) {
    ++glyphCount;CHECK((glyph.cluster==0||glyph.cluster==9));
  }
  CHECK(glyphCount==2);CHECK(laid.cursor(1).x==laid.cursor(9).x);
  base.size=0;font.size=0;
  auto ruby=RichText::mark(InlineTag::Ruby,RichText::join(RichText::text("水"),
    RichText::mark(InlineTag::Rt,RichText::text("shuǐ"))));
  laid=engine.layout(ruby.runs(true,ui::detail::richCssResolver(base,{})),font);
  CHECK(laid.runs.empty());CHECK(laid.size==(core::Size<float>{0,0}));
}
TEST_CASE("Explicit line-height controls actual native multiline text layout", "[css][text]") {
  text::TextLayoutEngine engine;
  text::FontDescriptor font{"Sans",20};
  const auto natural=engine.layout("A\nA\nA",font);
  const auto measured=engine.fontMetrics(font);
  REQUIRE(measured.naturalLineHeight);
  font.lineHeight=text::LineHeight{text::LineHeight::Kind::Length,40};
  const auto fixed=engine.layout("A\nA\nA",font);
  CHECK(fixed.size.height>natural.size.height);
  REQUIRE(fixed.runs.size()==3);
  CHECK(std::abs(fixed.runs[1].origin.y-fixed.runs[0].origin.y-40)<.01f);
  CHECK(std::abs(fixed.runs[2].origin.y-fixed.runs[1].origin.y-40)<.01f);
  CHECK(std::abs(fixed.size.height-120)<.01f);
  CHECK(fixed.hitTest({fixed.cursor(2).x,fixed.cursor(2).y+1})==2);
  CHECK(engine.fontMetrics(font)==measured);
  font.lineHeight=text::LineHeight{text::LineHeight::Kind::Factor,2};
  CHECK(engine.layout("A\nA\nA",font).size==fixed.size);
  font.size=25;
  CHECK(std::abs(engine.layout("A\nA\nA",font).size.height-150)<.01f);
  font.lineHeight=text::LineHeight{};
  CHECK(engine.layout("A\nA\nA",font).size.height<150);
}

TEST_CASE("Rich inline line-height cascades independently and changes native baselines", "[css][text]") {
  using core::RichText;using core::InlineTag;using LH=core::LineHeight;
  text::TextLayoutEngine engine;
  ui::detail::RichFontBase base{20};
  base.lineHeight=LH{LH::Kind::Factor,1.5f};
  base.rootSize=16;
  base.rootLine=[] {return std::optional<float>(24);};
  base.measure=[&](text::FontDescriptor f) {return ui::detail::cssFontMetrics(engine.fontMetrics(f),f.size);};
  auto span=[](std::string value,RichText child) {
    return RichText::mark(InlineTag::Span,std::move(child),{{"style",std::move(value)}});
  };
  auto rich=span("line-height:2;font-size:30px",span("font-size:1lh",RichText::text("factor")));
  auto resolver=[&](const RichText& value) {
    return value.runs(true,ui::detail::richCssResolver(base,{}));
  };
  auto runs=resolver(rich);
  REQUIRE(runs.size()==1);
  CHECK(runs[0].style.scale==3);
  CHECK(runs[0].style.lineHeight==(LH{LH::Kind::Factor,2}));
  rich=span("line-height:125%;font-size:40px",span("font-size:1rlh",RichText::text("length")));
  runs=resolver(rich);REQUIRE(runs.size()==1);
  CHECK(runs[0].style.scale==1.2f);
  CHECK(runs[0].style.lineHeight==(LH{LH::Kind::Length,50}));
  rich=span("line-height:2lh",span("line-height:normal",RichText::text("normal")));
  runs=resolver(rich);CHECK(runs[0].style.lineHeight==LH{});
  rich=span("--h:0;line-height:var(--h)",RichText::text("zero"));
  runs=resolver(rich);CHECK(runs[0].style.lineHeight==(LH{LH::Kind::Factor,0}));
  rich=span("font-size:calc(infinity * 1px);line-height:calc(infinity)",RichText::text("bounded"));
  runs=resolver(rich);REQUIRE(runs.size()==1);
  CHECK(runs[0].style.scale==51.2f);
  CHECK(runs[0].style.lineHeight==(LH{LH::Kind::Factor,256}));
  rich=span("font-size:40px;line-height:calc(infinity * 50%)",RichText::text("length"));
  runs=resolver(rich);CHECK(runs[0].style.lineHeight==(LH{LH::Kind::Length,262144}));
  CHECK_THROWS(ui::detail::parseRichDeclarations("line-height:-2"));
  // Pango actual mixed run geometry, not only the retained computed value.
  text::FontDescriptor font{"Sans",20};font.lineHeight=LH{LH::Kind::Length,30};
  std::vector<RichText::Run> lines{{"A\n",{}},{"B\n",{.lineHeight=LH{LH::Kind::Length,70}}},{"C",{}}};
  const auto expanded=engine.layout(lines,font);
  const auto ordinary=engine.layout("A\nB\nC",font);
  CHECK(expanded.size.height>ordinary.size.height+30);
  REQUIRE(expanded.runs.size()==3);
  CHECK(expanded.runs[1].origin.y>ordinary.runs[1].origin.y);
  CHECK(expanded.hitTest({expanded.cursor(2).x,expanded.cursor(2).y+1})==2);
  lines[1].style.lineHeight=LH{};
  const auto normal=engine.layout(lines,font);
  CHECK(normal.size.height<expanded.size.height);
  CHECK(normal.size.height>=ordinary.size.height);
  lines={{"a ",{}},{"b",{.scale=2,.lineHeight=LH{LH::Kind::Factor,2}}},{" c\nd",{}}};
  const auto mixed=engine.layout(lines,font);
  CHECK(mixed.size.height>=100);
  CHECK(mixed.hitTest({mixed.cursor(2).x,mixed.cursor(2).y+1})==2);
  lines[1].style.lineHeight=LH{LH::Kind::Length,0};
  const auto zero=engine.layout(lines,font);
  CHECK(zero.size.height<mixed.size.height);

}

TEST_CASE("CSS lh and rlh honor computed line-height inheritance and font-affecting references", "[css]") {
  using namespace ui;using Kind=text::LineHeight::Kind;
  Context c;auto& root=c.createElement<Panel>();auto& card=root.createElement<Panel>();card.setId("line");
  auto& button=card.createElement<Button>("font");auto& paragraph=card.createElement<P>();
  paragraph.setText("A\nA\nA");
  c.setStyleSheet(R"css(:root {font-size:20px;line-height:1.5;padding:0px}
    #line {font-size:30px;width:4lh;min-height:2rlh;margin-top:1rlh}
    Panel#line::before {content:"";width:2rlh;height:1lh}
    Button {font-size:1lh}
    P {font-size:20px;line-height:40px}
  )css");
  c.resize({600,400});c.layout();
  CHECK(root.style().font.lineHeight==(text::LineHeight{Kind::Factor,1.5f}));
  CHECK(card.style().font.lineHeight==(text::LineHeight{Kind::Factor,1.5f}));
  CHECK(card.style().width==180);CHECK(card.bounds().width==180);
  CHECK(card.style().margin.value_or(Insets{}).top==30);
  CHECK(card.style().generatedText[0].limits.min==(Size{60,45}));
  CHECK(button.style().font.size==45);
  CHECK(paragraph.style().font.lineHeight==(text::LineHeight{Kind::Length,40}));
  root.setCss("line-height:125%");c.layout();
  CHECK(root.style().font.lineHeight==(text::LineHeight{Kind::Length,25}));
  CHECK(card.style().font.lineHeight==(text::LineHeight{Kind::Length,25}));
  CHECK(card.style().width==100);CHECK(button.style().font.size==25);
  card.setCss("line-height:2lh");c.layout();
  CHECK(card.style().font.lineHeight==(text::LineHeight{Kind::Length,50}));
  CHECK(card.style().width==200);
  CHECK(card.style().generatedText[0].limits.min==(Size{50,50}));
  CHECK(button.style().font.size==50);
  // Root own rlh must use initial font metrics, not its freshly authored line.
  text::TextLayoutEngine engine;
  const auto initial=engine.fontMetrics(Theme{}.resolve(Type::Panel,{}).font);
  REQUIRE(initial.naturalLineHeight);
  root.setCss("line-height:2rlh");c.layout();
  CHECK(root.style().font.lineHeight==(text::LineHeight{Kind::Length,2 * *initial.naturalLineHeight}));
  root.setCss("line-height:0");card.setCss("line-height:inherit");c.layout();
  CHECK(card.style().width==0);
  CHECK(card.style().font.lineHeight==(text::LineHeight{Kind::Factor,0}));
  CHECK_THROWS(card.setCss("line-height:-1"));
  card.setCss("line-height:normal;font-size:30px; width:2lh");
  auto natural=engine.fontMetrics(card.style().font);
  REQUIRE(natural.naturalLineHeight);
  CHECK(card.style().width==2 * *natural.naturalLineHeight);
}

TEST_CASE("Font metric measurement uses the real font map without shaping", "[text][css]") {
  text::TextLayoutEngine engine;
  text::FontDescriptor font{"Sans",32};
  auto checkAdvance=[&](const text::FontDescriptor& descriptor) {
    auto measured=engine.fontMetrics(descriptor);
    REQUIRE(measured.zeroAdvance);
    REQUIRE(measured.xHeight);REQUIRE(measured.capHeight);
    REQUIRE(measured.ascent);REQUIRE(measured.naturalLineHeight);
    CHECK(*measured.zeroAdvance>0);CHECK(*measured.xHeight>0);
    CHECK(*measured.capHeight>0);CHECK(*measured.naturalLineHeight>0);
    const auto laidOut=engine.layout("0",descriptor);
    REQUIRE(laidOut.runs.size()==1);REQUIRE(laidOut.runs.front().glyphs.size()==1);
    // Pango layout may round positioned advances; the measurement itself is
    // unshaped and keeps the selected face's logical precision.
    CHECK(std::abs(*measured.zeroAdvance-laidOut.runs.front().glyphs.front().advance.x)<=1.f);
    if(measured.ideographicAdvance) {
      auto ideograph=engine.layout("水",descriptor);
      REQUIRE(ideograph.runs.size()==1);REQUIRE(ideograph.runs.front().glyphs.size()==1);
      CHECK(std::abs(*measured.ideographicAdvance-ideograph.runs.front().glyphs.front().advance.x)<=1.f);
    }
    return measured;
  };
  auto normal=checkAdvance(font);
  CHECK(engine.fontMetrics(font)==normal);
  font.rightToLeft=true;CHECK(engine.fontMetrics(font)==normal);
  font.rightToLeft.reset();font.size=64;
  auto large=checkAdvance(font);
  CHECK(std::abs(*large.zeroAdvance-2 * *normal.zeroAdvance)<=1.f);
  CHECK(std::abs(*large.xHeight-2 * *normal.xHeight)<=1.f);
  CHECK(std::abs(*large.capHeight-2 * *normal.capHeight)<=1.f);
  font.family="monospace";font.bold=true;font.italic=true;
  (void)checkAdvance(font);
  font.size=0;CHECK(engine.fontMetrics(font)==(text::FontMetrics{0,0,0,0,0,0,0}));
  font.size=std::numeric_limits<float>::infinity();
  CHECK_THROWS_AS(engine.fontMetrics(font),std::invalid_argument);
}

TEST_CASE("Font metric CSS units follow native font selection and parent/root cascade", "[css]") {
  using namespace ui;using core::RichText;using core::InlineTag;
  text::TextLayoutEngine engine;
  auto metric=[&](std::string family,float size,bool bold=false) {
    return detail::cssFontMetrics(engine.fontMetrics({family,size,bold,false}),size);
  };
  Context c;auto& root=c.createElement<Panel>();auto& card=root.createElement<Panel>();card.setId("metric");
  auto& button=card.createElement<Button>("font");auto& paragraph=card.createElement<P>();
  c.setStyleSheet(R"css(:root {font-family:Sans;font-size:20px;padding:0px}
    #metric {font-family:monospace;font-size:30px;width:300px;height:200px;padding:1ex 1ch 1cap 1ic;gap:1rex}
    Panel#metric::before {content:"";width:2rch;height:1rcap}
    Button {font-family:Sans;font-size:2ch;width:5ch;margin-left:2ric}
    P {font-size:20px}
  )css");
  const auto rootMetrics=metric("Sans",20);
  const auto cardMetrics=metric("monospace",30);
  REQUIRE(rootMetrics.ch);REQUIRE(rootMetrics.ic);REQUIRE(rootMetrics.cap);
  REQUIRE(cardMetrics.ch);REQUIRE(cardMetrics.ex);REQUIRE(cardMetrics.cap);REQUIRE(cardMetrics.ic);
  c.resize({600,400});c.layout();
  CHECK(card.style().padding==(Insets{*cardMetrics.ic,*cardMetrics.ex,*cardMetrics.ch,*cardMetrics.cap}));
  CHECK(card.style().gap==*rootMetrics.ex);
  CHECK(card.style().generatedText[0].limits.min.width==2 * *rootMetrics.ch);
  CHECK(card.style().generatedText[0].limits.min.height==*rootMetrics.cap);
  CHECK(button.style().font.size==2 * *cardMetrics.ch);
  auto buttonMetrics=metric("Sans",2 * *cardMetrics.ch);
  CHECK(button.style().width==5 * *buttonMetrics.ch);
  CHECK(button.bounds().width==5 * *buttonMetrics.ch);
  CHECK(button.style().margin.value_or(Insets{}).left==2 * *rootMetrics.ic);
  // Size and selected face changes at unchanged viewport update all metrics.
  root.setCss("font-family:monospace;font-size:24px");
  card.setCss("font-family:Sans;font-size:32px;font-weight:bold");
  c.layout();
  const auto newRoot=metric("monospace",24);
  const auto newCard=metric("Sans",32,true);
  CHECK(card.style().padding==(Insets{*newCard.ic,*newCard.ex,*newCard.ch,*newCard.cap}));
  CHECK(card.style().generatedText[0].limits.min.width==2 * *newRoot.ch);
  CHECK(button.style().font.size==2 * *newCard.ch);
  paragraph.setRichText(RichText::mark(InlineTag::Span,RichText::text("Metrics"),
    {{"style","font-size:2rch;color:red"}}));
  c.layout();graphics::DisplayList list;graphics::Canvas canvas(list);c.paint(canvas);
  bool found=false;for(const auto& command:list.commands())
    if(auto glyph=std::get_if<graphics::DrawGlyphRun>(&command);glyph&&glyph->run.foreground==core::InlineColor{255,0,0,255}) {
      found=true;CHECK(std::abs(glyph->run.fontSize-2 * *newRoot.ch)<.002f);
    }
  CHECK(found);
}

TEST_CASE("Viewport CSS lengths use full native logical host dimensions and reflow on resize", "[css]") {
  using namespace ui;
  Context c;auto& root=c.createElement<Panel>();auto& card=root.createElement<Panel>();
  auto& button=card.createElement<Button>("Viewport");card.setId("viewport");
  c.setStyleSheet(R"css(:root {padding:0px;font-size:2vw;--edge:1vmin}
    #viewport {width:50vw;height:30vh;padding:var(--edge);gap:1vmax}
    Panel#viewport::before {content:"";width:20vi;height:5vb;background-color:#123456;border-radius:20%}
    Button {font-size:3vmin;width:25vw;height:5vh;margin:1vh 2vw;border-radius:1vw}
  )css");
  c.setViewportMetrics({{800,600},{20,30,20,10},2});c.layout();
  CHECK(root.style().font.size==16);CHECK(card.style().font.size==16);
  CHECK(card.bounds().width==400);CHECK(card.bounds().height==180);
  CHECK(card.style().padding==(Insets{6,6,6,6}));
  CHECK(button.style().font.size==18);CHECK(button.bounds().width==200);
  CHECK(button.style().margin==(Insets{16,6,16,6}));CHECK(button.style().radius==8);
  CHECK(card.style().generatedText[0].limits.min==(Size{160,30}));
  // Pixel ratio and safe areas do not change viewport-relative lengths.
  c.setViewportMetrics({{800,600},{40,20,30,20},3});c.layout();
  CHECK(card.bounds().width==400);CHECK(card.style().padding.left==6);
  c.setViewportMetrics({{600,800},{10,20,10,20},2});c.layout();
  CHECK(root.style().font.size==12);CHECK(card.bounds().width==300);
  CHECK(card.bounds().height==240);CHECK(button.bounds().width==150);
  CHECK(button.style().margin==(Insets{12,8,12,8}));CHECK(button.style().radius==6);
  CHECK(card.style().generatedText[0].limits.min==(Size{120,40}));
  c.setDirection(Direction::RightToLeft);c.layout();
  CHECK(card.style().generatedText[0].limits.min==(Size{120,40}));
}

TEST_CASE("Distinct viewport snapshots resolve small large and dynamic lengths across resize", "[css]") {
  using namespace ui;
  Context c;auto& root=c.createElement<Panel>();auto& card=root.createElement<Panel>();
  card.setId("card");
  auto& button=card.createElement<Button>("Viewport variants");
  c.setStyleSheet(R"css(:root {padding:0px;font-size:2lvw}
    #card {width:50dvw;height:30svh;padding:1dvmin;gap:1lvmax}
    Panel#card::before {content:"";width:20svi;height:5dvb;background-color:#123456}
    Button {font-size:3lvmin;width:25lvw;height:5svh;margin:1vh 2dvw;border-radius:1svw}
  )css");
  ViewportMetrics metrics{{800,600},{20,30,20,10},2};
  metrics.viewportVariants=ViewportVariants{Size{700,500},Size{800,700},Size{750,600}};
  c.setViewportMetrics(metrics);c.layout();
  CHECK(root.style().font.size==16);CHECK(card.bounds().width==375);CHECK(card.bounds().height==150);
  CHECK(card.style().padding==(Insets{6,6,6,6}));
  CHECK(button.style().font.size==21);CHECK(button.bounds().width==200);
  CHECK(button.style().margin==(Insets{15,7,15,7}));CHECK(button.style().radius==7);
  CHECK(card.style().generatedText[0].limits.min==(Size{140,30}));
  metrics.viewportVariants->dynamic=Size{800,550};
  c.setViewportMetrics(metrics);c.layout();
  CHECK(card.bounds().width==400);CHECK(card.bounds().height==150);
  CHECK(card.style().padding==(Insets{5.5f,5.5f,5.5f,5.5f}));
  CHECK(button.style().margin==(Insets{16,7,16,7}));
  CHECK(card.style().generatedText[0].limits.min==(Size{140,27.5f}));
  // A fixed native window supplies the one known viewport to all variants.
  metrics.viewportVariants.reset();c.setViewportMetrics(metrics);c.layout();
  CHECK(card.bounds().width==400);CHECK(card.bounds().height==180);
  CHECK(card.style().padding==(Insets{6,6,6,6}));
  CHECK(card.style().generatedText[0].limits.min==(Size{160,30}));
  // An explicit partial snapshot does not invent an unavailable small axis.
  metrics.viewportVariants=ViewportVariants{std::nullopt,Size{800,600},Size{800,600}};
  c.setViewportMetrics(metrics);c.layout();
  CHECK(!card.style().height);
  CHECK(card.style().generatedText[0].limits.max.width==unbounded);
}

TEST_CASE("CSS env safe-area values are physical logical insets and invalidate retained geometry", "[css]") {
  using namespace ui;
  Context c;auto& root=c.createElement<Panel>();auto& card=root.createElement<Panel>();
  card.setId("card");
  auto& button=card.createElement<Button>("Environment");
  c.setStyleSheet(R"css(:root {padding:0px;--edge:env(safe-area-inset-top, 8px)}
    #card {width:200px;height:150px;padding:var(--edge) env(safe-area-inset-right,0px)
      env(safe-area-inset-bottom) env(safe-area-inset-left,99px)}
    Panel#card::before {content:"";width:env(safe-area-inset-top);height:5px}
    Button {font-size:env(unknown, var(--edge));margin-left:env(safe-area-inset-left,99px);
      width:30px;width:env(unknown)}
  )css");
  c.setViewportMetrics({{500,400},{0,24,12,8},3});c.layout();
  CHECK(card.style().padding==(Insets{0,24,12,8}));
  CHECK(card.style().generatedText[0].limits.min.width==24);
  CHECK(button.style().font.size==24);CHECK(button.style().margin.value_or(Insets{}).left==0);
  CHECK_FALSE(button.style().width);
  CHECK(card.bounds().width==200);
  c.setDirection(Direction::RightToLeft);
  c.setViewportMetrics({{500,400},{14,18,4,0},2});c.layout();
  CHECK(card.style().padding==(Insets{14,18,4,0}));
  CHECK(card.style().generatedText[0].limits.min.width==18);
  CHECK(button.style().font.size==18);CHECK(button.style().margin.value_or(Insets{}).left==14);
  // A standalone element does not have a real host snapshot.
  Element standalone;
  standalone.setCss("padding-left:env(safe-area-inset-left,7px)");
  CHECK(standalone.style().padding.left==7);
}

TEST_CASE("CSS border components cascade, reset and reject invalid input atomically", "[border]") {
  ui::Element box;
  box.setCss("border: 1px solid red");
  auto expected = box.style();
  CHECK(expected.borderWidth == 1);
  CHECK(expected.border == graphics::Color{255, 0, 0});
  for (auto css : {"border-width:1px; border-style:solid; border-color:red",
         "border:red solid 1px",
         "border:solid 1px red"}) {
    box.setCss(css);
    CHECK(box.style().border == expected.border);
    CHECK(box.style().borderWidth == expected.borderWidth);
  }
  box.setCss("border: 7px dashed blue; border:solid; color:red");
  CHECK(box.style().borderWidth == 3);
  CHECK(box.style().border == expected.border);
  box.setCss("border: 2px solid red; border: 4px blue");
  CHECK(box.style().borderWidth == 0);
  box.setCss("border: none; border-top-style:solid; border-top-width:5px");
  CHECK(box.style().borderWidth == 5);
  for (auto css : {"border: red blue",
         "border:1px 2px",
         "border-style:solid none dashed dotted solid",
         "border-top:solid dashed",
         "border-left-width:-1px",
         "border-top-left-radius:1px 2px 3px",
         "border:double",
         "border-image:none",
         "outline-style:hidden",
         "outline-offset:1px 2px"}) {
    CHECK_THROWS_AS(box.setCss(css), std::invalid_argument);
    CHECK(box.style().borderWidth == 5);
  }
}

TEST_CASE("Shared native CSS absolute units project logical pixels", "[css]") {
  ui::Element box;
  box.setCss("width:1in; height:6pc; padding:3pt; font-size:12pt;"
             "border:1.5pt solid red; border-radius:0.25in; outline-offset:-3pt");
  auto style = box.style();
  CHECK(style.font.size == 16);
  CHECK(style.padding.left == 4);
  CHECK(style.borderWidth == 2);
  CHECK(style.radius == 24);
  CHECK_THROWS_AS(box.setCss("width:-50%"), std::invalid_argument);
  CHECK(box.style().font.size == 16);
}

TEST_CASE("Font-relative CSS lengths use computed root and element fonts", "[css]") {
  using namespace ui;
  Context context;
  auto& root=context.createElement<Panel>();
  auto& card=root.createElement<Panel>();card.setId("card");
  auto& label=card.createElement<Label>("Words");
  context.resize({400,280});
  context.setStyleSheet(R"css(
    :root {font-size:16px}
    #card {width:10rem; height:6em; gap:.5em; padding:1em .5rem;
           border: .1em solid red; border-radius:.5rem; outline-offset:-.25em;
           font-size:125%; --margin: .5em; margin-inline-start:var(--margin);direction:rtl}
    #card > Label {font-size:80%; padding:1rem}
    Panel#card::before {content:"";padding:.25em;width:2rem;border-radius:.25rem}
  )css");
  auto style=card.style();
  CHECK(style.font.size==20);CHECK(style.width==160);CHECK(style.height==120);
  CHECK(style.padding==(Insets{8,20,8,20}));CHECK(style.gap==10);
  CHECK(style.borderWidth==2);CHECK(style.radius==8);CHECK(style.frame.offset==-5);
  REQUIRE(style.margin);CHECK(style.margin->right==10);
  CHECK(style.generatedText[0].padding.left==5);
  CHECK(style.generatedText[0].limits.min.width==32);
  CHECK(label.style().font.size==16);CHECK(label.style().padding.left==16);
  context.layout();CHECK(card.bounds().width==160);CHECK(card.bounds().height==120);
  root.setCss("font-size:20px");
  style=card.style();
  CHECK(style.font.size==25);CHECK(style.width==200);CHECK(style.height==150);
  CHECK(style.gap==12.5f);CHECK(label.style().font.size==20);
  CHECK(label.style().padding.left==20);
  CHECK(style.generatedText[0].limits.min.width==40);
  context.layout();CHECK(card.bounds().width==200);
  root.setCss("");
  label.setCss("font-size:1.5rem");
  CHECK(label.style().font.size==24);
  CHECK_THROWS_AS(card.setCss("font-size:-1em"),std::invalid_argument);
  CHECK_THROWS_AS(card.setCss("padding:1em -10%"),std::invalid_argument);
  CHECK(card.style().font.size==20);
}

TEST_CASE("Font-relative values follow the font cascade before dimensions", "[css]") {
  using namespace ui;
  Context c;auto& root=c.createElement<Panel>();auto& target=root.createElement<Panel>();
  target.setId("target");
  const auto initial=root.style().font.size;
  c.setStyleSheet(R"css(
    :root {font-size:2rem;padding:1rem}
    @layer base,theme;
    @layer base {#target {font-size:1.5em}}
    @layer theme {#target {font-size:2em; font-size:revert-layer}}
    #target {width:2em;padding:1em 1rem}
    .important {font-size:var(--big) !important;--big:2em}
  )css");
  CHECK(root.style().font.size==initial*2);CHECK(root.style().padding.left==initial*2);
  CHECK(target.style().font.size==initial*3);CHECK(target.style().width==initial*6);
  target.setClasses({"important"});
  target.setCss("font-size:.5em"); // important stylesheet wins over inline normal
  CHECK(target.style().font.size==initial*4);CHECK(target.style().width==initial*8);
  target.setClasses({});
  target.setCss("font-size:var(--unknown);width:2em");
  CHECK(target.style().font.size==initial*2);CHECK(target.style().width==initial*4);
  target.setCss("all:unset; padding:1em");
  CHECK(target.style().font.size==initial*2);CHECK(target.style().padding.left==initial*2);
  target.setCss("font-size:1rem;width:2em");
  target.setFont({.size=30});
  CHECK(target.style().font.size==30);CHECK(target.style().width==60);
}

TEST_CASE("Rich inline relative CSS values use inherited and root fonts", "[css]") {
  using namespace ui;using core::RichText;using core::InlineTag;
  Context c;auto& root=c.createElement<Panel>();auto& p=root.createElement<P>();
  c.setStyleSheet(":root{font-size:16px} P{font-size:20px} strong{font-size:1.5em}");
  p.setRichText(RichText::mark(InlineTag::Strong,
    RichText::mark(InlineTag::Span,RichText::text("Relative"),{{"style","font-size:80%;color:red"}})));
  c.resize({320,160});c.layout();
  graphics::DisplayList list;graphics::Canvas canvas(list);c.paint(canvas);
  bool found=false;for(const auto& command:list.commands())
    if(auto glyph=std::get_if<graphics::DrawGlyphRun>(&command);glyph&&glyph->run.foreground==core::InlineColor{255,0,0,255}) {
      found=true;CHECK(glyph->run.fontSize==24.f);
    }
  CHECK(found);
  p.setRichText(RichText::mark(InlineTag::Span,RichText::text("Rem"),{{"style","font-size:1.5rem;color:red"}}));
  root.setCss("font-size:20px");c.layout();list.clear();c.paint(canvas);
  found=false;for(const auto& command:list.commands())
    if(auto glyph=std::get_if<graphics::DrawGlyphRun>(&command);glyph&&glyph->run.foreground==core::InlineColor{255,0,0,255}) {
      found=true;CHECK(glyph->run.fontSize==30.f);
    }
  CHECK(found);
  p.setRichText(RichText::mark(InlineTag::Span,RichText::text("Viewport"),{{"style","font-size:10vw;color:red"}}));
  auto checkViewportRun=[&](float font) {
    c.layout();list.clear();c.paint(canvas);bool found=false;
    for(const auto& command:list.commands())
      if(auto glyph=std::get_if<graphics::DrawGlyphRun>(&command);glyph&&glyph->run.foreground==core::InlineColor{255,0,0,255}) {
        // Pango quantizes attributed sizes to 1/1024 logical units.
        found=true;CHECK(std::abs(glyph->run.fontSize-font)<.002f);
      }
    CHECK(found);
  };
  checkViewportRun(32);
  c.resize({400,160});checkViewportRun(40);
  p.setRichText(RichText::mark(InlineTag::Span,RichText::text("Environment"),
    {{"style","--safe:env(safe-area-inset-top,12px);font-size:var(--safe);color:red"}}));
  c.setViewportMetrics({{400,160},{0,24,0,0},2});checkViewportRun(24);
  c.setViewportMetrics({{400,160},{0,18,0,0},2});checkViewportRun(18);

}

TEST_CASE("Percentage CSS dimensions resolve against definite containing content boxes", "[css]") {
  using namespace ui;
  Context c;auto& root=c.createElement<Panel>();
  auto& parent=root.createElement<Panel>();parent.setId("parent");
  auto& other=root.createElement<Panel>();other.setId("other");
  auto& child=parent.createElement<Label>("A");
  c.setStyleSheet(R"css(
    :root {padding:10px}
    #parent {width:50%;height:50%;padding:10px}
    #other {width:200px;height:100px;padding:10px}
    Label {inline-size:50%;block-size:50%}
  )css");
  c.resize({400,280});c.layout();
  CHECK(parent.style().percentages.width==.5f);CHECK(!parent.style().width);
  CHECK(parent.bounds().width==190);CHECK(parent.bounds().height==130);
  CHECK(child.bounds().width==85);CHECK(child.bounds().height==55);
  c.resize({600,360});c.layout();
  CHECK(parent.bounds().width==290);CHECK(parent.bounds().height==170);
  CHECK(child.bounds().width==135);CHECK(child.bounds().height==75);
  other.add(parent.remove(child));c.layout();
  CHECK(child.bounds().width==90);CHECK(child.bounds().height==40);
  child.setCss("width:10px;min-width:40%;height:100px;max-height:50%;direction:rtl");
  c.layout();CHECK(child.bounds().width==72);CHECK(child.bounds().height==40);
  child.setCss("width:var(--size);--size:25%;height:0%");
  c.layout();CHECK(child.bounds().width==45);CHECK(child.bounds().height==0);
  CHECK_THROWS_AS(child.setCss("width:-20%"),std::invalid_argument);
  CHECK(child.style().percentages.width==.25f);
  child.setCss("width:42px;height:20px");
  CHECK(!child.style().percentages.width);c.layout();CHECK(child.bounds().width==42);
}

TEST_CASE("Percentage height remains automatic against an intrinsic containing block", "[css]") {
  using namespace ui;
  Context c;auto& root=c.createElement<Panel>();auto& parent=root.createElement<Panel>();
  auto& label=parent.createElement<Label>("Natural");
  root.setCss("padding:0px");parent.setCss("padding:0px");
  c.resize({400,280});label.setCss("width:50%;font-size:16px");
  c.layout();const float natural=label.bounds().height;
  CHECK(label.bounds().width==200);
  label.setCss("width:50%;height:50%;font-size:16px");
  c.layout();CHECK(label.bounds().width==200);CHECK(label.bounds().height==natural);
  parent.setCss("padding:0px;height:100px");
  c.layout();CHECK(label.bounds().height==50);
  parent.setCss("padding:0px");
  c.layout();CHECK(label.bounds().height==natural); // no stale fixed height
}

TEST_CASE("Percentage dimensions respect author cascade reset and window scroll gutters", "[css]") {
  using namespace ui;
  Context c;auto& root=c.createElement<Panel>();
  auto& child=root.createElement<Panel>();child.setId("percent");
  c.resize({400,200});
  c.setStyleSheet(R"css(
    :root {padding:0px;overflow-y:auto;scrollbar-size:10px}
    @layer base,theme;
    @layer base {#percent {width:100%;height:400px}}
    @layer theme {#percent {width:50%;width:revert-layer}}
  )css");
  c.layout();
  CHECK(child.style().percentages.width==1.f);
  CHECK(child.bounds().width==390); // actual content, excluding the reserved track
  child.setCss("width:50px");c.layout();CHECK(child.bounds().width==50);
  child.setCss("width:revert");c.layout();CHECK(!child.style().percentages.width);
  child.setCss("width:100%;padding:10%");c.layout();CHECK(child.bounds().width==390);CHECK(child.style().padding.left==39);
  root.setCss("scrollbar-width:none");c.layout();CHECK(child.bounds().width==400);CHECK(child.style().padding.left==40);
  child.setCss("width:100%;padding:calc(10% + 2px)");
  root.setCss("scrollbar-size:10px");c.layout();
  CHECK(child.bounds().width==390);CHECK(child.style().padding.left==41);
  root.setCss("scrollbar-width:none");c.layout();
  CHECK(child.bounds().width==400);CHECK(child.style().padding.left==42);
}

TEST_CASE("Percentage padding margins and gap use their correct reference axes", "[css]") {
  using namespace ui;
  Context c;auto& root=c.createElement<Panel>();auto& parent=root.createElement<Panel>();parent.setId("parent");
  auto& first=parent.createElement<Panel>();first.setId("first");auto& second=parent.createElement<Panel>();second.setId("second");
  c.setStyleSheet(R"css(
    :root {padding:0px;gap:0px}
    #parent {width:60%;height:50%;padding:5% 2.5%;gap:10%}
    #first {width:50%;height:60px;padding:10%;margin:5%}
    #second {width:50%;height:30px}
  )css");
  c.resize({400,500});c.layout();
  CHECK((parent.bounds().width==240 && parent.bounds().height==250));
  CHECK(parent.style().padding==(Insets{10,20,10,20}));
  CHECK((first.bounds().width==110 && first.bounds().height==60));
  CHECK(first.style().padding==(Insets{22,22,22,22}));
  REQUIRE(first.style().margin);CHECK(*first.style().margin==(Insets{11,11,11,11}));
  CHECK(second.bounds().y-first.bounds().y-first.bounds().height==32); // 11 margin + 21 gap
  c.resize({600,600});c.layout();
  CHECK((parent.bounds().width==360 && parent.bounds().height==300));
  CHECK(parent.style().padding==(Insets{15,30,15,30}));
  CHECK(first.bounds().width==165);
  CHECK(first.style().padding==(Insets{33,33,33,33}));
  CHECK(*first.style().margin==(Insets{16.5f,16.5f,16.5f,16.5f}));
  CHECK(second.bounds().y-first.bounds().y-first.bounds().height==40.5f);
  parent.setOrientation(Orientation::Horizontal);c.layout();
  // Same gap declaration now refers to the definite inner width, not height.
  CHECK(second.bounds().x-first.bounds().x-first.bounds().width==49.5f);
}

TEST_CASE("Mixed CSS spacing follows definite content axes and font changes", "[css]") {
  using namespace ui;
  Context c;auto& root=c.createElement<Panel>();auto& parent=root.createElement<Panel>();parent.setId("parent");
  auto& first=parent.createElement<Panel>();first.setId("first");auto& second=parent.createElement<Panel>();second.setId("second");
  c.setStyleSheet(R"css(:root {padding:0px;gap:0px;font-size:20px}
    #parent {width:60%;height:50%;padding:calc(5% + 5px) calc(2.5% + 10px);gap:calc(10% + 2px)}
    @layer base,theme;
    @layer base {#first {width:50%;height:60px;padding:calc(10% + .1em);margin:calc(5% + 3px)}}
    @layer theme {#first {padding-inline-start:2px;padding-inline-start:revert-layer}}
    #second {width:50%;height:30px}
  )css");
  c.resize({400,500});c.layout();
  CHECK(parent.style().padding==(Insets{20,25,20,25}));
  CHECK(first.bounds().width==100);CHECK(first.style().padding==(Insets{22,22,22,22}));
  CHECK(first.style().margin==(Insets{13,13,13,13}));
  CHECK(second.bounds().y-first.bounds().y-first.bounds().height==35);
  CHECK(parent.style().spacingPercentages.relativeGap());
  c.resize({600,600});c.layout();
  CHECK(parent.style().padding==(Insets{25,35,25,35}));
  CHECK(first.bounds().width==155);CHECK(first.style().padding==(Insets{33,33,33,33}));
  CHECK(first.style().margin==(Insets{18.5f,18.5f,18.5f,18.5f}));
  CHECK(second.bounds().y-first.bounds().y-first.bounds().height==43.5f);
  parent.setOrientation(Orientation::Horizontal);c.layout();
  CHECK(second.bounds().x-first.bounds().x-first.bounds().width==51.5f);
  root.setCss("font-size:30px;padding:0px");c.layout();CHECK(first.style().padding==(Insets{34,34,34,34}));
  first.setCss("direction:rtl;padding-inline-start:calc(5% + 1px);margin:0px");
  c.layout();CHECK(first.style().padding.right==16.5f);CHECK(!first.style().spacingPercentages.marginMath[0]);
  first.setCss("padding:4px;margin:2px");c.layout();CHECK(first.style().padding==(Insets{4,4,4,4}));
  CHECK(!first.style().spacingPercentages.any());
  first.setCss("all:unset;padding:var(--missing);margin:0px");
  c.layout();CHECK(first.style().padding==Insets{});CHECK(!first.style().spacingPercentages.any());
  CHECK_THROWS(first.setCss("border-radius:calc(50% * 2px)"));
}

TEST_CASE("Mixed cyclic spacing does not invent an indefinite layout dimension", "[css]") {
  using namespace ui;
  Context c;auto& root=c.createElement<Panel>();auto& parent=root.createElement<Panel>();
  auto& a=parent.createElement<Label>("A");auto& b=parent.createElement<Label>("B");
  root.setCss("padding:0px");parent.setCss("align-self:start;padding:0px;gap:calc(10% + 2px)");
  a.setCss("padding:calc(10% + 3px);margin:calc(5% + 1px);height:30px");b.setCss("height:20px");
  c.resize({400,300});c.layout();
  CHECK(a.style().padding==Insets{});CHECK(a.style().margin==Insets{});
  CHECK(b.bounds().y-a.bounds().y-a.bounds().height==0);
  parent.setCss("width:200px;height:100px;padding:0px;gap:calc(10% + 2px)");
  c.layout();CHECK(a.style().padding==(Insets{23,23,23,23}));
  CHECK(a.style().margin==(Insets{11,11,11,11}));
  CHECK(b.bounds().y-a.bounds().y-a.bounds().height==23);
  parent.setCss("width:200px;height:100px;padding:0px;gap:3px");
  c.layout();CHECK(b.bounds().y-a.bounds().y-a.bounds().height==14);
  CHECK(!parent.style().spacingPercentages.relativeGap());
  parent.setCss("align-self:start;padding:0px;gap:calc(10% + 2px)");c.layout();
  CHECK(a.style().padding==Insets{});CHECK(b.bounds().y-a.bounds().y-a.bounds().height==0);
}

TEST_CASE("Mixed generated padding and root spacing use their actual references", "[css]") {
  using namespace ui;
  Context c;auto& root=c.createElement<Panel>();auto& child=root.createElement<Label>("Text");
  root.setCss("padding:calc(5% + 2px);gap:4px");
  c.setStyleSheet("Panel::before {content:'';width:calc(100% - 24px);height:60px;padding:calc(10% + 3px);background-color:red}");
  auto check=[&](float windowWidth) {
    c.layout();
    const float pad=windowWidth*.05f+2, w=windowWidth-2*pad, inner=w*.1f+3;
    CHECK(root.style().padding==(Insets{pad,pad,pad,pad}));
    const auto computed=root.style();const auto& spec=computed.generatedText[0];
    CHECK(spec.relativeGeometry());CHECK(spec.resolvedPadding({w,100.f})==(Insets{inner,inner,inner,inner}));
    graphics::DisplayList list;graphics::Canvas canvas(list);c.paint(canvas);
    bool found=false;for(auto& command:list.commands())if(auto r=std::get_if<graphics::DrawRect>(&command);r&&r->paint.color==graphics::Color{255,0,0}) {
      found=true;CHECK(std::abs(r->rect.width-(w-24))<.001f);
    }
    CHECK(found);CHECK(child.bounds().y==pad+60+4);
  };
  c.resize({360,300});check(360);c.resize({560,400});check(560);
}

TEST_CASE("Percentage spacing survives RTL logical edges author resets and reparenting", "[css]") {
  using namespace ui;
  Context c;auto& root=c.createElement<Panel>();auto& parent=root.createElement<Panel>();auto& other=root.createElement<Panel>();
  auto& child=parent.createElement<Panel>();child.setId("target");
  root.setCss("padding:0px");parent.setCss("width:200px;padding:10px;height:80px");
  other.setCss("width:400px;padding:0px;height:80px");c.resize({500,300});
  c.setStyleSheet(R"css(
    @layer base,theme;
    @layer base {#target {padding:2px; padding-inline-start:10%; margin:5%}}
    @layer theme {#target {padding-inline-start:11px; padding-inline-start:revert-layer}}
    #target {direction:rtl;height:20px;--edge:5%;padding-block:var(--edge) 2px}
  )css");
  c.layout();
  CHECK(child.style().padding==(Insets{2,9,18,2}));CHECK(*child.style().margin==(Insets{9,9,9,9}));
  other.add(parent.remove(child));c.layout();
  CHECK(child.style().padding==(Insets{2,20,40,2}));CHECK(*child.style().margin==(Insets{20,20,20,20}));
  child.setCss("padding-right:3px;margin:0px");c.layout();
  CHECK(child.style().padding.right==3);CHECK(!child.style().spacingPercentages.padding[2]);
  child.setCss("padding-right:inherit");c.layout();
  CHECK(child.style().padding.right==0);CHECK(!child.style().spacingPercentages.padding[2]);
  CHECK_THROWS_AS(child.setCss("padding:1px -5%"),std::invalid_argument);
  child.setCss("all:unset;padding:var(--unknown);margin:2px");c.layout();
  CHECK(child.style().padding==Insets{});CHECK(*child.style().margin==(Insets{2,2,2,2}));
}

TEST_CASE("Percentage cyclic spacing is zero until its layout reference is definite", "[css]") {
  using namespace ui;
  Context c;auto& root=c.createElement<Panel>();auto& parent=root.createElement<Panel>();
  auto& a=parent.createElement<Label>("A");auto& b=parent.createElement<Label>("B");
  root.setCss("padding:0px");parent.setCss("align-self:start;padding:0px;gap:10%");
  a.setCss("padding:10%;margin:5%;height:30px");b.setCss("height:20px");
  c.resize({400,300});c.layout();
  CHECK(a.style().padding==Insets{});CHECK(*a.style().margin==Insets{});
  CHECK(b.bounds().y-a.bounds().y-a.bounds().height==0);
  parent.setCss("width:200px;height:100px;padding:0px;gap:10%");
  c.layout();CHECK(a.style().padding==(Insets{20,20,20,20}));
  CHECK(*a.style().margin==(Insets{10,10,10,10}));
  CHECK(b.bounds().y-a.bounds().y-a.bounds().height==20);
  parent.setCss("align-self:start;padding:0px;gap:10%");
  c.layout();CHECK(a.style().padding==Insets{});CHECK(*a.style().margin==Insets{});
  CHECK(b.bounds().y-a.bounds().y-a.bounds().height==0);
}

TEST_CASE("CSS sides size the content clip and record individual paints", "[border]") {
  ui::Panel panel;
  panel.setCss("background:transparent; padding:2px; border-width:1px 2px 3px 4px;"
               "border-color:red blue; border-style:solid dashed dotted hidden; border-left:5px "
               "solid red; border-left-style:none");
  panel.arrange({0, 0, 40, 30});
  graphics::DisplayList list;
  graphics::Canvas canvas(list);
  panel.paint(canvas);
  std::vector<graphics::Paint> paints;
  graphics::ClipRect clip{};
  for (auto& command : list.commands()) {
    if (auto p = std::get_if<graphics::DrawPath>(&command)) {
      paints.push_back(p->paint);
    }
    if (auto c = std::get_if<graphics::ClipRect>(&command)) {
      clip = *c;
    }
  }
  REQUIRE(paints.size() == 3);
  CHECK(paints[0].color == graphics::Color{255, 0, 0});
  CHECK(paints[1].color == graphics::Color{0, 0, 255});
  CHECK(paints[1].dashes == std::vector<double>{6, 6});
  CHECK(paints[2].cap == graphics::Cap::Round);
  CHECK(paints[2].strokeWidth == 3);
  CHECK(clip.rect.x == 2);
  CHECK(clip.rect.y == 3);
  CHECK(clip.rect.width == 34);
  CHECK(clip.rect.height == 22);
}

TEST_CASE("CSS percentage radii retain elliptical axes and resize with the used box", "[border]") {
  ui::Element box;
  graphics::DisplayList list;
  graphics::Canvas canvas(list);
  box.setCss("background:red; border-radius:50%; border-style:none");
  box.arrange({0,0,200,80});
  box.paint(canvas);
  REQUIRE(list.commands().size()==1);
  auto path=std::get<graphics::DrawPath>(list.commands()[0]).path;
  REQUIRE(path.segments.size()>5);
  CHECK(path.segments[1].end.x==100);
  CHECK(path.segments[1].end.y==0);
  CHECK(path.segments[5].end.x==200);
  CHECK(path.segments[5].end.y==40);
  list.clear();
  box.arrange({0,0,80,200});
  box.paint(canvas);
  path=std::get<graphics::DrawPath>(list.commands()[0]).path;
  REQUIRE(path.segments.size()>5);
  CHECK(path.segments[1].end.x==40);
  CHECK(path.segments[1].end.y==0);
  CHECK(path.segments[5].end.x==80);
  CHECK(path.segments[5].end.y==100);
  auto radius=ui::detail::resolveCornerRadii(box.style().frame,{80,200},box.style().radius);
  CHECK(radius[0]==(ui::detail::CornerRadius{40,100}));
  box.setCss("background:red;border-radius:4px 10% / 5% 8px");
  radius=ui::detail::resolveCornerRadii(box.style().frame,{80,200},box.style().radius);
  CHECK(radius[0]==(ui::detail::CornerRadius{4,10}));
  CHECK(radius[1]==(ui::detail::CornerRadius{8,8}));
}

TEST_CASE("Mixed corner radii use each actual border axis and normalize overlap", "[border][css]") {
  ui::Element box;
  graphics::DisplayList list;graphics::Canvas canvas(list);
  box.setCss("background:red; border-style:none; border-radius:calc(50% - 4px)");
  auto check=[&](ui::Size size,ui::detail::CornerRadius expected) {
    list.clear();box.arrange({0,0,size.width,size.height});box.paint(canvas);
    const auto style=box.style();
    const auto radius=ui::detail::resolveCornerRadii(style.frame,size,style.radius);
    CHECK(radius[0]==expected);CHECK(radius[1]==expected);
    REQUIRE(list.commands().size()==1);
    auto path=std::get<graphics::DrawPath>(list.commands()[0]).path;
    REQUIRE(path.segments.size()>5);
    CHECK(path.segments[1].end.x==expected.x);CHECK(path.segments[1].end.y==0);
    CHECK(path.segments[5].end.x==size.width);CHECK(path.segments[5].end.y==expected.y);
  };
  check({200,80},{96,36});
  check({80,200},{36,96});
  box.setCss("background:red;border-style:none;border-radius:calc(50% + 10px) / min(60%,calc(50% + 4px))");
  check({200,80},{100,40});
  box.setCss("border-radius:calc(20% + 2px) 4px / 8px calc(5% + 4px)");
  auto radius=ui::detail::resolveCornerRadii(box.style().frame,{200,80},box.style().radius);
  CHECK(radius[0]==(ui::detail::CornerRadius{42,8}));
  CHECK(radius[1]==(ui::detail::CornerRadius{4,8}));
  box.setCss("border-radius:4px;direction:rtl;border-start-start-radius:calc(50% - 4px) 0px");
  radius=ui::detail::resolveCornerRadii(box.style().frame,{200,80},box.style().radius);
  CHECK(radius[0]==(ui::detail::CornerRadius{4,4}));CHECK(radius[1]==ui::detail::CornerRadius{});
  CHECK(box.style().frame.radiusAxes[1].horizontalMath);
  box.setCss("border-radius:calc(5% - 50px)");radius=ui::detail::resolveCornerRadii(box.style().frame,{200,80});
  CHECK(radius[0]==ui::detail::CornerRadius{});
  box.setCss("border-radius:3px");
  CHECK(!box.style().frame.radiusAxes[0].relativeOrElliptical());
  CHECK_THROWS(box.setCss("border-radius:calc(50% + 2)"));
  box.setCss("border-radius:calc(10px / 0)");CHECK(box.style().radius==262144);
  box.setCss("border-radius:calc(50% / 0)");
  CHECK(box.style().frame.radiusAxes[0].horizontalMath.resolve(200)==262144);
  CHECK(ui::detail::resolveCornerRadii(box.style().frame,{200,80})[0]==(ui::detail::CornerRadius{40,40}));
}

TEST_CASE("Mixed generated corner calculations follow used dimensions and stylesheet changes", "[css][border]") {
  using namespace ui;
  Context c;auto& root=c.createElement<Panel>();auto& child=root.createElement<Label>("Text");
  root.setCss("padding:0px;font-size:20px");
  c.setStyleSheet(R"css(@layer lower,upper;
    @layer lower {Panel::before {content:"";width:50%;height:80px;background-color:red;
      border-radius:calc(25% + .5em) / clamp(5px,calc(25% + 4px),40px)}}
    @layer upper {Panel::before {border-radius:2px;border-radius:revert-layer}}
  )css");
  auto check=[&](float width,float x) {
    c.resize({width,300});c.layout();
    const auto computed=root.style();const auto& spec=computed.generatedText[0];
    REQUIRE(spec.cornerShape);CHECK(spec.cornerShape->radiusAxes[0].horizontalMath);
    const auto corners=detail::resolveCornerRadii(*spec.cornerShape,{width/2,80});
    CHECK(corners[0]==(detail::CornerRadius{x,24}));
    graphics::DisplayList list;graphics::Canvas canvas(list);c.paint(canvas);
    bool found=false;for(auto& command:list.commands())if(auto r=std::get_if<graphics::DrawPath>(&command);r&&r->paint.color==graphics::Color{255,0,0}) {
      found=true;REQUIRE(r->path.segments.size()>5);CHECK(r->path.segments[1].end.x==x);
      CHECK(r->path.segments[5].end.x==width/2);CHECK(r->path.segments[5].end.y==24);
    }
    CHECK(found);
  };
  check(400,60);check(480,70);
  root.setCss("font-size:24px;padding:0px");check(480,72);
}

TEST_CASE("CSS corners normalize together and suppressed borders emit no paint", "[border]") {
  ui::Element box;
  box.arrange({0, 0, 40, 20});
  graphics::DisplayList list;
  graphics::Canvas canvas(list);
  box.setCss(
    "background:red; border-radius:40px 20px 0; border-bottom-left-radius:0; border-style:hidden");
  box.paint(canvas);
  REQUIRE(list.commands().size() == 1);
  auto& path = std::get<graphics::DrawPath>(list.commands()[0]).path;
  REQUIRE(path.segments.size() > 3);
  CHECK(path.segments[1].end.x == 20);
  CHECK(path.segments[2].end.x == 30);
  for (auto css : {"border:0 solid red", "border:5px hidden", "border:none"}) {
    list.clear();
    box.setCss(css);
    box.paint(canvas);
    CHECK(list.empty());
  }
  box.setCss("border-width:2px; border-color:red; border-radius:4px");
  box.paint(canvas);
  REQUIRE(list.commands().size() == 1);
  auto& rect = std::get<graphics::DrawRect>(list.commands()[0]);
  CHECK(rect.rect.x == 1);
  CHECK(rect.radius == 4);
  CHECK(rect.paint.strokeWidth == 2);
}

TEST_CASE("Focus outlines respect offset without invalidating layout", "[border]") {
  ui::Context ctx;
  ctx.resize({100, 50});
  ctx.setStyleSheet("button {border:none; background:transparent} button:focus-visible {outline: "
                    "blue dashed 2px; outline-offset:3px}");
  auto& box = ctx.createElement<ui::Button>("");
  ctx.layout();
  REQUIRE(ctx.focusManager().focusNext());
  CHECK_FALSE(ctx.needsLayout());
  graphics::DisplayList list;
  graphics::Canvas canvas(list);
  box.paint(canvas);
  REQUIRE(list.commands().size() == 1);
  auto& outline = std::get<graphics::DrawRect>(list.commands()[0]);
  CHECK(outline.rect.x == box.bounds().x - 4);
  CHECK(outline.paint.color == graphics::Color{0, 0, 255});
  CHECK_FALSE(outline.paint.dashes.empty());
}

TEST_CASE("Layout preserves visual runs, clusters and UTF-8 line breaking") {
  text::TextLayoutEngine engine;
  auto layout = engine.layout("ABC سلام");
  CHECK(layout.size.width > 0);
  CHECK(layout.size.height > 0);
  bool rtl = false;
  for (auto& run : layout.runs) {
    REQUIRE(run.font);
    if (run.rightToLeft) {
      rtl = true;
      REQUIRE(run.glyphs.size() > 1);
      CHECK(run.glyphs.front().cluster > run.glyphs.back().cluster);
      for (auto& g : run.glyphs) {
        CHECK(g.cluster >= 4);
      }
    }
  }
  CHECK(rtl);
  auto constrained = engine.layout("سلام", {}, 400);
  REQUIRE_FALSE(constrained.runs.empty());
  CHECK(constrained.runs.front().origin.x == 0);
  CHECK(engine.layout("one two three four", {}, 30).size.height > layout.size.height);
  CHECK_THROWS_AS(engine.layout("\xff"), std::invalid_argument);
}

TEST_CASE("Box layout respects axes, margins, padding and remaining space") {
  ui::Context ctx;
  auto root = std::make_unique<ui::Panel>(ui::Orientation::Vertical, 5);
  root->setPadding({5, 5, 5, 5});
  auto bar = std::make_unique<ui::Toolbar>();
  auto& a = bar->add(std::make_unique<ui::Button>("File"));
  auto& b = bar->add(std::make_unique<ui::Button>("Edit"));
  auto& top = root->add(std::move(bar));
  auto& body = root->add(std::make_unique<ui::Panel>());
  body.setBox({.limits = {{50, 10}, {50, 200}},
    .margin = {0, 2, 0, 3},
    .expand = true,
    .align = ui::Align::Center});
  ctx.setRoot(std::move(root));
  ctx.resize({300, 200});
  ctx.layout();
  CHECK(top.bounds().width == 290);
  CHECK(b.bounds().x == a.bounds().x + a.bounds().width + 6);
  CHECK(body.bounds().x == 125);
  CHECK(body.bounds().y == top.bounds().height + 12);
  CHECK(body.bounds().y + body.bounds().height == 192);
  ctx.resize({400, 200});
  CHECK(ctx.needsLayout());
  ctx.layout();
  CHECK(body.bounds().x == 175);
}

TEST_CASE("Pointer capture, click, keyboard focus and removal") {
  ui::Context ctx;
  auto panel = std::make_unique<ui::Panel>();
  auto* parent = panel.get();
  auto button = std::make_unique<ui::Button>("OK");
  int clicks = 0;
  auto connection = button->clicked.subscribe<ui::Clicked>([&](auto&) {
    ++clicks;
  });
  auto& target = panel->add(std::move(button));
  ctx.setRoot(std::move(panel));
  ctx.resize({200, 100});
  graphics::DisplayList list;
  graphics::Canvas c(list);
  ctx.paint(c);
  CHECK_FALSE(ctx.needsRedraw());
  auto send = [&](ui::Action action, float y = 10) {
    return ctx.dispatchEvent(ui::Input{action, {10, y}, 32});
  };
  using enum ui::Action;
  CHECK(send(Move));
  CHECK(target.state().hovered);
  CHECK(ctx.needsRedraw());
  CHECK_FALSE(ctx.needsLayout());
  CHECK(send(Down));
  CHECK(target.state().focused);
  CHECK(send(Move, 99));
  CHECK(target.state().pressed);
  CHECK_FALSE(target.state().hovered);
  CHECK(send(Up, 99));
  CHECK(clicks == 0);
  CHECK(send(Down));
  CHECK(send(Up));
  CHECK(clicks == 1);
  CHECK(send(KeyDown));
  CHECK(clicks == 2);
  target.setEnabled(false);
  CHECK_FALSE(send(Down));
  CHECK_FALSE(send(KeyDown));
  target.setEnabled(true);
  CHECK(send(Down));
  auto removed = parent->remove(target);
  REQUIRE(removed);
  CHECK_FALSE(removed->parent());
  CHECK_FALSE(removed->state().pressed);
  CHECK_FALSE(send(Up));
  CHECK_FALSE(send(KeyDown));
  CHECK(clicks == 2);
}

TEST_CASE("Rejecting a cycle leaves the owning pointer intact") {
  auto root = std::make_unique<ui::Panel>();
  auto child = std::make_unique<ui::Panel>();
  auto* nested = child.get();
  root->add(std::move(child));
  CHECK_THROWS_AS(nested->add(std::move(root)), std::invalid_argument);
  REQUIRE(root);
  CHECK(nested->parent() == root.get());
}

TEST_CASE("Popup clicks and shortcuts publish the same post-toggle menu event") {
  using namespace ui;
  Context tree;
  auto root = std::make_unique<Panel>();
  auto bar = std::make_unique<MenuBar>();
  auto& view = bar->addMenu("View");
  auto& grid = view.addItem("Grid", MenuItemType::Checkable);
  grid.setShortcut(Shortcut{'g', {.ctrl = true}});
  std::vector<bool> states;
  auto connection = grid.invoked.subscribe<MenuInvoked>([&](const MenuInvoked& event) {
    CHECK(&event.item == &grid);
    states.push_back(event.item.checked());
  });
  auto& top = root->add(std::move(bar));
  auto& body = root->add(std::make_unique<Button>("Behind"));
  body.setBox({.expand = true});
  tree.resize({480, 300});
  tree.setRoot(std::move(root));
  tree.layout();
  auto click = [&](float y) {
    CHECK(tree.dispatchEvent(Input{Action::Down, {16, y}}));
    CHECK(tree.dispatchEvent(Input{Action::Up, {16, y}}));
  };
  float row = top.bounds().height + 8;
  click(8);
  graphics::DisplayList list;
  graphics::Canvas canvas(list);
  tree.paint(canvas);
  click(row);
  CHECK(states == std::vector<bool>{true});
  CHECK(tree.needsRedraw());
  click(row);
  REQUIRE(body.state().focused);
  CHECK_FALSE(tree.dispatchEvent(Input{Action::KeyDown, {}, 'g'}));
  CHECK_FALSE(
    tree.dispatchEvent(Input{Action::KeyDown, {}, 'g', false, {.ctrl = true, .shift = true}}));
  Input key{Action::KeyDown, {}, 'g', false, {.ctrl = true}};
  REQUIRE(tree.dispatchEvent(key));
  CHECK(tree.dispatchEvent(Input{Action::KeyDown, {}, 'g', true, {.ctrl = true}}));
  CHECK(states == std::vector<bool>{true, false});
  click(8);
  REQUIRE(tree.dispatchEvent(Input{Action::KeyDown, {}, 27}));
  click(row);
  CHECK(body.state().focused);
  grid.setEnabled(false);
  CHECK_FALSE(tree.dispatchEvent(key));
  click(8);
  click(row);
  CHECK(states.size() == 2);
}

TEST_CASE("Nested menus respect disabled ancestors, cancellation and radio groups") {
  using namespace ui;
  Context tree;
  auto root = std::make_unique<Panel>();
  auto bar = std::make_unique<MenuBar>();
  auto& file = bar->addMenu("File");
  auto& mode = file.addSubmenu("Mode");
  file.addSeparator();
  auto& a = mode.addItem("A", MenuItemType::Radio);
  auto& b = mode.addItem("B", MenuItemType::Radio);
  b.setShortcut(Shortcut{'b'});
  CHECK_THROWS_AS(mode.entry()->setShortcut(Shortcut{'m'}), std::invalid_argument);
  CHECK_THROWS_AS(file.addItem("Open").setChecked(true), std::logic_error);
  auto& top = root->add(std::move(bar));
  auto* panel = root.get();
  tree.resize({500, 300});
  tree.setRoot(std::move(root));
  Input key{Action::KeyDown, {}, 'b'};
  CHECK(tree.dispatchEvent(key));
  CHECK(b.checked());
  float y = top.bounds().height + 8;
  for (auto action : {Action::Down, Action::Up}) {
    tree.dispatchEvent(Input{action, {16, 8}});
  }
  REQUIRE(tree.dispatchEvent(Input{Action::Move, {16, y}}));
  for (auto action : {Action::Down, Action::Up}) {
    tree.dispatchEvent(Input{action, {170, y}});
  }
  CHECK(a.checked());
  CHECK_FALSE(b.checked());
  mode.entry()->setEnabled(false);
  CHECK_FALSE(tree.dispatchEvent(key));
  mode.entry()->setEnabled(true);
  panel->setVisible(false);
  CHECK_FALSE(tree.dispatchEvent(key));
  panel->setVisible(true);
  panel->setEnabled(false);
  CHECK_FALSE(tree.dispatchEvent(key));
  panel->setEnabled(true);
  tree.dispatchEvent(Input{Action::Down, {16, 8}});
  tree.dispatchEvent(Input{Action::Cancel});
  CHECK_FALSE(tree.dispatchEvent(Input{Action::Down, {16, y}}));
  auto detached = panel->remove(top);
  CHECK_FALSE(tree.dispatchEvent(key));
}

TEST_CASE("A root menu bar leaves space below its titles for commands") {
  using namespace ui;
  Context tree;
  auto bar = std::make_unique<MenuBar>();
  auto& open = bar->addMenu("File").addItem("Open");
  int calls = 0;
  auto connection = open.invoked.subscribe<MenuInvoked>([&](const auto&) {
    ++calls;
  });
  auto* top = bar.get();
  tree.resize({400, 300});
  tree.setRoot(std::move(bar));
  tree.layout();
  REQUIRE(top->bounds().height < 100);
  for (float y : {8.f, top->bounds().height + 8}) {
    tree.dispatchEvent(Input{Action::Down, {16, y}});
    tree.dispatchEvent(Input{Action::Up, {16, y}});
  }
  CHECK(calls == 1);
}

TEST_CASE("Parents create typed elements and preserve the existing tree on a second root") {
  ui::Context tree;
  tree.resize({400, 200});
  auto& root = tree.createElement<ui::Panel>();
  auto& row = root.createElement<ui::Panel>(ui::Orientation::Horizontal, 8);
  auto& button = row.createElement<ui::Button>("Save");
  REQUIRE(root.parent() == nullptr);
  REQUIRE(row.parent() == &root);
  REQUIRE(button.parent() == &row);
  REQUIRE_THROWS_AS(tree.createElement<ui::Label>("Replacement"), std::logic_error);
  tree.layout();
  CHECK_FALSE(tree.needsLayout());
  auto& label = row.createElement<ui::Label>("Ready");
  CHECK(tree.needsLayout());
  tree.layout();
  CHECK(label.bounds().x == button.bounds().width + 8);

  auto detached = root.remove(row);
  REQUIRE(detached.get() == &row);
  CHECK(row.parent() == nullptr);
  CHECK(button.parent() == &row);
  tree.setRoot(nullptr);
  auto& toolbar = tree.createElement<ui::Toolbar>();
  toolbar.add(std::move(detached));
  CHECK(row.parent() == &toolbar);
  tree.layout();
  CHECK(button.bounds().width > 0);
}

TEST_CASE("Shared element text, CSS precedence and typed input work across the tree") {
  using namespace ui;
  Context tree;
  tree.resize({400, 300});
  auto& root = tree.createElement<Panel>();
  root.setText("Heading");
  auto& label = root.createElement<Label>("Ready");
  auto& button = root.createElement<Button>("Save");
  auto& bar = root.createElement<MenuBar>();
  auto& generic = root.createElement<Element>();
  generic.setText("Plain element");
  tree.setStyleSheet(
    "label { color: #abc; font-weight: bold; } * { color: #111; padding: 2px 4px; }");
  CHECK(label.style().foreground.red == 170);
  CHECK(label.style().font.bold);
  CHECK(button.style().foreground.red == 17);
  CHECK(button.style().radius == 5);
  CHECK(bar.style().padding.left == 8);
  CHECK_THROWS_AS(bar.setCss("padding:0"), std::invalid_argument);
  label.setCss("color:#10203040; width:140px; height:40px; margin:1px 2px 3px 4px; font-size:16px");
  CHECK(label.style().foreground.alpha == 64);
  CHECK(label.style().font.size == 16);
  CHECK_THROWS_AS(label.setCss("color:white; padding:-1px"), std::invalid_argument);
  CHECK_THROWS_AS(tree.setStyleSheet("bogus { color:white }"), std::invalid_argument);
  CHECK(label.style().foreground.alpha == 64);
  CHECK(button.style().foreground.red == 17);
  graphics::DisplayList list;
  graphics::Canvas canvas(list);
  tree.paint(canvas);
  CHECK(label.bounds().y > 3);
  CHECK(label.bounds().x == 8);
  CHECK(label.bounds().width == 140);
  CHECK(label.bounds().height == 40);
  CHECK(generic.desired().height > 4);
  std::vector<std::string> seen;
  auto child = label.events.subscribe<Input>([&](const Input& e) {
    if (e.action == Action::Down) {
      seen.push_back("child");
    }
  });
  auto parent = root.events.subscribe<Input>([&](const Input& e) {
    if (e.action == Action::Down) {
      seen.push_back("parent");
    }
  });
  tree.dispatchEvent(Input{Action::Down, {10, label.bounds().y + 1}});
  CHECK(seen == std::vector<std::string>{"child", "parent"});
  label.setCss("");
  CHECK(label.style().foreground.red == 170);
}

TEST_CASE("Wheel scrolling moves hit targets and clamps offsets after resize") {
  using namespace ui;
  Context tree;
  tree.resize({120, 50});
  auto& root = tree.createElement<Panel>();
  root.setCss("overflow:auto");
  auto& first = root.createElement<Button>("First");
  auto& second = root.createElement<Button>("Second");
  first.setCss("height:50px");
  second.setCss("height:50px");
  int clicks = 0;
  auto connection = second.clicked.subscribe<Clicked>([&](auto&) {
    ++clicks;
  });
  Input wheel{Action::Wheel, {12, 12}, 0, false, {}, {0, 70}};
  REQUIRE(tree.dispatchEvent(wheel));
  CHECK(root.scrollOffset().y == 50);
  CHECK_FALSE(tree.dispatchEvent(wheel));
  CHECK(second.bounds().y == 0);
  tree.dispatchEvent(Input{Action::Down, {12, 12}});
  tree.dispatchEvent(Input{Action::Up, {12, 12}});
  CHECK(clicks == 1);
  tree.resize({300, 300});
  tree.layout();
  CHECK(root.scrollOffset().y == 0);
  tree.setRoot(nullptr);
  auto& line = tree.createElement<Label>("A deliberately long line");
  line.setScrollable(true);
  tree.resize({30, 50});
  tree.layout();
  REQUIRE(line.scrollTo({500, 0}));
  CHECK(line.scrollOffset().x == line.scrollLimit().x);
}

TEST_CASE("Overlays block click through and defer destruction while a listener runs") {
  using namespace ui;
  Context tree;
  tree.resize({320, 200});
  auto& root = tree.createElement<Panel>();
  auto& command = root.createElement<MenuBar>().addMenu("File").addItem("Open");
  command.setShortcut(Shortcut{'o'});
  auto& behind = root.createElement<Button>("Behind");
  behind.setBox({.expand = true});
  int count = 0;
  auto action = command.invoked.subscribe<MenuInvoked>([&](auto&) {
    ++count;
  });
  auto click = behind.clicked.subscribe<Clicked>([&](auto&) {
    ++count;
  });
  auto outside = [&] {
    tree.dispatchEvent(Input{Action::Down, {10, 100}});
    tree.dispatchEvent(Input{Action::Up, {10, 100}});
  };
  tree.openOverlay(OverlayKind::Popup, {100, 40, 120, 80});
  outside();
  CHECK_FALSE(tree.overlay());
  CHECK(count == 0);
  auto& modal = tree.openOverlay(OverlayKind::Modal, {100, 40, 120, 80});
  auto& close = modal.createElement<Button>("Close");
  auto dismiss = close.clicked.subscribe<Clicked>([&](auto&) {
    tree.closeOverlay();
    CHECK(tree.overlay() == &modal);
  });
  outside();
  REQUIRE(tree.overlay());
  CHECK(tree.dispatchEvent(Input{Action::KeyDown, {}, 'o'}));
  CHECK(count == 0);
  tree.dispatchEvent(Input{Action::Down, {110, 50}});
  tree.dispatchEvent(Input{Action::Up, {110, 50}});
  CHECK_FALSE(tree.overlay());
  CHECK(tree.dispatchEvent(Input{Action::KeyDown, {}, 'o'}));
  CHECK(count == 1);
  outside();
  CHECK(count == 2);
  tree.openOverlay(OverlayKind::Modal, {300, 180, 120, 80});
  graphics::DisplayList list;
  graphics::Canvas canvas(list);
  tree.paint(canvas);
  CHECK(tree.overlay()->bounds().x == 200);
  CHECK(tree.dispatchEvent(Input{Action::KeyDown, {}, 27}));
  CHECK_FALSE(tree.overlay());
  CHECK_THROWS_AS(tree.openOverlay(OverlayKind::Popup, {0, 0, 0, 0}), std::invalid_argument);
}

TEST_CASE("Panel gap overrides constructor spacing until removed") {
  ui::Context context;
  auto& panel = context.createElement<ui::Panel>(ui::Orientation::Vertical, 3);
  auto& first = panel.createElement<ui::Label>("First");
  auto& next = panel.createElement<ui::Label>("Next");
  context.resize({200, 200});
  auto gap = [&] {
    context.layout();
    return next.bounds().y - first.bounds().y - first.bounds().height;
  };
  CHECK(gap() == 3);
  panel.setCss("gap: 8px");
  CHECK(gap() == 8);
  panel.setCss("gap: 0");
  CHECK(gap() == 0);
  panel.setCss("");
  CHECK(gap() == 3);
  CHECK_THROWS_AS(panel.setCss("gap: -1px"), std::invalid_argument);
}

TEST_CASE("Image fits a pixel crop using resource density and content alignment") {
  ui::Image image;
  CHECK(image.intrinsicSize() == ui::Size{});
  image.setSource(std::make_shared<const graphics::ImageData>(
    core::Size<int>{12, 4}, std::vector<std::uint32_t>(48), 2));
  image.setSourceRect(core::Rect<int>{4, 0, 8, 4});
  CHECK(image.intrinsicSize() == ui::Size{4, 2});
  image.arrange({1, 2, 20, 20});
  graphics::DisplayList list;
  graphics::Canvas canvas(list);
  auto destination = [&](ui::ImageFit fit) {
    list.clear();
    image.setFit(fit);
    image.paint(canvas);
    REQUIRE(list.commands().size() == 4);
    return std::get<graphics::DrawImage>(list.commands()[2]).destination;
  };
  CHECK(destination(ui::ImageFit::Natural).x == 9);
  CHECK(destination(ui::ImageFit::Contain).y == 7);
  CHECK(destination(ui::ImageFit::Stretch).height == 20);
  CHECK(destination(ui::ImageFit::Cover).x == -9);
  image.setSourceRect(core::Rect<int>{5, 0, 8, 4});
  CHECK(image.intrinsicSize() == ui::Size{});
}

TEST_CASE("Editor navigates graphemes and preserves selections across undo and IME") {
  text::Editor editor;
  std::string first = "e\xcc\x81";
  std::string emoji = "👩‍💻";
  editor.reset(first + emoji);
  CHECK(editor.adjacent(false) == first.size());
  editor.select(1, first.size());
  CHECK(editor.selected() == first);
  editor.compose("文");
  CHECK(editor.value() == first + emoji);
  CHECK_FALSE(editor.replace("ab", 2));
  CHECK_FALSE(editor.replace("x", 2, [](auto) { return false; }));
  CHECK(editor.replace(editor.preedit(), 2));
  CHECK(editor.preedit().empty());
  CHECK(editor.value() == "文" + emoji);
  REQUIRE(editor.undo());
  CHECK(editor.selected() == first);
  REQUIRE(editor.redo());
  CHECK(editor.caret() == std::string("文").size());
  CHECK_THROWS_AS(editor.replace("\xff"), std::invalid_argument);
  editor.reset("one two");
  CHECK(editor.adjacent(false, true) == 4);
  editor.select(0, 0);
  CHECK(editor.adjacent(true, true) == 3);
  CHECK_FALSE(editor.undo());
}

TEST_CASE("Text position queries use retained visual lines and RTL origin") {
  auto layout = text::TextLayoutEngine{}.layout("سلام", {}, 320);
  auto start = layout.cursor(0);
  CHECK(start.x > 0);
  CHECK(layout.hitTest({start.x, 1}) == 0);
  CHECK(layout.visual(0, false) > 0);
  CHECK_THROWS_AS(layout.cursor(1), std::invalid_argument);
  auto lines = text::TextLayoutEngine{}.layout("first\nsecond");
  CHECK(lines.cursor(6).y > 0);
  CHECK(lines.hitTest({0, lines.cursor(6).y + 1}) == 6);
  CHECK(lines.selection(9, 2).size() >= 2);
  CHECK(lines.selection(2, 2).empty());
}


TEST_CASE("Semantic containers preserve native ownership, selector identity and root cascade") {
  ui::Context context;
  context.setStyleSheet("html {color:red;} :root {color:blue;} section {background-color:white;} div {background-color:black;}");
  auto& page = context.createElement<ui::Main>();
  auto& section = page.createElement<ui::Section>();
  auto& div = section.createElement<ui::Div>();
  auto& label = div.createElement<ui::Label>("Text");
  auto& panel = section.createElement<ui::Panel>();
  CHECK(page.style().foreground == graphics::Color{0,0,255});
  CHECK(label.style().foreground == graphics::Color{0,0,255});
  CHECK(section.style().background == graphics::Color{255,255,255});
  CHECK(div.style().background == graphics::Color{0,0,0});
  CHECK(panel.style().background == ui::Theme{}.panel.background);
  CHECK_FALSE(section.focusable());
  CHECK_FALSE(div.focusable());
  CHECK(label.parent() == &div);
  auto& span = div.createElement<ui::Span>();
  CHECK(span.orientation() == ui::Orientation::Horizontal);
}


TEST_CASE("Document metadata is not a widget and has a separate stylesheet layer") {
  using namespace ladybyte::ui::document;
  ui::Context context;
  std::optional<std::string> title;
  context.onDocumentTitle = [&](const auto& value) { title = value; };
  context.setStyleSheet("main {color:blue;}");
  context.setHead(makeHead(Title("Native"), Meta("description", "Document metadata"),
    Base("app://styles/"), Style("main {color:red;}")));
  CHECK(title == "Native");
  CHECK(context.head().resolve("theme.css") == "app://styles/theme.css");
  auto& page = context.createElement<ui::Main>();
  CHECK(page.style().foreground == graphics::Color{255,0,0});
  CHECK_THROWS_AS(context.setHead(makeHead(Title("Late"))), std::logic_error);
}

TEST_CASE("Logical Window and Body preserve root semantics and native text blocks") {
  ui::Context context;
  auto& window = context.createElement<ui::Window>();
  auto& body = window.createElement<ui::Body>();
  auto& heading = body.createElement<ui::H1>("A heading");
  auto& paragraph = body.createElement<ui::P>("Plain text");
  auto& pre = body.createElement<ui::Pre>("  first\n  second");
  auto& quote = body.createElement<ui::Blockquote>("Quote");
  auto& br = body.createElement<ui::Br>();
  auto& hr = body.createElement<ui::Hr>();
  CHECK(body.parent() == &window);
  CHECK(heading.style().font.bold);
  CHECK(heading.style().font.size > paragraph.style().font.size);
  CHECK(pre.style().font.family == "monospace");
  CHECK(quote.style().padding.left == 16);
  CHECK_FALSE(heading.focusable());
  CHECK_FALSE(br.focusable());
  CHECK_FALSE(hr.focusable());
  CHECK_THROWS_AS(window.createElement<ui::Body>(), std::invalid_argument);
  CHECK_THROWS_AS(body.createElement<ui::Window>(), std::invalid_argument);
  CHECK_THROWS_AS(body.createElement<ui::Body>(), std::invalid_argument);
  CHECK_THROWS_AS(window.createElement<ui::Label>(), std::invalid_argument);
  context.setStyleSheet("Window{background-color:white;} :root{color:blue;} body{padding:8px;} h1{font-size:30px;}");
  CHECK(window.style().background == graphics::Color{255,255,255});
  CHECK(body.style().padding.left == 8);
  CHECK(heading.style().font.size == 30);
  CHECK(heading.style().foreground == graphics::Color{0,0,255});
  context.resize({320,480});
  context.layout();
  CHECK(heading.bounds().height > 0);
  CHECK(br.bounds().height > 0);
  CHECK(hr.bounds().height > 0);
}

TEST_CASE("Custom properties cascade and compute on each SDL element") {
  using namespace ui;
  Context c;
  c.setStyleSheet(R"(:root { --accent: red; --alias: var(--accent); color: blue; --size: 4px; }
    button { color: var(--alias); width: 10px; width: var(--size); border: var(--size) solid var(--accent); }
    .hot { --accent: green; --size: 8px !important; }
    #save { --size: 20px; }
    .invalid { color: var(--bad, red); --bad: 3px; width: var(--missing); border-left-width: var(--bad-width); }
  )");
  auto& root = c.createElement<Panel>();
  auto& child = root.createElement<Button>("Save");
  child.setClasses({"hot"}); child.setId("save");
  child.setCss("--size: 30px; padding: var(--unknown,var(--size));");
  auto value=child.style();
  CHECK(value.foreground == (graphics::Color{255,0,0}));
  CHECK(value.border == (graphics::Color{0,128,0}));
  CHECK(value.width == 8);
  CHECK(value.borderWidth == 8);
  CHECK(value.padding == (Insets{8,8,8,8}));
  child.setClasses({"hot","invalid"});
  value=child.style();
  CHECK(value.foreground == (graphics::Color{0,0,255}));
  CHECK_FALSE(value.width);
  CHECK(value.frame.sides[3].width == 3); // Unset computes to medium.
  CHECK(value.borderWidth == 8);
  child.setCss("--size:12px !important; --a:var(--b); --b:var(--a); height:var(--a,18px)");
  CHECK(child.style().height == 18);
  CHECK(child.style().borderWidth == 12);
  CHECK_THROWS_AS(child.setCss("width: -1px"), std::invalid_argument);
  CHECK(child.style().height == 18);
  Element detached;
  detached.setCss("--one:4px; --two:var(--one); padding:var(--two) 2px; width:var(--missing, 7)px");
  CHECK(detached.style().padding == (Insets{2,4,2,4}));
  CHECK_FALSE(detached.style().width);
}

TEST_CASE("Focus custom properties invalidate layout for their consumers") {
  using namespace ui;
  Context c;
  c.resize({300,200});
  c.setStyleSheet("button { --space: 2px; padding: var(--space); } button:focus { --space: 12px; }");
  auto& root=c.createElement<Panel>();
  auto& button=root.createElement<Button>("Focus");
  c.layout();
  CHECK(button.style().padding.left == 2);
  REQUIRE(button.requestFocus());
  CHECK(c.needsLayout());
  CHECK(button.style().padding.left == 12);
}

TEST_CASE("Direction mirrors row geometry and logical alignment without reordering nodes") {
  using namespace ui;
  Context c;
  c.resize({300, 180});
  auto& root = c.createElement<Panel>();
  auto& row = root.createElement<Panel>(Orientation::Horizontal, 10);
  auto& first = row.createElement<Button>("1");
  auto& second = row.createElement<Button>("2");
  auto& third = row.createElement<Button>("3");
  for (auto* child : {&first, &second, &third})
    child->setCss("width:40px;height:20px;margin:0 6px 0 2px");
  auto& tail = root.createElement<Label>("tail");
  tail.setCss("width:40px;height:20px;margin:0 6px 0 2px");
  tail.setBox({.align = Align::Start});
  c.layout();
  CHECK(first.bounds().x == 2);
  CHECK(first.bounds().x < second.bounds().x);
  CHECK(second.bounds().x < third.bounds().x);
  CHECK(tail.bounds().x == 2);
  const auto tailY = tail.bounds().y;
  REQUIRE(first.requestFocus());
  c.setDirection(Direction::RightToLeft);
  CHECK(c.needsLayout());
  c.layout();
  CHECK(first.bounds().x == 254);
  CHECK(first.bounds().x > second.bounds().x);
  CHECK(second.bounds().x > third.bounds().x);
  CHECK(tail.bounds().x == 254);
  CHECK(tail.bounds().y == tailY);
  CHECK(first.parent() == &row);
  CHECK(first.isFocused());
  CHECK(first.style().direction == Direction::RightToLeft);
  row.setDirection(Direction::LeftToRight);
  c.layout();
  CHECK(first.bounds().x < second.bounds().x);
  row.setCss("--dir: rtl; direction:var(--dir)");
  c.layout();
  CHECK(first.bounds().x > second.bounds().x);
  CHECK(first.style().direction == Direction::RightToLeft);
  first.setCss("direction: initial; width:40px;height:20px;margin:0 6px 0 2px");
  CHECK(first.style().direction == Direction::LeftToRight);
  first.setCss("direction: inherit; width:40px;height:20px;margin:0 6px 0 2px");
  CHECK(first.style().direction == Direction::RightToLeft);
  row.setCss("direction:var(--missing)");
  CHECK(row.style().direction == Direction::RightToLeft);
  CHECK_THROWS_AS(row.setCss("direction: sideways"), std::invalid_argument);
  row.setDirection(std::nullopt);
  row.setCss("");
  c.setStyleSheet(":root {direction:ltr}");
  c.layout();
  CHECK(first.bounds().x < second.bounds().x);
  CHECK(tail.bounds().x == 2);
  c.setStyleSheet("");
  c.layout();
  CHECK(first.bounds().x > second.bounds().x);
}

TEST_CASE("Explicit text direction changes paragraph base without reversing text bytes") {
  text::TextLayoutEngine engine;
  text::FontDescriptor font;
  font.rightToLeft = false;
  auto ltr = engine.layout("ABC سلام", font);
  font.rightToLeft = true;
  auto rtl = engine.layout("ABC سلام", font);
  REQUIRE(ltr.runs.size() >= 2);
  REQUIRE(rtl.runs.size() >= 2);
  CHECK_FALSE(ltr.runs.front().rightToLeft);
  CHECK(rtl.runs.front().rightToLeft);
  CHECK(rtl.runs.back().glyphs.front().cluster == 0);
}

TEST_CASE("Text paragraphs independently detect direction and align in their content box") {
  text::TextLayoutEngine engine;
  text::FontDescriptor font;
  const std::string plain = "English\nשלום\nالعربية";
  const auto second = plain.find('\n') + 1;
  const auto third = plain.find('\n',second) + 1;
  for (bool rtlLocale : {false,true}) {
    font.fallbackRightToLeft = rtlLocale;
    auto layout = engine.layout(plain,font).aligned(240);
    REQUIRE(layout.runs.size() >= 3);
    CHECK(layout.cursor(0).x < 2);
    CHECK(layout.cursor(second).x > 210);
    CHECK(layout.cursor(third).x > 210);
    CHECK(layout.cursor(third).y > layout.cursor(second).y);
    auto point = layout.cursor(third);
    CHECK(layout.hitTest({point.x,point.y+point.height/2}) == third);
    CHECK_FALSE(layout.selection(second,third-1).empty());
    auto neutral=engine.layout("123",font).aligned(240);
    CHECK((neutral.cursor(0).x > 100) == rtlLocale);
  }
  font.rightToLeft = false;
  auto ltr=engine.layout(plain,font).aligned(240);
  CHECK(ltr.cursor(second).x < 2);
  font.rightToLeft = true;
  auto rtl=engine.layout(plain,font).aligned(240);
  CHECK(rtl.cursor(0).x > 210);
}

TEST_CASE("Layout locale does not force text base direction unless authored") {
  using namespace ui;
  Context c;
  c.setDirection(Direction::RightToLeft);
  auto& r=c.createElement<Panel>();
  auto& label=r.createElement<Label>("English");
  CHECK(label.style().direction == Direction::RightToLeft);
  CHECK_FALSE(label.style().font.rightToLeft.has_value());
  CHECK(label.style().font.fallbackRightToLeft);
  r.setDirection(Direction::LeftToRight);
  CHECK(label.style().font.rightToLeft == false);
  label.setCss("direction:rtl");
  CHECK(label.style().font.rightToLeft == true);
  label.setCss("");
  r.setDirection(std::nullopt);
  CHECK_FALSE(label.style().font.rightToLeft.has_value());
}

TEST_CASE("Logical dimensions and edges map after final direction and preserve cascade order") {
  using namespace ui;
  Context c;
  c.resize({300,200});
  auto& root=c.createElement<Panel>();
  auto& child=root.createElement<Panel>();
  child.setClasses({"logical"});
  c.setStyleSheet(".logical { padding:1px 2px 3px 4px; padding-inline: 8px 9px; "
    "margin-block: 5px 6px; border-inline-start: 2px solid red; border-start-end-radius: 7px; "
    "inline-size:60px; block-size:20px; min-inline-size:80px; max-block-size:15px; align-self:end }");
  child.setCss("padding-left:12px; --edge:11px; margin-inline-start:var(--edge); direction:rtl;");
  auto s=child.style();
  CHECK(s.padding==(Insets{12,1,8,3}));
  REQUIRE(s.margin);
  CHECK(*s.margin==(Insets{0,5,11,6}));
  CHECK(s.frame.sides[1].style==BorderStyle::Solid);
  CHECK(s.frame.corners[0].value_or(s.radius)==7);
  CHECK(s.width==60);
  CHECK(s.height==20);
  CHECK(s.minWidth==80);
  CHECK(s.maxHeight==15);
  CHECK(s.alignSelf==Align::End);
  c.layout();
  CHECK(child.bounds().width==80);
  CHECK(child.bounds().height==15);
  child.setCss("padding-inline: 10px 20px; padding-right:6px; direction:ltr");
  CHECK(child.style().padding==(Insets{10,1,6,3}));
  child.setCss("padding-inline:var(--missing);direction:rtl");
  CHECK(child.style().padding==(Insets{0,1,0,3}));
  child.setCss("--invalid: 8px nope; padding-inline:var(--invalid); direction:rtl");
  CHECK(child.style().padding==(Insets{0,1,0,3}));
  child.setCss("padding-inline-start:3px; inline-size:auto");
  CHECK_FALSE(child.style().width);
  c.setDirection(Direction::RightToLeft);
  CHECK(child.style().padding==(Insets{9,1,3,3}));
  c.setDirection(Direction::LeftToRight);
  CHECK(child.style().padding==(Insets{3,1,9,3}));
  CHECK_THROWS_AS(child.setCss("padding-inline: 1px 2px 3px"),std::invalid_argument);
  CHECK(child.style().padding==(Insets{3,1,9,3}));
  child.setId("target");
  child.setCss("direction:rtl;align-self:auto");
  c.setStyleSheet("#target {padding-right:12px;border-right-width:4px} "
    ".logical {padding:2px; padding-inline-start:8px; border-inline-start:2px solid red; align-self:end}");
  s=child.style();
  CHECK(s.padding==(Insets{2,2,12,2}));
  CHECK(s.frame.sides[1].width==4);
  CHECK_FALSE(s.alignSelf);
}

TEST_CASE("Theme subclasses are opt-in, preserves CSS and restores the native theme", "[theme]") {
  ui::Context context;
  auto& root = context.createElement<ui::Panel>();
  auto& button = root.createElement<ui::Button>("Save");
  const auto original = button.style();
  const auto light = ui::materialTokens("light");
  const auto dark = ui::materialTokens("dark");
  CHECK(!context.activeTheme());
  context.setTheme(ui::MaterialTheme("light"));
  CHECK(button.style().background == light.primary);
  CHECK(button.style().foreground == light.onPrimary);
  CHECK(root.style().background == light.surface);
  CHECK(context.theme().resolve(ui::Type::Button, {.disabled = true}).background != light.primary);
  button.setCss("background:red; border-radius:4px;");
  context.setTheme(ui::MaterialTheme("dark"));
  CHECK(root.style().background == dark.surface);
  CHECK(button.style().background == graphics::Color{255, 0, 0});
  CHECK(button.style().radius == 4);
  context.resetTheme();
  CHECK(button.style().background == graphics::Color{255, 0, 0});
  button.setCss("");
  CHECK(button.style().background == original.background);
  CHECK(button.style().foreground == original.foreground);
  CHECK(button.style().radius == original.radius);

  ui::Theme custom;
  custom.button.background = {11, 22, 33};
  context.setTheme(custom);
  CHECK(button.style().background == custom.button.background);
  CHECK(!context.activeTheme());
  context.setTheme(ui::MaterialTheme("system"));
  CHECK(button.style().background == light.primary); // SDL's explicit fallback
  CHECK_THROWS_AS(context.setTheme(ui::MaterialTheme("invalid")), std::invalid_argument);
  CHECK(button.style().background == light.primary);
}

TEST_CASE("A custom theme subclass owns its variant and token mapping", "[theme]") {
  struct Custom final : ui::Theme {
    std::string_view variant() const override { return "mocha"; }
    std::optional<ui::ThemeTokens> tokens(bool) const override {
      auto t = ui::materialTokens("dark");
      t.primary = {11,22,33};
      return t;
    }
  };
  ui::Context context;
  auto& button = context.createElement<ui::Panel>().createElement<ui::Button>("Save");
  context.setTheme(Custom{});
  CHECK(context.activeTheme()->variant() == "mocha");
  CHECK(button.style().background == graphics::Color{11,22,33});
}


TEST_CASE("Token themes style existing widgets without affecting native defaults", "[theme]") {
  using ui::Type;
  const auto native = ui::Theme{};
  const auto tokens = ui::materialTokens("dark");
  const auto theme = ui::Theme::fromTokens(tokens);
  for (auto type : {Type::Panel, Type::Toolbar, Type::Label, Type::Button, Type::Element,
      Type::MenuBar, Type::CheckBox, Type::RadioButton, Type::Switch, Type::Slider,
      Type::SpinBox, Type::ComboBox, Type::ProgressBar, Type::Separator, Type::Canvas,
      Type::Image, Type::TextInput, Type::TextArea, Type::ScrollBar, Type::Select,
      Type::ColorPicker, Type::DatePicker, Type::Div, Type::Span, Type::Main, Type::Header,
      Type::Address, Type::Article, Type::Aside, Type::Footer, Type::Hgroup, Type::Nav,
      Type::Section, Type::Search, Type::Figure, Type::Figcaption}) {
    CHECK_FALSE(native.resolve(type, {}).widgetTheme.has_value());
    CHECK(theme.resolve(type, {}).widgetTheme.has_value());
  }
  for (auto type : {Type::TextInput, Type::TextArea, Type::ComboBox, Type::Select,
      Type::SpinBox, Type::ColorPicker, Type::DatePicker}) {
    const auto normal = theme.resolve(type, {});
    const auto disabled = theme.resolve(type, {.disabled = true});
    CHECK(normal.background == tokens.surface);
    CHECK(normal.foreground == tokens.onSurface);
    CHECK(normal.border == tokens.outline);
    CHECK(normal.radius == tokens.radiusSmall);
    CHECK(disabled.background != normal.background);
    CHECK(disabled.foreground != normal.foreground);
    CHECK(theme.resolve(type, {.focusVisible = true}).frame.outline.color == tokens.primary);
  }
  for (auto type : {Type::CheckBox, Type::RadioButton, Type::Switch}) {
    auto unchecked = theme.resolve(type, {});
    auto checked = theme.resolve(type, {.checked = true});
    CHECK(checked.foreground == unchecked.foreground);
    CHECK(checked.widgetTheme->indicator == tokens.primary);
    CHECK(unchecked.widgetTheme->indicator == tokens.onSurfaceVariant);
    CHECK(checked.widgetTheme->onIndicator == tokens.onPrimary);
    CHECK(theme.resolve(type, {.disabled = true, .checked = true}).widgetTheme->indicator != tokens.primary);
  }
  CHECK(theme.resolve(Type::Slider, {}).foreground == tokens.primary);
  CHECK(theme.resolve(Type::ProgressBar, {}).border == tokens.outlineVariant);
  CHECK(theme.resolve(Type::Separator, {}).foreground == tokens.outlineVariant);
  CHECK(theme.resolve(Type::ScrollBar, {}).foreground == tokens.outline);
  CHECK(theme.resolve(Type::Button, {.hovered = true}).background != tokens.primary);
  CHECK(theme.resolve(Type::Button, {.pressed = true}).background != tokens.primary);
  CHECK(theme.resolve(Type::Button, {.focusVisible = true}).frame.outline.width == 2);
  CHECK_FALSE(theme.resolve(Type::Button, {.disabled = true, .focusVisible = true}).frame.outline.width.has_value());

  ui::Context context;
  auto& root = context.createElement<ui::Panel>();
  auto& check = root.createElement<ui::CheckBox>("Remember");
  auto& input = root.createElement<ui::TextInput>();
  context.setTheme(ui::MaterialTheme("dark"));
  check.setChecked(true);
  CHECK(check.style().widgetTheme->indicator == tokens.primary);
  // Inspect the actual display-list paint, not only the resolved token roles.
  check.arrange({0, 0, 160, 40});
  graphics::DisplayList paints;
  graphics::Canvas canvas(paints);
  check.paint(canvas);
  auto hasFill = [&](graphics::Color color) {
    return std::ranges::any_of(paints.commands(), [&](const auto& command) {
      if (auto* rect = std::get_if<graphics::DrawRect>(&command))
        return rect->paint.style == graphics::PaintStyle::Fill && rect->paint.color == color;
      return false;
    });
  };
  CHECK(hasFill(tokens.primary));
  CHECK(hasFill(tokens.onPrimary));
  check.setCss("color: red; background: blue;");
  CHECK(check.style().foreground == graphics::Color{255,0,0});
  CHECK(check.style().background == graphics::Color{0,0,255});
  root.setEnabled(false);
  CHECK(check.style().widgetTheme->indicator != tokens.primary);
  CHECK(input.style().background != tokens.surface);
  context.resetTheme();
  CHECK_FALSE(check.style().widgetTheme.has_value());
  CHECK(check.style().foreground == graphics::Color{255,0,0});
  ui::Context semantic;
  auto& page = semantic.createElement<ui::Main>();
  auto& section = page.createElement<ui::Section>();
  semantic.setTheme(ui::MaterialTheme("dark"));
  CHECK(page.style().background == tokens.surface);
  CHECK(section.style().background.alpha == 0);
  page.setCss("background:red;");
  CHECK(page.style().background == graphics::Color{255,0,0});
}

TEST_CASE("Unified themes, document metadata and logical CSS compose") {
  using namespace ui;
  Context c;
  c.setTheme(MaterialTheme("dark"));
  c.setDirection(Direction::RightToLeft);
  c.setHead(document::makeHead(document::Style("h1 { --space: 13px; padding-inline-start: var(--space); color: red; }")));
  auto& window=c.createElement<Window>();
  auto& body=window.createElement<Body>();
  auto& heading=body.createElement<H1>("Heading");
  auto& field=body.createElement<TextInput>();
  CHECK(window.style().background == materialTokens("dark").surface);
  CHECK(heading.style().font.bold);
  CHECK(heading.style().font.size > field.style().font.size);
  CHECK(heading.style().padding.right == 13);
  CHECK(heading.style().foreground == graphics::Color{255,0,0});
  field.setCss("min-block-size: 15px; max-block-size: 20px;");
  c.resize({320,480});
  c.layout();
  CHECK(field.bounds().height <= 20);
  CHECK_FALSE(heading.style().font.rightToLeft.has_value());
}

TEST_CASE("Rich inline model validates UTF-8 and shapes nested styles together") {
  using core::RichText;
  using core::InlineTag;
  auto value = RichText::join("hello ", RichText::mark(InlineTag::Strong,
    RichText::join("bold ", RichText::mark(InlineTag::Em, RichText::text("italic")))),
    " ", RichText::mark(InlineTag::Sup, RichText::text("2")),
    RichText::mark(InlineTag::U, RichText::text("underline")),
    RichText::mark(InlineTag::Del, RichText::text("strike")),
    RichText::mark(InlineTag::Mark, RichText::text("marked")), RichText::mark(InlineTag::Br),
    RichText::mark(InlineTag::Bdi, RichText::text("שלום")), RichText::mark(InlineTag::Wbr));
  CHECK(value.plain() == "hello bold italic 2underlinestrikemarked\nשלום");
  auto runs = value.runs();
  CHECK(std::ranges::any_of(runs, [](auto& r) { return r.style.bold && r.style.italic; }));
  CHECK(std::ranges::any_of(runs, [](auto& r) { return r.style.rise > 0 && r.style.scale < 1; }));
  CHECK_THROWS_AS(RichText::text(std::string_view("\xc0\x80", 2)), std::invalid_argument);
  CHECK_THROWS_AS(RichText::text(std::string_view("\xed\xa0\x80", 3)), std::invalid_argument);
  CHECK_THROWS_AS(RichText::mark(InlineTag::Bdo, RichText::text("a")), std::invalid_argument);
  CHECK_THROWS_AS(RichText::mark(InlineTag::Br, RichText::text("no")), std::invalid_argument);
  CHECK_THROWS_AS(RichText::mark(InlineTag::Strong, {}, {{"onclick", "bad"}}), std::invalid_argument);
  text::TextLayoutEngine engine;
  text::FontDescriptor font;
  font.size = 20;
  auto layout = engine.layout(value, font, 150);
  CHECK(layout.size.height > 40);
  CHECK(std::ranges::any_of(layout.runs, [](const auto& r) { return r.fontSize < 20; }));
  CHECK(std::ranges::any_of(layout.runs, [](const auto& r) { return r.underline; }));
  CHECK(std::ranges::any_of(layout.runs, [](const auto& r) { return r.strike; }));
  CHECK(std::ranges::any_of(layout.runs, [](const auto& r) { return r.highlight; }));
  auto aligned = layout.aligned(180);
  CHECK(std::ranges::any_of(aligned.runs, [](const auto& r) { return r.highlight; }));
  ui::P paragraph;
  paragraph.setRichText(value);
  CHECK(paragraph.richText() == value);
  paragraph.setText("plain");
  CHECK_FALSE(paragraph.richText());
  CHECK(paragraph.text() == "plain");
}


TEST_CASE("Ruby groups reserve annotation geometry and retain logical base byte offsets") {
  using core::RichText;
  using core::InlineTag;
  auto rt = [](std::string_view text) { return RichText::mark(InlineTag::Rt, RichText::text(text)); };
  auto rp = [](std::string_view text) { return RichText::mark(InlineTag::Rp, RichText::text(text)); };
  auto ruby = RichText::mark(InlineTag::Ruby, RichText::join(
    RichText::mark(InlineTag::Strong, RichText::text("AB")),
    rp("("), rt("pronunciation"), rp(")"), "CD", rt("reading")));
  CHECK(ruby.plain() == "ABCD");
  auto runs = ruby.runs();
  REQUIRE(runs.size() == 2);
  REQUIRE(runs[0].ruby);
  REQUIRE(runs[1].ruby);
  CHECK(runs[0].ruby->base.front().style.bold);
  CHECK(runs[0].ruby->annotation.front().text == "pronunciation");
  CHECK(runs[0].ruby->annotation.front().style.scale < runs[0].ruby->base.front().style.scale);
  CHECK_THROWS_AS(rt("orphan").plain(), std::invalid_argument);
  CHECK_THROWS_AS(RichText::mark(InlineTag::Ruby, rt("no base")), std::invalid_argument);
  CHECK_THROWS_AS(RichText::mark(InlineTag::Ruby, RichText::text("no reading")), std::invalid_argument);
  CHECK_THROWS_AS(RichText::mark(InlineTag::Ruby,
    RichText::join("base", RichText::mark(InlineTag::Br), rt("reading"))), std::invalid_argument);
  CHECK_THROWS_AS(RichText::mark(InlineTag::Ruby, RichText::join(ruby, rt("nested"))), std::invalid_argument);

  text::TextLayoutEngine engine;
  text::FontDescriptor font;
  font.size = 24;
  auto first = engine.layout(RichText::mark(InlineTag::Ruby, RichText::join("AB", rt("pronunciation"))), font);
  auto plain = engine.layout("AB", font);
  CHECK(first.size.width > plain.size.width);
  CHECK(first.size.height > plain.size.height);
  REQUIRE(first.runs.size() >= 2);
  const auto base = std::ranges::find_if(first.runs, [](const auto& r) { return r.fontSize >= 20; });
  const auto reading = std::ranges::find_if(first.runs, [](const auto& r) { return r.fontSize < 20; });
  REQUIRE(base != first.runs.end());
  REQUIRE(reading != first.runs.end());
  CHECK(reading->origin.y < base->origin.y);
  CHECK(std::abs((reading->logicalBounds.x + reading->logicalBounds.width/2) -
    (base->logicalBounds.x + base->logicalBounds.width/2)) < 2);

  auto text = RichText::join("X", ruby, "Y");
  auto layout = engine.layout(text, font);
  REQUIRE_FALSE(layout.selection(1,3).empty());
  auto rubyBox = layout.selection(1,3).front();
  CHECK(rubyBox.width >= first.size.width - 3);
  auto hit = layout.hitTest({rubyBox.x + rubyBox.width/2, rubyBox.y + rubyBox.height/2});
  CHECK((hit == 1 || hit == 3)); // atomic base range
  CHECK(layout.cursor(6).x >= layout.cursor(5).x);
  CHECK(layout.visual(1, true) >= 3);
  auto wrapped = engine.layout(RichText::join(ruby, " word"), font, first.size.width + 2);
  CHECK(wrapped.size.height > first.size.height);
  auto wrapSelection = wrapped.selection(0, 2);
  REQUIRE(wrapSelection.size() == 1);
  CHECK(wrapSelection.front().width >= first.size.width - 3);
  auto annotationPoint = math::Vec2{wrapSelection.front().x + wrapSelection.front().width*.75f,
    wrapSelection.front().y + 1};
  CHECK(wrapped.hitTest(annotationPoint) == 2);
  // Identical neighboring shape attributes must still project both readings.
  auto identical = engine.layout(RichText::mark(InlineTag::Ruby,
    RichText::join("AA", rt("same"), "AA", rt("same"))), font);
  CHECK(std::ranges::count_if(identical.runs, [](const auto& r) { return r.fontSize < 20; }) == 2);
  auto aligned = wrapped.aligned(first.size.width + 20);
  CHECK(std::ranges::count_if(aligned.runs, [](const auto& r) { return r.fontSize < 20; }) >= 2);

  auto rtl = RichText::mark(InlineTag::Ruby, RichText::join("שלום", rt("shalom")));
  auto rtlLayout = engine.layout(rtl, font);
  REQUIRE_FALSE(rtlLayout.selection(0,rtl.plain().size()).empty());
  CHECK(std::ranges::any_of(rtlLayout.runs, [](const auto& r) { return r.rightToLeft; }));
  CHECK(rtlLayout.cursor(rtl.plain().size()).x <= rtlLayout.cursor(0).x + 1);
}

TEST_CASE("Inline anchors validate targets, preserve logical ranges and activate actual visual regions") {
  using core::RichText;
  using core::InlineTag;
  auto anchor = [](std::string href, RichText content) {
    return RichText::mark(InlineTag::A, std::move(content), {{"href", std::move(href)}});
  };
  for (auto good : {"https://example.com/lesson", "HTTP://example.com", "mailto:a@example.com",
    "/lesson/2", "lesson/2#review", "#review"}) CHECK(core::safeInlineHref(good));
  for (auto bad : {"javascript:alert(1)", "data:text/html,x", "file:///tmp/x", "//example.com",
    " https://example.com", "https://", "https://user@example.com", "https:example.com",
    "ja\tvascript:alert(1)", "https://example.com/\\x", ""}) CHECK_FALSE(core::safeInlineHref(bad));
  CHECK_THROWS_AS(anchor("javascript:alert(1)", RichText::text("unsafe")), std::invalid_argument);
  CHECK_THROWS_AS(anchor("/x", anchor("/y", RichText::text("nested"))), std::invalid_argument);
  CHECK_THROWS_AS(anchor("/x", RichText::text(" ")), std::invalid_argument);
  auto ruby = RichText::mark(InlineTag::Ruby, RichText::join("漢",RichText::mark(InlineTag::Rt, RichText::text("かん"))));
  auto linkedRuby = anchor("#kan",ruby);
  REQUIRE(linkedRuby.links().size() == 1);
  CHECK(linkedRuby.links().front().end == 3);
  auto rubyLayout = text::TextLayoutEngine{}.layout(linkedRuby,{},100);
  auto rubyRect = rubyLayout.selection(0,3);
  REQUIRE_FALSE(rubyRect.empty());
  CHECK(rubyRect.front().height > 10);
  CHECK_THROWS_AS(RichText::mark(InlineTag::Ruby,RichText::join(anchor("#kan",RichText::text("漢")),
    RichText::mark(InlineTag::Rt,RichText::text("かん")))),std::invalid_argument);
  auto rich = RichText::join("Plain ", anchor("/long",RichText::text("a wrapped link that reaches multiple lines")),
    " other ", RichText::mark(InlineTag::Bdi,anchor("#rtl",RichText::text("שלום")),{{"dir","rtl"}}));
  auto links = rich.links();
  REQUIRE(links.size() == 2);
  CHECK(links[0].start == 6);
  CHECK(links[1].href == "#rtl");
  CHECK(links[1].end - links[1].start == 8);

  ui::Context c;
  auto& stack = c.createElement<ui::Panel>();
  auto& before = stack.createElement<ui::Button>("before");
  auto& paragraph = stack.createElement<ui::P>();
  paragraph.setCss("padding:0px; border-width:0px; width:100px; font-size:16px;");
  paragraph.setRichText(rich);
  auto& after = stack.createElement<ui::Button>("after");
  std::vector<std::string> activated;
  auto subscription = paragraph.events.subscribe<ui::LinkActivated>([&](const ui::LinkActivated& event) {
    activated.push_back(event.href);
  });
  c.resize({180,300}); c.layout();
  REQUIRE(paragraph.focusable());
  REQUIRE(before.requestFocus());
  REQUIRE(c.focusManager().focusNext());
  CHECK(paragraph.isFocused());
  auto enter = [&] {
    CHECK(c.dispatchEvent(ui::Input{ui::Action::KeyDown,{},13}));
    CHECK(c.dispatchEvent(ui::Input{ui::Action::KeyDown,{},13,true}));
    CHECK(c.dispatchEvent(ui::Input{ui::Action::KeyUp,{},13}));
  };
  enter();
  REQUIRE(c.focusManager().focusNext()); enter();
  CHECK(activated == std::vector<std::string>{"/long","#rtl"});
  REQUIRE(c.focusManager().focusNext());
  CHECK(after.isFocused());
  REQUIRE(c.focusManager().focusPrevious()); enter();
  CHECK(activated.back() == "#rtl");
  REQUIRE(c.focusManager().focusPrevious()); enter();
  CHECK(activated.back() == "/long");

  auto bounds = paragraph.bounds();
  auto layout = text::TextLayoutEngine{}.layout(rich,paragraph.style().font,bounds.width).aligned(bounds.width);
  auto fragments = layout.selection(links[0].start,links[0].end);
  REQUIRE(fragments.size() >= 2);
  auto point = [&](core::Rect<float> rect) {
    return ui::Vec2{bounds.x+rect.x+rect.width/2,bounds.y+(bounds.height-layout.size.height)/2+rect.y+rect.height/2};
  };
  auto click = [&](ui::Vec2 p) {
    c.dispatchEvent(ui::Input{ui::Action::Down,p});
    c.dispatchEvent(ui::Input{ui::Action::Up,p});
  };
  auto n = activated.size();
  click(point(layout.selection(0,5).front()));
  CHECK(activated.size() == n);
  click(point(fragments.back()));
  REQUIRE(activated.size() == n + 1);
  CHECK(activated.back() == "/long");
  CHECK_FALSE(paragraph.focusVisible());
  REQUIRE(c.focusManager().focusNext());
  CHECK(paragraph.isFocused());
  CHECK(paragraph.focusVisible()); // pointer-to-keyboard traversal reveals the next inline link
  auto rtl = layout.selection(links[1].start,links[1].end);
  std::erase_if(rtl, [](auto rect){ return rect.empty(); });
  REQUIRE_FALSE(rtl.empty());
  auto rtlPoint = point(rtl.front());
  CAPTURE(bounds.x,bounds.y,bounds.width,bounds.height,layout.size.width,layout.size.height,rtl.front().x,rtl.front().y,rtl.front().width,rtl.front().height,rtlPoint.x,rtlPoint.y);
  click(rtlPoint);
  CHECK(activated.back() == "#rtl");
  paragraph.setText("Plain replacement");
  CHECK_FALSE(paragraph.focusable());
  CHECK_FALSE(paragraph.isFocused());
}

TEST_CASE("Rich inline CSS uses native cascade, scoped variables and glyph colors") {
  using core::RichText;
  using core::InlineTag;
  ui::Context tree;
  tree.setStyleSheet("p { --accent: red; color: black; font-size: 15px; } "
    "strong { font-size: 21px; color: blue; } span { color: red; } "
    ".highlight { color: var(--accent); text-decoration: underline; } "
    "#key { color: green; }");
  auto& root = tree.createElement<ui::Panel>();
  root.setStyleScope({ui::declarative::inlineStyleSource("span.highlight, #unused { --accent: #123456; }")});
  auto& paragraph = root.createElement<ui::P>();
  auto nested = RichText::mark(InlineTag::Strong,
    RichText::mark(InlineTag::Span, RichText::text("styled"), {{"class","highlight"},{"id","key"},
      {"style","color: var(--accent); background-color:#10203080; font-size: 30px; font-weight:normal"}}));
  paragraph.setRichText(RichText::join("Plain ", nested, " ends"));
  tree.resize({320,160});
  tree.layout();
  graphics::DisplayList list;
  graphics::Canvas canvas(list);
  tree.paint(canvas);
  bool found = false;
  for (const auto& command : list.commands()) {
    if (auto glyph = std::get_if<graphics::DrawGlyphRun>(&command)) {
      if (glyph->run.foreground == core::InlineColor{0x12,0x34,0x56,255}) {
        found = true;
        CHECK(glyph->run.fontSize == 30.f);
        CHECK(glyph->run.underline);
        CHECK(glyph->run.background == core::InlineColor{0x10,0x20,0x30,0x80});
      }
    }
  }
  CHECK(found);
  root.setStyleScope({});
  tree.layout(); list.clear(); tree.paint(canvas);
  found = false;
  for (const auto& command : list.commands()) if (auto glyph = std::get_if<graphics::DrawGlyphRun>(&command))
    if (glyph->run.foreground == core::InlineColor{255,0,0,255} && glyph->run.fontSize == 30.f) found = true;
  CHECK(found);
  CHECK_THROWS_AS(paragraph.setRichText(RichText::mark(InlineTag::Span, RichText::text("reject"),
    {{"style","background-color:url(https://example.com/image)"}})), std::invalid_argument);
  CHECK(paragraph.text() == "Plain styled ends");
}

TEST_CASE("Styled links retain Ruby geometry, CSS inheritance and activation") {
  using core::RichText;
  using core::InlineTag;
  auto reading = RichText::mark(InlineTag::Ruby, RichText::join(
    RichText::mark(InlineTag::Span, RichText::text("漢"), {{"class","base"}}),
    RichText::mark(InlineTag::Rt, RichText::text("かん"),
      {{"id","reading"},{"style","font-size:12px;color:var(--reading)"}})),
    {{"class","ruby-word"}});
  auto link = RichText::mark(InlineTag::A, reading,
    {{"href","/lesson"},{"class","link"},{"style","--reading:#123456"}});
  ui::Context tree;
  tree.setStyleSheet("p {font-size:18px;} .ruby-word {font-size:28px;} "
    "a {color:green;} .base {color:red;} #reading {color:blue;}");
  auto& paragraph = tree.createElement<ui::P>();
  paragraph.setRichText(link);
  std::vector<std::string> events;
  auto connection = paragraph.events.subscribe<ui::LinkActivated>([&](const ui::LinkActivated& e) { events.push_back(e.href); });
  tree.resize({320,160}); tree.layout();
  graphics::DisplayList list; graphics::Canvas canvas(list); tree.paint(canvas);
  std::optional<ui::Vec2> readingPoint;
  std::optional<float> baseY, readingY;
  for (auto& command : list.commands()) if (auto* glyph = std::get_if<graphics::DrawGlyphRun>(&command)) {
    if (glyph->run.foreground == core::InlineColor{255,0,0,255}) {
      CHECK(glyph->run.fontSize == 28.f);
      baseY = glyph->position.y + glyph->run.logicalBounds.y;
    }
    if (glyph->run.foreground == core::InlineColor{0x12,0x34,0x56,255}) {
      CHECK(glyph->run.fontSize == 12.f);
      const auto& b = glyph->run.logicalBounds;
      readingY = glyph->position.y + b.y;
      readingPoint = ui::Vec2{glyph->position.x + b.x + b.width/2, glyph->position.y + b.y + b.height/2};
    }
  }
  REQUIRE(baseY);
  REQUIRE(readingY);
  CHECK(*readingY < *baseY);
  REQUIRE(readingPoint);
  tree.dispatchEvent(ui::Input{ui::Action::Down,*readingPoint});
  tree.dispatchEvent(ui::Input{ui::Action::Up,*readingPoint});
  CHECK(events == std::vector<std::string>{"/lesson"});
  REQUIRE(paragraph.isFocused());
  CHECK(tree.dispatchEvent(ui::Input{ui::Action::KeyDown,{},13}));
  CHECK(tree.dispatchEvent(ui::Input{ui::Action::KeyUp,{},13}));
  CHECK(events.size() == 2);
}

TEST_CASE("Compound selector lists cascade using only the best matching specificity") {
  using namespace ladybyte;
  ui::Context context;
  auto& root=context.createElement<ui::Panel>();
  auto& button=root.createElement<ui::Button>("Save");
  button.setId("save");button.setClasses({"hot","active","café"});
  context.setStyleSheet(R"(
    Button.hot, #missing { color:red; }
    .hot.active { color:green; }
    #save { background-color:blue; }
    .hot.hot.hot.hot.hot.hot.hot.hot.hot.hot.hot { background-color:red; }
    Button#save.hot, #missing2 { padding:7px; }
    #save { padding:4px; }
    .caf\e9 { margin:2px; }
  )");
  CHECK(button.style().foreground==graphics::Color{0,128,0});
  CHECK(button.style().background==graphics::Color{0,0,255});
  CHECK(button.style().padding.left==7);
  REQUIRE(button.style().margin);
  CHECK(button.style().margin->left==2);
  // A matched ID arm elevates the list, even if a different arm also matches.
  context.setStyleSheet("#save, Button.hot {color:red;} .hot.active {color:green;}");
  CHECK(button.style().foreground==graphics::Color{255,0,0});
  button.setId("another");
  CHECK(button.style().foreground==graphics::Color{0,128,0});
  button.setClasses({"hot"});
  CHECK(button.style().foreground==graphics::Color{255,0,0});
  // A malformed list rejects the entire sheet, preserving the previous cascade.
  for(const auto* sheet: {"Button, {color:blue;}","Button,,.hot {color:blue;}",
      "Button > {color:blue;}","Button + + Label {color:blue;}","Button:has(>) {color:blue;}"}) {
    CHECK_THROWS_AS(context.setStyleSheet(sheet),std::invalid_argument);
    CHECK(button.style().foreground==graphics::Color{255,0,0});
  }
}

TEST_CASE("Relationship selectors resolve ordered retained widgets, scope and rich inline siblings") {
  using namespace ladybyte;
  ui::Context context;
  auto& root=context.createElement<ui::Panel>(); root.setId("outer");
  auto& scope=root.createElement<ui::Panel>(); scope.setClasses({"group"});
  auto& button=scope.createElement<ui::Button>("Trigger");button.setClasses({"trigger"});
  auto& label=scope.createElement<ui::Label>("Adjacent");
  auto& nested=scope.createElement<ui::Panel>();
  auto& target=nested.createElement<ui::Button>("Target");target.setId("target");
  const auto defaultMargin=target.style().margin;
  context.setStyleSheet(R"(
    Panel.group Button { padding: 2px; }
    Panel.group > Button { padding: 7px; }
    .trigger + Label { background-color: red; }
    .trigger ~ Panel > Button { margin: 4px; }
    #outer Button { color: blue; }
  )");
  CHECK(button.style().padding.left==7);
  CHECK(target.style().padding.left==2);
  CHECK(label.style().background==graphics::Color{255,0,0});
  REQUIRE(target.style().margin); CHECK(target.style().margin->left==4);
  scope.setStyleScope({ui::declarative::inlineStyleSource(
    ":scope Button { border-radius: 12px; } #outer #target {color:red;}")});
  CHECK(target.style().foreground==graphics::Color{0,0,255});
  CHECK(target.style().radius==12);
  button.setClasses({"other"});
  CHECK(label.style().background!=graphics::Color{255,0,0});
  CHECK(target.style().margin==defaultMargin);
  button.setClasses({"trigger"});
  scope.moveChild(button,2);
  CHECK(label.style().background!=graphics::Color{255,0,0});
  CHECK(target.style().margin==defaultMargin);
  scope.moveChild(button,0);
  CHECK(label.style().background==graphics::Color{255,0,0});
  auto detached=scope.remove(button);
  CHECK(label.style().background!=graphics::Color{255,0,0});
  scope.add(std::move(detached));
  CHECK(label.style().background!=graphics::Color{255,0,0});

  using core::RichText;using core::InlineTag;
  auto& paragraph=scope.createElement<ui::P>();
  paragraph.setRichText(RichText::join(
    RichText::mark(InlineTag::Strong,RichText::text("prior")),
    " text ",
    RichText::mark(InlineTag::Span,RichText::text("target"),{{"class","word"}})));
  context.setStyleSheet("Panel.group > p strong + span.word {color:#123456;font-size:30px;}");
  context.resize({400,400});context.layout();
  graphics::DisplayList list;graphics::Canvas canvas(list);context.paint(canvas);
  bool found=false;
  for(const auto& command:list.commands())
    if(auto* glyph=std::get_if<graphics::DrawGlyphRun>(&command))
      if(glyph->run.foreground==core::InlineColor{0x12,0x34,0x56,255}) {
        found=true;CHECK(std::abs(glyph->run.fontSize-30.f)<0.02f);
      }
  CHECK(found);
}

TEST_CASE("Structural selectors use authored order, logical types, and text emptiness") {
  ui::Context context;
  auto& root=context.createElement<ui::Panel>();
  auto& first=root.createElement<ui::Button>("First");
  auto& label=root.createElement<ui::Label>("");
  auto& second=root.createElement<ui::Button>("Second");
  auto baseline=first.style().foreground;
  context.setStyleSheet("Panel > Button:nth-of-type(2) {color:red;}"
    "Panel > :nth-child(2) {padding:8px;} Button:last-child {margin:9px;}"
    "Label:empty {background:blue;} Panel.empty-parent:empty + Label {color:green;}"
    "p > strong + span:nth-child(2) {color:#123456;}");
  CHECK(second.style().foreground==graphics::Color{255,0,0});
  CHECK(label.style().padding.left==8);
  REQUIRE(second.style().margin);CHECK(second.style().margin->left==9);
  CHECK(label.style().background==graphics::Color{0,0,255});
  label.setText(" ");CHECK(label.style().background!=graphics::Color{0,0,255});
  label.setText("");CHECK(label.style().background==graphics::Color{0,0,255});
  label.setVisible(false);CHECK(second.style().foreground==graphics::Color{255,0,0});
  root.moveChild(second,0);CHECK(first.style().foreground==graphics::Color{255,0,0});
  CHECK(first.style().padding.left==8);
  auto removed=root.remove(second);CHECK(first.style().foreground==baseline);
  auto& empty=root.createElement<ui::Panel>();empty.setClasses({"empty-parent"});
  auto& next=root.createElement<ui::Label>("Next");
  CHECK(next.style().foreground==graphics::Color{0,128,0});
  auto& child=empty.createElement<ui::Label>("Child");
  CHECK(next.style().foreground!=graphics::Color{0,128,0});
  empty.remove(child);CHECK(next.style().foreground==graphics::Color{0,128,0});

  using core::RichText;using core::InlineTag;
  auto& paragraph=root.createElement<ui::P>();
  paragraph.setRichText(RichText::join(RichText::mark(InlineTag::Strong,RichText::text("A")),
    " text ",RichText::mark(InlineTag::Span,RichText::text("B"))));
  context.resize({400,400});context.layout();
  graphics::DisplayList list;graphics::Canvas canvas(list);context.paint(canvas);
  bool found=false;
  for(const auto& command:list.commands())
    if(auto* glyph=std::get_if<graphics::DrawGlyphRun>(&command))
      found|=glyph->run.foreground==core::InlineColor{0x12,0x34,0x56,255};
  CHECK(found);
}

TEST_CASE("Attribute selectors match authored metadata and update retained controls") {
  ui::Context context;
  auto& root=context.createElement<ui::Panel>();
  auto& button=root.createElement<ui::Button>("Save");
  auto& label=root.createElement<ui::Label>("Next");
  auto& toggle=root.createElement<ui::CheckBox>();
  auto& details=root.createElement<ui::Details>();
  auto& paragraph=root.createElement<ui::P>();
  button.setDataAttributes({{"data-state","Ready"},{"data-empty",""},{"data-words","one two"},{"data-locale","en-US"}});
  button.setFormName("save");
  root.setStyleScope({ui::declarative::inlineStyleSource(
    R"CSS(Button[data-state="Ready" s][data-empty=''] {color:red;}
      Button[data-words~=two][data-locale|=en][name=save] {padding:8px;}
      Button[data-state^=Re][data-state$=dy][data-state*=ea] {margin:9px;}
      Button[data-state=ready i] + Label {color:green;}
      Button[disabled] + Label {background:blue;}
      CheckBox[checked] {color:red;}
      Button[dir=RTL] {border-radius:11px;}
      Button[hidden] + Label {padding:17px;}
      Details[open] {padding:19px;}
      p a[href^="https:"] {color:#123456;})CSS")});
  CHECK(button.style().foreground==graphics::Color{255,0,0});
  CHECK(button.style().padding.left==8);
  REQUIRE(button.style().margin);CHECK(button.style().margin->left==9);
  CHECK(label.style().foreground==graphics::Color{0,128,0});
  button.setDataAttribute("data-state","ready");
  CHECK(button.style().foreground!=graphics::Color{255,0,0});
  CHECK(label.style().foreground==graphics::Color{0,128,0});
  button.setDataAttribute("data-state",std::nullopt);
  CHECK(label.style().foreground!=graphics::Color{0,128,0});
  button.setFormName("other");CHECK(button.style().padding.left!=8);
  button.setEnabled(false);CHECK(label.style().background==graphics::Color{0,0,255});
  button.setEnabled(true);CHECK(label.style().background!=graphics::Color{0,0,255});
  button.setDirection(ui::Direction::RightToLeft);CHECK(button.style().radius==11);
  button.setDirection(std::nullopt);CHECK(button.style().radius!=11);
  toggle.setChecked(true);CHECK(toggle.style().foreground==graphics::Color{255,0,0});
  toggle.setChecked(false);CHECK(toggle.style().foreground!=graphics::Color{255,0,0});
  button.setVisible(false);CHECK(label.style().padding.left==17);
  button.setVisible(true);CHECK(label.style().padding.left!=17);
  details.setOpen(true);CHECK(details.style().padding.left==19);
  details.setOpen(false);CHECK(details.style().padding.left!=19);
  paragraph.setRichText(core::RichText::mark(core::InlineTag::A,core::RichText::text("Read"),{{"href","https://example.com"}}));
  context.resize({400,400});context.layout();
  graphics::DisplayList list;graphics::Canvas canvas(list);context.paint(canvas);
  bool found=false;
  for(const auto& command:list.commands())
    if(auto* glyph=std::get_if<graphics::DrawGlyphRun>(&command))
      found|=glyph->run.foreground==core::InlineColor{0x12,0x34,0x56,255};
  CHECK(found);
  const auto attrs=button.dataAttributes();
  CHECK_THROWS_AS(button.setDataAttribute("data-lb-private","x"),std::invalid_argument);
  CHECK_THROWS_AS(button.setDataAttributes({{"data-duplicate","a"},{"DATA-DUPLICATE","b"}}),std::invalid_argument);
  CHECK(button.dataAttributes()==attrs);
}

TEST_CASE("Functional selectors match nested lists, relative relations, and filtered positions") {
  ui::Context context;
  auto& root=context.createElement<ui::Panel>();
  auto& first=root.createElement<ui::Button>("First");first.setClasses({"hot"});
  auto& label=root.createElement<ui::Label>("Middle");
  auto& second=root.createElement<ui::Button>("Second");second.setClasses({"hot"});
  auto& paragraph=root.createElement<ui::P>();
  context.setStyleSheet("Panel:has(> Button[data-state=ready]) {padding:9px;}"
     "Button:nth-child(2 of Button.hot) {color:red;}"
     "Button:is(.hot,#absent) {margin:8px;}"
     "Button:where(.hot) {border-radius:7px;}"
     "Button:not(.cold):has(+ Label) {background:blue;}"
     "Panel:has(> p a[href]) {border-radius:11px;}");
  CHECK(second.style().foreground==graphics::Color{255,0,0});
  CHECK(first.style().background==graphics::Color{0,0,255});
  CHECK(first.style().radius==7);
  REQUIRE(first.style().margin);CHECK(first.style().margin->left==8);
  first.setDataAttribute("data-state","ready");CHECK(root.style().padding.left==9);
  first.setDataAttribute("data-state",std::nullopt);CHECK(root.style().padding.left!=9);
  first.setClasses({"cold"});CHECK(second.style().foreground!=graphics::Color{255,0,0});
  CHECK(first.style().background!=graphics::Color{0,0,255});
  first.setClasses({"hot"});
  root.moveChild(second,0);CHECK(first.style().foreground==graphics::Color{255,0,0});
  paragraph.setRichText(core::RichText::mark(core::InlineTag::A,core::RichText::text("Read"),{{"href","https://example.com"}}));
  CHECK(root.style().radius==11);
  paragraph.setText("Plain text");CHECK(root.style().radius!=11);
  root.setStyleScope({ui::declarative::inlineStyleSource(":scope:has(> Button.hot) {padding:13px;}")});
  CHECK(root.style().padding.left==13);
  (void)label;
}

TEST_CASE("Control state selectors distinguish effective enabled state and authored attributes") {
  using namespace ladybyte;
  ui::Context context;
  auto& root=context.createElement<ui::Panel>();
  auto& group=root.createElement<ui::Panel>();
  auto& button=group.createElement<ui::Button>("Save");
  auto& toggle=group.createElement<ui::CheckBox>();
  auto& following=group.createElement<ui::Label>("Next");
  auto& radioA=group.createElement<ui::RadioButton>("A");
  auto& radioB=group.createElement<ui::RadioButton>("B");
  auto& sw=group.createElement<ui::Switch>();
  group.setStyleScope({ui::declarative::inlineStyleSource(
    "Button:enabled {padding:7px;} Button:disabled {padding:12px;}"
    "Button[disabled] {border-radius:11px;} Panel:disabled {padding:97px;}"
    "Label:enabled {padding:98px;} Label:checked {padding:99px;}"
    "CheckBox:checked + Label {padding:15px;}"
    ":scope:has(> CheckBox:checked) {padding:18px;}"
    "RadioButton:checked {border-radius:20px;}"
    "Switch:checked {padding:16px;}"
    "Button:not(:enabled) {margin:9px;}")});
  CHECK(button.style().padding.left==7);
  CHECK(following.style().padding.left!=98);
  root.setEnabled(false); // disabled inheritance crosses the component boundary.
  CHECK(button.style().padding.left==12);
  CHECK(button.style().radius!=11);
  CHECK(group.style().padding.left!=97);
  REQUIRE(button.style().margin);CHECK(button.style().margin->left==9);
  button.setEnabled(false);CHECK(button.style().radius==11);
  root.setEnabled(true);CHECK(button.style().padding.left==12);
  button.setEnabled(true);CHECK(button.style().padding.left==7);
  context.resize({400,400});context.layout();CHECK(!context.needsLayout());
  toggle.setChecked(true);
  CHECK(context.needsLayout());
  CHECK(following.style().padding.left==15);
  CHECK(group.style().padding.left==18);
  context.layout();toggle.setChecked(false);
  CHECK(context.needsLayout());
  CHECK(following.style().padding.left!=15);
  CHECK(group.style().padding.left!=18);
  radioA.setChecked(true);CHECK(radioA.style().radius==20);
  radioB.setChecked(true);CHECK(!radioA.checked());CHECK(radioA.style().radius!=20);
  CHECK(radioB.style().radius==20);
  sw.setChecked(true);CHECK(sw.style().padding.left==16);
  sw.setChecked(false);CHECK(sw.style().padding.left!=16);
  // A standalone checked selector must dirty geometry even without a
  // relational or attribute selector in any stylesheet.
  group.clearStyleScope();
  context.setStyleSheet("CheckBox:checked {padding:27px;}");
  context.layout();CHECK(!context.needsLayout());
  toggle.setChecked(true);CHECK(context.needsLayout());
  CHECK(toggle.style().padding.left==27);
}

TEST_CASE("Open and modal selectors track retained disclosures, dropdowns and overlays") {
  using namespace ladybyte;
  ui::Context context;
  auto& root=context.createElement<ui::Panel>();
  auto& combo=root.createElement<ui::ComboBox>(std::vector<std::string>{"One","Two"});
  auto& label=root.createElement<ui::Label>("Next");
  auto& select=root.createElement<ui::Select>(std::vector<std::string>{"One","Two"});
  auto& details=root.createElement<ui::Details>();
  details.createElement<ui::Summary>("Show");
  auto& popup=details.createElement<ui::Popup>();
  popup.createElement<ui::Label>("Popup");
  auto& dialog=root.createElement<ui::Dialog>();
  dialog.createElement<ui::Label>("Dialog");
  auto& portal=root.createElement<ui::Portal>();
  root.setStyleScope({ui::declarative::inlineStyleSource(
    "ComboBox:open {border-radius:11px;} ComboBox:open + Label {padding:19px;}"
    "Select:open {border-radius:13px;} Details:open {padding:7px;}"
    "Popup:popover-open {padding:12px;} Popup:open {padding:99px;}"
    "Dialog:open {padding:17px;} Dialog[open] {border-radius:21px;}"
    "Dialog:modal {border-radius:23px;} Portal:popover-open {padding:99px;}")});
  context.resize({450,650});context.layout();
  CHECK(combo.style().radius!=11);CHECK(select.style().radius!=13);
  CHECK(details.style().padding.left!=7);CHECK(popup.style().padding.left!=12);
  CHECK(dialog.style().padding.left!=17);CHECK(portal.style().padding.left!=99);
  REQUIRE(combo.requestFocus());
  REQUIRE(context.dispatchEvent(ui::Input{ui::Action::KeyDown,{},32}));
  REQUIRE(combo.isOpen());CHECK(context.needsLayout());
  CHECK(combo.style().radius==11);CHECK(label.style().padding.left==19);
  context.layout();context.dispatchEvent(ui::Input{ui::Action::KeyDown,{},27});
  CHECK(!combo.isOpen());CHECK(combo.style().radius!=11);CHECK(label.style().padding.left!=19);
  REQUIRE(select.requestFocus());
  context.dispatchEvent(ui::Input{ui::Action::KeyDown,{},32});
  REQUIRE(select.isOpen());CHECK(select.style().radius==13);
  context.dispatchEvent(ui::Input{ui::Action::KeyDown,{},27});
  CHECK(!select.isOpen());CHECK(select.style().radius!=13);
  details.setOpen(true);CHECK(details.style().padding.left==7);
  popup.setOpen(true);CHECK(popup.style().padding.left==12);
  CHECK(popup.style().padding.left!=99);
  details.setOpen(false);CHECK(!popup.isOpen());CHECK(popup.style().padding.left!=12);
  dialog.setOpen(true);CHECK(dialog.style().padding.left==17);
  CHECK(dialog.style().radius==21);dialog.setModal(true);CHECK(dialog.style().radius==23);
  dialog.setOpen(false);CHECK(dialog.style().padding.left!=17);CHECK(dialog.style().radius!=23);
  using ui::detail::parseSelector;
  CHECK(parseSelector(":has(> ComboBox:open)").hasControlStatePseudo());
  CHECK(parseSelector("Dialog:modal").matchingRank(ui::Type::Dialog,"",{},false,{.modal=true})==ui::detail::Specificity({0,1,1}));
  CHECK_THROWS(parseSelector(":open(1)"));
}

TEST_CASE("Editor pseudo-classes follow editable state, requiredness and placeholder visibility") {
  using namespace ladybyte;
  ui::Context context;
  auto& root=context.createElement<ui::Panel>();
  auto& group=root.createElement<ui::Panel>();
  auto& input=group.createElement<ui::TextInput>();
  auto& area=group.createElement<ui::TextArea>();
  auto& spin=group.createElement<ui::SpinBox>();
  auto& label=group.createElement<ui::Label>("Static");
  group.setStyleScope({ui::declarative::inlineStyleSource(
    "TextInput:required {padding:7px;}"
    "TextInput:optional {padding:9px;}"
    "TextInput:read-write {border-radius:11px;}"
    "TextInput:read-only {border-radius:13px;}"
    "TextInput[readonly] {margin:19px;}"
    "TextInput[required] {font-size:21px;}"
    "TextInput:placeholder-shown + TextArea {padding:23px;}"
    "Panel:has(> TextInput:required) {padding:17px;}"
    "SpinBox:read-write {padding:15px;}"
    "Label:read-only {padding:27px;} Label:optional {padding:99px;}"
    "TextArea:optional {border-radius:29px;}")});
  CHECK(input.style().padding.left==9);
  CHECK(input.style().radius==11);
  CHECK(spin.style().padding.left==15);
  CHECK(label.style().padding.left==27);
  CHECK(area.style().radius==29);
  input.setPlaceholder("Username");
  CHECK(area.style().padding.left==23);
  context.resize({400,400});context.layout();CHECK(!context.needsLayout());
  input.setRequired(true);CHECK(context.needsLayout());
  CHECK(input.style().padding.left==7);
  CHECK(group.style().padding.left==17);
  input.setValue("Alice");CHECK(area.style().padding.left!=23);
  input.setReadOnly(true);CHECK(input.style().radius==13);
  REQUIRE(input.style().margin);CHECK(input.style().margin->left==19);
  input.setReadOnly(false);CHECK(input.style().radius==11);
  root.setEnabled(false);CHECK(input.style().radius==13);
  CHECK(input.style().padding.left==7);CHECK(spin.style().padding.left!=15);
  CHECK((!input.style().margin||input.style().margin->left!=19));
  root.setEnabled(true);CHECK(input.style().radius==11);
  input.setValue("");CHECK(area.style().padding.left==23);
  input.setPlaceholder("");CHECK(area.style().padding.left!=23);
  input.setRequired(false);CHECK(input.style().padding.left==9);
  CHECK(group.style().padding.left!=17);
  using ui::detail::parseSelector;
  CHECK(parseSelector(":has(> TextInput:required)").hasControlStatePseudo());
  CHECK(parseSelector("TextInput:read-write").matchingRank(ui::Type::TextInput,"",{},false)==ui::detail::Specificity({0,1,1}));
  CHECK_THROWS(parseSelector(":required(1)"));
  CHECK(parseSelector(":read-only").matchesInline(core::InlineTag::Span,"",{}));
  CHECK_FALSE(parseSelector(":read-write").matchesInline(core::InlineTag::Span,"",{}));
}

TEST_CASE("Editor validity selectors use committed constraints without render callbacks") {
  using namespace ladybyte;
  ui::Context context;
  auto& root=context.createElement<ui::Panel>();
  auto& input=root.createElement<ui::TextInput>();
  auto& neighbor=root.createElement<ui::Label>("Validity");
  auto& area=root.createElement<ui::TextArea>();
  root.setStyleScope({ui::declarative::inlineStyleSource(
    "TextInput:valid {padding:7px;} TextInput:invalid {padding:9px;}"
    "TextInput:invalid + Label {padding:17px;} Panel:has(> TextInput:invalid) {padding:19px;}"
    "TextArea:valid {border-radius:11px;} TextArea:invalid {border-radius:13px;}"
    "Label:valid, Label:invalid {border-radius:99px;}")});
  CHECK(input.style().padding.left==7);
  input.setRequired(true);
  CHECK(input.style().padding.left==9);
  CHECK(neighbor.style().padding.left==17);
  CHECK(root.style().padding.left==19);
  input.setInputKind(ui::InputKind::Email);
  input.setValue("invalid-email");
  CHECK(input.style().padding.left==9);
  input.setValue("learner@example.org");
  CHECK(input.style().padding.left==7);
  CHECK(neighbor.style().padding.left!=17);
  input.setMaxLength(3);
  CHECK(input.style().padding.left==9);
  CHECK_FALSE(input.checkValidity());
  input.setMaxLength(0);
  CHECK(input.style().padding.left==7);
  int calls=0;
  bool allowed=false;
  input.setValidator([&](std::string_view){++calls;return allowed;});
  CHECK(calls==0);
  CHECK(input.style().padding.left!=9);
  CHECK(input.style().padding.left!=7);
  context.resize({400,400});context.layout();
  CHECK(calls==0);
  CHECK_FALSE(input.checkValidity());
  CHECK(calls==1);
  CHECK(context.needsLayout());
  CHECK(input.style().padding.left==9);
  CHECK(root.style().padding.left==19);
  CHECK(calls==1);
  allowed=true;
  CHECK(input.checkValidity());
  CHECK(input.style().padding.left==7);
  CHECK(calls==2);
  input.setValue("updated@example.org");
  CHECK(input.style().padding.left!=7);
  CHECK(calls==2);
  input.setValidator({});
  CHECK(input.style().padding.left==7);
  input.setReadOnly(true);
  CHECK(input.style().padding.left!=7);
  input.setReadOnly(false);
  root.setEnabled(false);
  CHECK(input.style().padding.left!=7);
  CHECK(input.style().padding.left!=9);
  root.setEnabled(true);
  CHECK(input.style().padding.left==7);
  area.setRequired(true);
  CHECK(area.style().radius==13);
  area.setValue("é");
  area.setMaxLength(1);
  CHECK(area.style().radius==11);
  area.setValue("é🙂");
  CHECK(area.style().radius==13);
  CHECK(neighbor.style().radius!=99);
  // Accepted edits reuse the existing predicate result. Rejected edits
  // preserve the committed snapshot; undo requires explicit reevaluation.
  input.setInputKind(ui::InputKind::Text);
  input.setValue("A");
  int filterCalls=0;
  input.setValidator([&](std::string_view value){++filterCalls;return !value.contains('!');});
  ui::Input typed(ui::Action::Text);typed.text="B";
  input.select(1,1);
  CHECK(input.onEvent(typed));
  CHECK(input.value()=="AB");
  CHECK(input.style().padding.left==7);
  CHECK(filterCalls==1);
  typed.text="!";
  CHECK(input.onEvent(typed));
  CHECK(input.value()=="AB");
  CHECK(input.style().padding.left==7);
  CHECK(filterCalls==2);
  CHECK(input.onEvent(ui::Input(ui::Action::KeyDown,{},'z',false,{.ctrl=true})));
  CHECK(input.value()=="A");
  CHECK(input.validationState()==ui::ValidationState::Unknown);
  CHECK(input.checkValidity());
  CHECK(filterCalls==3);
  // A reentrant explicit validation may change the committed value, but
  // its result must never mark the new value as validated.
  input.setValidator([&](std::string_view){input.setValue("new@example.org");return true;});
  CHECK(input.checkValidity());
  CHECK(input.validationState()==ui::ValidationState::Unknown);
  CHECK(ui::detail::parseSelector(":has(> TextInput:invalid)").hasControlStatePseudo());
  CHECK(ui::detail::parseSelector("TextInput:valid").matchingRank(ui::Type::TextInput,"",{},false,
    {.validation=ui::ValidationState::Valid})==ui::detail::Specificity({0,1,1}));
}

TEST_CASE("Form and fieldset validity aggregate retained eligible editors") {
  using namespace ladybyte;
  ui::Context context;
  auto& root=context.createElement<ui::Panel>();
  auto& form=root.createElement<ui::Form>();
  auto& fieldset=form.createElement<ui::Fieldset>();
  auto& input=fieldset.createElement<ui::TextInput>();
  auto& area=form.createElement<ui::TextArea>();
  auto& outside=root.createElement<ui::Panel>();
  root.setStyleScope({ui::declarative::inlineStyleSource(
    "Form:valid {padding:7px;} Form:invalid {padding:9px;}"
    "Fieldset:valid {border-radius:11px;} Fieldset:invalid {border-radius:13px;}"
    "Panel:has(> Form:invalid) {padding:17px;}")});
  CHECK(form.style().padding.left==7);
  CHECK(fieldset.style().radius==11);
  input.setRequired(true);
  CHECK(form.style().padding.left==9);
  CHECK(fieldset.style().radius==13);
  CHECK(root.style().padding.left==17);
  input.setReadOnly(true);
  CHECK(form.style().padding.left==7);
  CHECK(fieldset.style().radius==11);
  input.setReadOnly(false);
  fieldset.setEnabled(false);
  CHECK(form.style().padding.left==7);
  fieldset.setEnabled(true);
  CHECK(form.style().padding.left==9);
  area.setValidator([](std::string_view){return true;});
  CHECK(form.style().padding.left==9); // Known invalid beats unknown.
  auto child=fieldset.remove(input);
  CHECK(fieldset.style().radius==11);
  CHECK(form.style().padding.left!=7);
  CHECK(form.style().padding.left!=9);
  outside.add(std::move(child));
  CHECK(area.checkValidity());
  CHECK(form.style().padding.left==7);
  fieldset.add(outside.remove(input));
  CHECK(form.style().padding.left==9);
}

TEST_CASE("User validity follows committed interaction and form attempts, not silent assignment") {
  using namespace ladybyte;
  ui::Context context;
  auto& root=context.createElement<ui::Panel>();
  auto& form=root.createElement<ui::Form>();
  auto& input=form.createElement<ui::TextInput>();
  auto& area=form.createElement<ui::TextArea>();
  auto& other=form.createElement<ui::TextInput>();
  auto& label=root.createElement<ui::Label>("State");
  root.setStyleScope({ui::declarative::inlineStyleSource(
    "TextInput:user-valid {padding:7px;} TextInput:user-invalid {padding:9px;}"
    "TextArea:user-invalid {border-radius:13px;} Panel:has(TextInput:user-invalid) {padding:19px;}"
    "Form:user-valid, Form:user-invalid, Label:user-valid {border-radius:99px;}")});
  input.setRequired(true);area.setRequired(true);
  other.setReadOnly(true);other.setRequired(true);
  CHECK(input.style().padding.left!=9);
  CHECK(area.style().radius!=13);
  CHECK_FALSE(input.checkValidity());
  CHECK_FALSE(input.validationInteracted());
  CHECK(!form.submit());
  CHECK(input.style().padding.left==9);
  CHECK(area.style().radius==13); // Also marked after the first invalid field.
  CHECK(!other.validationInteracted()); // Read-only candidate excluded.
  CHECK(root.style().padding.left==19);
  CHECK(form.style().radius!=99);
  CHECK(label.style().radius!=99);
  input.setValue("programmatic");
  CHECK(input.style().padding.left==7); // A touched field remains touched.
  form.reset();
  CHECK(input.style().padding.left!=7);
  CHECK(area.style().radius!=13);
  CHECK(input.value()=="programmatic"); // Reset event preserves application-owned values.
  input.select(0,input.value().size());
  ui::Input typed(ui::Action::Text);typed.text="learner";
  CHECK(input.onEvent(typed));
  CHECK(input.style().padding.left==7);
  input.setReadOnly(true);
  CHECK(input.style().padding.left!=7);
  input.setReadOnly(false);
  root.setEnabled(false);
  CHECK(input.style().padding.left!=7);
  root.setEnabled(true);
  CHECK(input.style().padding.left==7);
  input.setValidationInteracted(false);
  CHECK(input.style().padding.left!=7);
  input.setValue("");
  CHECK(!input.validationInteracted());
  CHECK(input.onEvent(ui::Input(ui::Action::KeyDown,{},13)));
  CHECK(input.style().padding.left==9);
  CHECK(ui::detail::parseSelector(":has(TextInput:user-invalid)").hasControlStatePseudo());
  CHECK(ui::detail::parseSelector("TextInput:user-valid").matchingRank(ui::Type::TextInput,"",{},false,
    {.validation=ui::ValidationState::Valid,.validationInteracted=true})==ui::detail::Specificity({0,1,1}));
}

TEST_CASE("Range selectors track live numeric drafts without committing values") {
  using namespace ladybyte;
  ui::Context context;
  auto& root=context.createElement<ui::Panel>();
  auto& spin=root.createElement<ui::SpinBox>();
  auto& label=root.createElement<ui::Label>("Range");
  auto& slider=root.createElement<ui::Slider>();
  auto& progress=root.createElement<ui::ProgressBar>();
  auto& meter=root.createElement<ui::Meter>();
  spin.setRange(-10,10,.5);
  spin.setValue(2.5);
  root.setStyleScope({ui::declarative::inlineStyleSource(
    "SpinBox:in-range {padding:7px;} SpinBox:out-of-range {padding:9px;}"
    "SpinBox:out-of-range + Label {padding:17px;} Panel:has(> SpinBox:out-of-range) {padding:19px;}"
    "Slider:in-range {border-radius:11px;} Slider:out-of-range {border-radius:13px;}"
    "ProgressBar:in-range, Meter:in-range, Label:in-range {border-radius:99px;}")});
  CHECK(spin.style().padding.left==7);
  CHECK(slider.style().radius==11);
  CHECK(progress.style().radius!=99);
  CHECK(meter.style().radius!=99);
  CHECK(label.style().radius!=99);
  int changes=0;
  auto sub=spin.events.subscribe<ui::ValueChanged>([&](const auto&){++changes;});
  auto type=[&](std::string_view text) {
    for(char ch:text)CHECK(spin.onEvent(ui::Input(ui::Action::KeyDown,{},static_cast<unsigned char>(ch))));
  };
  type("-");
  CHECK(spin.style().padding.left!=7);
  CHECK(spin.style().padding.left!=9);
  type("1");
  CHECK(spin.style().padding.left==7);
  type("9");
  CHECK(spin.style().padding.left==9);
  CHECK(label.style().padding.left==17);
  CHECK(root.style().padding.left==19);
  CHECK(spin.value()==2.5);
  CHECK(changes==0);
  context.resize({400,400});context.layout();
  spin.setRange(-20,20,.5); // Same committed value; different draft bounds.
  CHECK(context.needsLayout());
  CHECK(spin.style().padding.left==7);
  spin.setRange(-10,10,.5);
  CHECK(spin.style().padding.left==9);
  type("\r");
  CHECK(spin.value()==-10);
  CHECK(changes==1);
  CHECK(spin.style().padding.left==7);
  CHECK(label.style().padding.left!=17);
  type("99");
  CHECK(spin.style().padding.left==9);
  type("\033");
  CHECK(spin.style().padding.left==7);
  CHECK(spin.value()==-10);
  type("99");
  spin.setValue(1.25);
  CHECK(spin.style().padding.left==7);
  CHECK(changes==1);
  type("99");
  root.setEnabled(false);
  CHECK(spin.style().padding.left!=9);
  CHECK(slider.style().radius!=11);
  root.setEnabled(true);
  spin.onEvent(ui::Input(ui::Action::Blur));
  CHECK(spin.style().padding.left==7);
  CHECK(ui::detail::parseSelector(":has(SpinBox:out-of-range)").hasControlStatePseudo());
  CHECK(ui::detail::parseSelector("SpinBox:out-of-range").matchingRank(ui::Type::SpinBox,"",{},false,
    {.rangeConstraint=ui::RangeConstraintState::OutOfRange})==ui::detail::Specificity({0,1,1}));
}

TEST_CASE("Direction selectors follow semantic direction rather than CSS layout") {
  using namespace ladybyte;
  using ui::Direction;
  using ui::detail::firstStrongDirection;
  CHECK(firstStrongDirection(" 123 — ")==std::nullopt);
  CHECK(firstStrongDirection("123 فارسی English")==Direction::RightToLeft);
  CHECK(firstStrongDirection("English שלום")==Direction::LeftToRight);
  CHECK(firstStrongDirection("42 𐤀")==Direction::RightToLeft); // Phoenician
  CHECK(firstStrongDirection("🚀 日本語")==Direction::LeftToRight);
  CHECK(firstStrongDirection("٠١٢٣") == std::nullopt);
  ui::Context context;
  auto& root=context.createElement<ui::Panel>();
  auto& group=root.createElement<ui::Panel>();
  auto& label=group.createElement<ui::Label>("فارسی");
  auto& input=group.createElement<ui::TextInput>();
  auto& neighbor=group.createElement<ui::Button>("Save");
  group.setStyleScope({ui::declarative::inlineStyleSource(
    "Label:dir(rtl) {padding:7px; direction:ltr;}"
    "TextInput:dir(rtl) {padding:11px;}"
    "TextInput[dir=rtl] {border-radius:19px;}"
    "Panel:has(> TextInput:dir(rtl)) {padding:23px;}"
    "TextInput:dir(rtl) + Button {padding:13px;}")});
  CHECK(label.style().padding.left==7);
  CHECK(label.style().direction==Direction::LeftToRight);
  input.setValue(" 123 שלום");CHECK(input.style().padding.left==11);
  CHECK(input.style().radius!=19);
  CHECK(neighbor.style().padding.left==13);
  CHECK(group.style().padding.left==23);
  context.resize({400,400});context.layout();CHECK(!context.needsLayout());
  input.setValue("English");CHECK(context.needsLayout());CHECK(input.style().padding.left!=11);
  CHECK(group.style().padding.left!=23);
  context.setDirection(Direction::RightToLeft);
  CHECK(input.style().padding.left!=11);
  input.setValue("123");CHECK(input.style().padding.left==11);
  root.setDirection(Direction::LeftToRight);CHECK(label.style().padding.left!=7);
  CHECK(input.style().padding.left!=11);
  input.setDirection(Direction::RightToLeft);CHECK(input.style().radius==19);
  root.setDirection(std::nullopt);input.setDirection(std::nullopt);
  context.setDirection(Direction::LeftToRight);input.setValue("שלום");
  CHECK(input.style().padding.left==11);
  input.setPassword(true);CHECK(input.style().padding.left!=11);
  input.setPassword(false);CHECK(input.style().padding.left==11);
  using ui::detail::parseSelector;
  CHECK_THROWS(parseSelector(":dir()"));
  CHECK_THROWS(parseSelector(":dir(\"rtl\")"));
  CHECK_THROWS(parseSelector(":dir(rtl,ltr)"));
  CHECK(parseSelector(":has(> Label:dir(RTL))").hasDirectionTests());
  CHECK(parseSelector(":dir(future)").requiresTree());
  auto& paragraph=group.createElement<ui::P>();
  paragraph.setRichText(core::RichText::join(
    core::RichText::mark(core::InlineTag::Bdi,core::RichText::text("שלום")),
    core::RichText::mark(core::InlineTag::Span,core::RichText::text("English"))));
  context.setStyleSheet("P:dir(ltr) {padding:17px;} P:dir(future) {padding:99px;}"
                        "bdi:dir(rtl) {color:#123456;} span:dir(ltr) {color:#654321;}");
  CHECK(paragraph.style().padding.left==17);
  context.layout();graphics::DisplayList list;graphics::Canvas canvas(list);context.paint(canvas);
  bool rtl=false,ltr=false;
  for(const auto& command:list.commands())if(auto glyph=std::get_if<graphics::DrawGlyphRun>(&command)) {
    rtl|=glyph->run.foreground==core::InlineColor{0x12,0x34,0x56,255};
    ltr|=glyph->run.foreground==core::InlineColor{0x65,0x43,0x21,255};
  }
  CHECK(rtl);CHECK(ltr);

}
TEST_CASE("Language selectors follow authored language and retained document inheritance") {
  using namespace ladybyte;
  ui::Context context;
  auto& root=context.createElement<ui::Panel>();
  auto& group=root.createElement<ui::Panel>();
  auto& button=group.createElement<ui::Button>("Save");
  group.setStyleScope({ui::declarative::inlineStyleSource(
    R"(Button:lang(de-DE, "fr-*") {padding:7px;}
       Button:lang("*-Latn") {border-radius:11px;}
       Button[lang="DE-de"] {margin:9px;}
       Button:lang("") {padding:17px;}
       :scope:has(> Button:lang(ar)) {padding:19px;})")});
  context.setLanguage("de-Latn-DE");
  CHECK(button.style().padding.left==7);
  CHECK(button.style().radius==11);
  CHECK((!button.style().margin||button.style().margin->left!=9));
  context.resize({400,400});context.layout();CHECK(!context.needsLayout());
  button.setLanguage("de-DE");
  CHECK(context.needsLayout());
  REQUIRE(button.style().margin);CHECK(button.style().margin->left==9);
  button.setLanguage("");CHECK(button.style().padding.left==17);
  button.setLanguage(std::nullopt);CHECK(button.style().padding.left==7);
  root.setLanguage("ar-EG");CHECK(group.style().padding.left==19);
  root.setLanguage(std::nullopt);CHECK(group.style().padding.left!=19);
  context.setLanguage("fr-CA");CHECK(button.style().padding.left==7);
  context.setLanguage("ja-JP");CHECK(button.style().padding.left!=7);
  context.setLanguage("de-x-DE");CHECK(button.style().padding.left!=7);
  context.setLanguage("DE-latn-de");CHECK(button.style().padding.left==7);
  context.setLanguage("");CHECK(button.style().padding.left==17);
  using ui::detail::parseSelector;
  CHECK_THROWS(parseSelector(":lang()"));
  CHECK_THROWS(parseSelector(":lang(en,)"));
  CHECK_THROWS(parseSelector(":lang(*)")); // wildcard ranges must be quoted
  CHECK(parseSelector(":lang(en):lang(en-US)").requiresTree());
  // Language metadata on rich runs is independent of the paragraph's language.
  auto& paragraph=group.createElement<ui::P>();
  paragraph.setLanguage("fr-CA");
  paragraph.setRichText(core::RichText::join(
    core::RichText::mark(core::InlineTag::Span,core::RichText::text("Bonjour")),
    core::RichText::mark(core::InlineTag::Span,core::RichText::text("مرحبا"),{{"lang","ar"}})));
  context.setStyleSheet("span:lang(fr) {color:#123456;} span:lang(ar) {color:#654321;}");
  context.layout();graphics::DisplayList list;graphics::Canvas canvas(list);context.paint(canvas);
  bool french=false,arabic=false;
  for(const auto& command:list.commands())if(auto glyph=std::get_if<graphics::DrawGlyphRun>(&command)) {
    french|=glyph->run.foreground==core::InlineColor{0x12,0x34,0x56,255};
    arabic|=glyph->run.foreground==core::InlineColor{0x65,0x43,0x21,255};
  }
  CHECK(french);CHECK(arabic);

}

TEST_CASE("Color scheme accepts Linguora startup CSS and inherits without overriding author colors") {
  using namespace ladybyte;
  ui::Context context;
  auto& root=context.createElement<ui::Panel>();
  auto& child=root.createElement<ui::Button>("Save");
  auto& nested=root.createElement<ui::Panel>();nested.setClasses({"light"});
  auto& leaf=nested.createElement<ui::Button>("Nested");
  context.setStyleSheet(":root { color-scheme: light dark; } .light { color-scheme: only light; }"
    "Button {color:#123456;}");
  REQUIRE(root.style().colorScheme);CHECK(root.style().colorScheme->light);CHECK(root.style().colorScheme->dark);
  CHECK(child.style().colorScheme==root.style().colorScheme);
  REQUIRE(leaf.style().colorScheme);CHECK(leaf.style().colorScheme->forcedDark()==false);
  CHECK(leaf.style().colorScheme->only);
  CHECK(child.style().foreground==graphics::Color{0x12,0x34,0x56});
  child.setCss("color-scheme: dark;");
  REQUIRE(child.style().colorScheme);CHECK(child.style().colorScheme->forcedDark()==true);
  child.setCss("color-scheme: normal;");REQUIRE(child.style().colorScheme);
  CHECK(!child.style().colorScheme->usedDark(true));
  child.setCss("color-scheme: inherit;");CHECK(child.style().colorScheme==root.style().colorScheme);
  child.setCss("color-scheme: initial;");REQUIRE(child.style().colorScheme);
  CHECK(!child.style().colorScheme->usedDark(true));
  child.setCss("--scheme: dark; color-scheme:var(--scheme);");
  CHECK(child.style().colorScheme->forcedDark()==true);
  context.setTheme(ui::MaterialTheme("system"));
  CHECK(child.style().background==ui::materialTokens("dark").primary);
  CHECK(child.style().foreground==graphics::Color{0x12,0x34,0x56});
  CHECK(leaf.style().background==ui::materialTokens("light").primary);
  for(auto invalid: {"normal dark","only","light only only","light, dark","123","dark inherit"}) {
    CHECK_THROWS_AS(child.setCss(std::string("color-scheme:")+invalid),std::invalid_argument);
    CHECK(child.style().colorScheme->forcedDark()==true);
  }
  ui::Element detached;detached.setCss("color-scheme: dark light;");
  REQUIRE(detached.style().colorScheme);
  CHECK(detached.style().colorScheme->firstDark);
  CHECK(detached.style().colorScheme->usedDark(true)==true);
  CHECK(detached.style().colorScheme->usedDark(false)==false);
}

TEST_CASE("CSS pointer selectors designate noninteractive authored boxes without changing input routing") {
  ui::Context c;
  c.setStyleSheet("ProgressBar:hover {border-radius:11px} ProgressBar:active {border-radius:21px} "
                  "Panel:has(> ProgressBar:hover) {border-radius:31px} "
                  "ProgressBar:hover + Button {padding:17px} Panel:active {border-radius:25px} "
                  "Button:active {border-radius:41px}");
  auto panel=std::make_unique<ui::Panel>();
  auto& progress=panel->add(std::make_unique<ui::ProgressBar>());
  auto& button=panel->add(std::make_unique<ui::Button>("Click"));
  auto* root=panel.get();
  c.setRoot(std::move(panel));c.resize({300,300});c.layout();
  auto mid=[](const ui::Element& e){const auto b=e.bounds();return ui::Vec2{b.x+b.width/2,b.y+b.height/2};};
  using enum ui::Action;
  c.dispatchEvent(ui::Input{Move,mid(progress)});
  CHECK(progress.state().cssHovered);CHECK_FALSE(progress.state().hovered);
  CHECK(root->state().cssHovered);CHECK_FALSE(button.state().cssHovered);
  CHECK(progress.style().frame.corners[0].value_or(progress.style().radius)==11);
  CHECK(root->style().frame.corners[0].value_or(root->style().radius)==31);
  CHECK(button.style().padding.left==17);
  CHECK(c.needsLayout());
  c.layout();
  c.dispatchEvent(ui::Input{Down,mid(progress)});
  CHECK(progress.state().cssActive);CHECK_FALSE(progress.state().pressed);
  CHECK(root->state().cssActive);
  CHECK(progress.style().frame.corners[0].value_or(progress.style().radius)==21);
  c.dispatchEvent(ui::Input{Move,mid(button)});
  CHECK(progress.state().cssActive);CHECK_FALSE(progress.state().cssHovered);
  CHECK(button.state().cssHovered);CHECK_FALSE(button.state().cssActive);
  c.dispatchEvent(ui::Input{Up,mid(button)});
  CHECK_FALSE(progress.state().cssActive);CHECK_FALSE(root->state().cssActive);
  c.dispatchEvent(ui::Input{Down,mid(button)});
  CHECK(button.style().frame.corners[0].value_or(button.style().radius)==41);
  c.dispatchEvent(ui::Input{Leave});
  CHECK_FALSE(button.state().cssHovered);CHECK(button.state().cssActive);
  c.dispatchEvent(ui::Input{Cancel});
  CHECK_FALSE(button.state().cssActive);
  ui::Input touch{Down,mid(progress)};touch.touchPointer=true;
  c.dispatchEvent(touch);
  CHECK(progress.state().cssActive);CHECK_FALSE(progress.state().cssHovered);
  touch.action=Up;c.dispatchEvent(touch);
  CHECK_FALSE(progress.state().cssActive);CHECK_FALSE(progress.state().cssHovered);
  c.dispatchEvent(ui::Input{Move,mid(progress)});
  CHECK(progress.state().cssHovered);
  progress.setVisible(false);
  c.layout();CHECK_FALSE(progress.state().cssHovered);
  CHECK_FALSE(progress.state().cssActive);
  auto removed=root->remove(progress);
  CHECK_FALSE(removed->state().cssHovered);
  c.layout();
  c.dispatchEvent(ui::Input{Down,mid(button)});
  CHECK(button.state().cssActive);
  auto& modal=c.openOverlay(ui::OverlayKind::Modal,{120,120,100,100});
  c.layout();
  CHECK_FALSE(button.state().cssActive);
  CHECK_FALSE(root->state().cssHovered);
  c.dispatchEvent(ui::Input{Move,{150,150}});
  CHECK(modal.state().cssHovered);
  CHECK_FALSE(root->state().cssHovered);
  c.dispatchEvent(ui::Input{Down,{150,150}});
  CHECK(modal.state().cssActive);
  CHECK_FALSE(root->state().cssActive);
  c.closeOverlay();
  c.layout();
  CHECK_FALSE(root->state().cssActive);
}

TEST_CASE("Retained safe hyperlinks expose privacy-safe link and exact anchor pointer selectors") {
  using core::RichText;using core::InlineTag;
  auto link=[](std::string_view text,std::string href) {
    return RichText::mark(InlineTag::A,RichText::text(text),{{"href",std::move(href)}});
  };
  auto rich=RichText::join("Plain ",RichText::mark(InlineTag::Span,link("wrapped lesson words","/lesson")),
                          " next ",link("review","#review"));
  ui::Context c;
  c.setStyleSheet("a:any-link {color:#123456} a:link {color:#234567} a:visited {color:#ff0000} "
                  "Panel:has(> P a:any-link) {border-radius:11px} "
                  "P:has(span:hover) {border-radius:13px} P:has(a:active) {border-radius:17px}");
  auto& root=c.createElement<ui::Panel>();
  root.setStyleScope({ui::declarative::inlineStyleSource("a:hover {color:#345678} a:active {color:#456789}")});
  auto& paragraph=root.createElement<ui::P>();
  paragraph.setCss("padding:0px; border-width:0px; width:110px; font-size:16px;");
  paragraph.setRichText(rich);c.resize({200,350});c.layout();
  CHECK(root.style().radius==11);
  auto bounds=paragraph.bounds();
  auto layout=text::TextLayoutEngine{}.layout(rich,paragraph.style().font,bounds.width).aligned(bounds.width);
  auto links=rich.links();REQUIRE(links.size()==2);
  auto fragments=layout.selection(links[0].start,links[0].end);
  REQUIRE(fragments.size()>=2);
  auto point=[&](core::Rect<float> rect){return ui::Vec2{bounds.x+rect.x+rect.width/2,bounds.y+(bounds.height-layout.size.height)/2+rect.y+rect.height/2};};
  auto ink=[&](core::InlineColor color) {
    graphics::DisplayList list;graphics::Canvas canvas(list);c.paint(canvas);
    return std::ranges::any_of(list.commands(),[&](const auto& command) {
      auto* glyph=std::get_if<graphics::DrawGlyphRun>(&command);
      return glyph&&glyph->run.foreground==color;
    });
  };
  CHECK(ink({0x23,0x45,0x67,255}));CHECK_FALSE(ink({255,0,0,255}));
  using enum ui::Action;
  auto p=point(fragments.back());
  c.dispatchEvent(ui::Input{Move,p});
  CHECK(paragraph.style().radius==13);
  CHECK(ink({0x34,0x56,0x78,255}));CHECK(ink({0x23,0x45,0x67,255}));
  c.dispatchEvent(ui::Input{Down,p});
  CHECK(paragraph.style().radius==17);
  CHECK(ink({0x45,0x67,0x89,255}));
  c.dispatchEvent(ui::Input{Move,point(layout.selection(0,5).front())});
  CHECK(paragraph.style().radius==17);
  CHECK_FALSE(ink({0x34,0x56,0x78,255}));
  c.dispatchEvent(ui::Input{Up,p});
  CHECK(paragraph.style().radius!=17);
  c.dispatchEvent(ui::Input{Down,p});
  CHECK(paragraph.style().radius==17);
  paragraph.setRichText(RichText::join("replacement ",link("new link","/new")));
  CHECK(paragraph.style().radius!=17); // old anchor ordinal cannot target replacement
  c.dispatchEvent(ui::Input{Cancel});
  paragraph.setText("Plain");
  CHECK(root.style().radius!=11);
}

TEST_CASE("Inline ranges follow shaped UTF-8 bytes and identify deepest retained nodes") {
  using core::RichText;using core::InlineTag;
  auto quoted=RichText::mark(InlineTag::Q,RichText::mark(InlineTag::Bdi,
    RichText::mark(InlineTag::Em,RichText::text("שלום")),{{"dir","rtl"}}));
  auto ruby=RichText::mark(InlineTag::Ruby,RichText::join("漢",
    RichText::mark(InlineTag::Rt,RichText::text("かん"))));
  auto rich=RichText::join("x",quoted," ",ruby,RichText::mark(InlineTag::Span,RichText::text("y")));
  auto ranges=rich.inlineRanges();
  REQUIRE(ranges.size()==5);
  CHECK(ranges[0]==(RichText::InlineRange{3,7,15})); // quotes + bidi initiator
  CHECK(ranges[1]==(RichText::InlineRange{2,4,18}));
  CHECK(ranges[2]==(RichText::InlineRange{1,1,21}));
  CHECK(ranges[3]==(RichText::InlineRange{4,22,25})); // whole ruby, not Rt
  CHECK(ranges[4]==(RichText::InlineRange{6,25,26})); // Rt still consumes an ordinal
  std::size_t bytes=0;for(auto& run:rich.runs())bytes+=run.text.size();
  CHECK(bytes==26);
  auto adjacent=RichText::join(RichText::mark(InlineTag::Span,RichText::text("a")),
    RichText::mark(InlineTag::Span,RichText::text("b")));
  REQUIRE(adjacent.runs().size()==1); // coalesced paint style must not merge identities
  CHECK(adjacent.inlineRanges()==std::vector<RichText::InlineRange>{{1,0,1},{2,1,2}});
}

TEST_CASE("Native rich inline pointer designation follows wrapped nested and adjacent glyph ranges") {
  using core::RichText;using core::InlineTag;
  auto rich=RichText::join("Plain ",RichText::mark(InlineTag::Span,
    RichText::join(RichText::mark(InlineTag::Strong,RichText::text("wrapped words across a line"))," tail")),
    " gap ",RichText::mark(InlineTag::Code,RichText::text("code")), " ",
    RichText::mark(InlineTag::Bdi,RichText::mark(InlineTag::Em,RichText::text("שלום")),{{"dir","rtl"}}), " ",
    RichText::mark(InlineTag::Ruby,RichText::join("漢",RichText::mark(InlineTag::Rt,RichText::text("かん")))), " ",
    RichText::mark(InlineTag::A,RichText::mark(InlineTag::Strong,RichText::text("link")),{{"href","#link"}}));
  ui::Context c;
  c.setStyleSheet("P:has(span:hover) {border-radius:11px} P:has(strong:hover) {border-radius:13px} "
    "P:has(code:hover) {border-radius:17px} P:has(em:hover) {border-radius:19px} "
    "P:has(ruby:hover) {border-radius:23px} P:has(a strong:hover) {border-radius:25px} "
    "P:has(span:active) {border-radius:29px} strong:hover {color:#123456}");
  auto& stack=c.createElement<ui::Panel>();
  auto& paragraph=stack.createElement<ui::P>();
  paragraph.setCss("padding:0px; border-width:0px; width:120px; font-size:16px;");
  paragraph.setRichText(rich);c.resize({200,450});c.layout();
  auto bounds=paragraph.bounds();
  auto layout=text::TextLayoutEngine{}.layout(rich,paragraph.style().font,bounds.width).aligned(bounds.width);
  auto ranges=rich.inlineRanges();
  auto point=[&](core::Rect<float> rect) {
    return ui::Vec2{bounds.x+rect.x+rect.width/2,bounds.y+(bounds.height-layout.size.height)/2+rect.y+rect.height/2};
  };
  auto fragment=[&](std::size_t ordinal) {
    auto entry=std::ranges::find(ranges,ordinal,&RichText::InlineRange::ordinal);
    REQUIRE(entry!=ranges.end());
    auto boxes=layout.selection(entry->start,entry->end);
    std::erase_if(boxes,[](auto rect){return rect.empty();});
    REQUIRE_FALSE(boxes.empty());return boxes;
  };
  auto strong=fragment(2);REQUIRE(strong.size()>=2);
  using enum ui::Action;
  auto hover=[&](ui::Vec2 p,int radius) {c.dispatchEvent(ui::Input{Move,p});CHECK(paragraph.style().radius==radius);};
  hover(point(strong.back()),13);
  {
    graphics::DisplayList list;graphics::Canvas canvas(list);c.paint(canvas);
    CHECK(std::ranges::any_of(list.commands(),[](const auto& command) {
      auto* glyph=std::get_if<graphics::DrawGlyphRun>(&command);
      return glyph&&glyph->run.foreground==core::InlineColor{0x12,0x34,0x56,255};
    }));
  }
  c.dispatchEvent(ui::Input{Down,point(strong.back())});
  CHECK(paragraph.style().radius==29);
  c.dispatchEvent(ui::Input{Move,point(fragment(3).front())});
  CHECK(paragraph.style().radius==29); // press stays on original inline subtree
  c.dispatchEvent(ui::Input{Up,point(fragment(3).front())});
  CHECK(paragraph.style().radius==17);
  hover(point(fragment(5).front()),19);
  hover(point(fragment(6).front()),23);
  hover(point(fragment(9).front()),25);
  c.dispatchEvent(ui::Input{Move,point(layout.selection(0,5).front())});
  CHECK(paragraph.style().radius!=13);
  hover(point(strong.front()),13);
  c.dispatchEvent(ui::Input{Down,point(strong.front())});
  CHECK(paragraph.style().radius==29);
  paragraph.setText("Plain replacement");
  CHECK(paragraph.style().radius!=29);
  c.dispatchEvent(ui::Input{Cancel});
}

TEST_CASE("Ruby row pointer geometry preserves nested identity across groups and RTL") {
  using core::RichText;using core::InlineTag;
  auto m=[](InlineTag tag,std::string_view text){return RichText::mark(tag,RichText::text(text));};
  auto rich=RichText::join("x ",RichText::mark(InlineTag::Ruby,RichText::join(
    m(InlineTag::Strong,"AB"),m(InlineTag::Rp,"("),
    RichText::mark(InlineTag::Rt,RichText::join(m(InlineTag::Em,"one")," two")),m(InlineTag::Rp,")"),
    m(InlineTag::Span,"שלום"),m(InlineTag::Rt,"shalom")))," tail");
  const auto geometry=rich.inlineGeometry();
  const std::vector<RichText::RubyInlineRange> expected{
    {2,false,{2,0,2}},{2,true,{5,0,3}},{2,true,{4,0,7}},
    {4,false,{7,0,8}},{4,true,{8,0,6}}};
  CHECK(geometry.rubyRows==expected);
  CHECK(geometry.outer==std::vector<RichText::InlineRange>{{1,2,12}});
  const std::vector<RichText::InlineRange> baseRanges{{2,2,4},{7,4,12},{1,2,12}};
  CHECK(rich.inlineBaseRanges()==baseRanges);
  CHECK(rich.plain()=="x ABשלום tail");

  ui::Context c;
  c.setStyleSheet("P:has(Ruby:hover) {border-radius:11px} "
    "P:has(Ruby Strong:hover) {border-radius:13px} P:has(Rt:hover) {border-radius:17px} "
    "P:has(Rt Em:hover) {border-radius:19px} P:has(Ruby Span:hover) {border-radius:23px} "
    "P:has(Ruby Rt:active) {border-radius:29px} Rt Em:hover {color:#116655} Rt Em:active {color:#992233}");
  auto& stack=c.createElement<ui::Panel>();auto& p=stack.createElement<ui::P>();
  p.setCss("padding:0px; border-width:0px; width:100px; font-size:22px;");
  p.setRichText(rich);c.resize({140,420});c.layout();
  const auto bounds=p.bounds();
  const auto layout=text::TextLayoutEngine{}.layout(rich,p.style().font,bounds.width).aligned(bounds.width);
  auto rect=[&](std::size_t obj,bool reading,std::size_t start,std::size_t end){
    auto rects=layout.rubyRowSelection(obj,reading,start,end);
    std::erase_if(rects,[](const auto& r){return r.empty();});
    REQUIRE_FALSE(rects.empty());return rects.front();
  };
  auto base=rect(2,false,0,2),em=rect(2,true,0,3),rest=rect(2,true,4,7);
  auto hebrew=rect(4,false,0,8),reading=rect(4,true,0,6);
  CHECK(em.y+em.height<=base.y);
  CHECK(reading.y+reading.height<=hebrew.y);
  CHECK(layout.rubyRowSelection(0,true,0,1).empty());
  auto point=[&](auto r){return ui::Vec2{bounds.x+r.x+r.width/2,
    bounds.y+(bounds.height-layout.size.height)/2+r.y+r.height/2};};
  using enum ui::Action;
  auto hover=[&](auto r,int radius){c.dispatchEvent(ui::Input{Move,point(r)});CHECK(p.style().radius==radius);};
  hover(base,13);hover(em,19);hover(rest,17);hover(hebrew,23);hover(reading,17);
  hover(em,19);
  auto ink=[&](core::InlineColor color){
    graphics::DisplayList list;graphics::Canvas canvas(list);c.paint(canvas);
    return std::ranges::any_of(list.commands(),[&](const auto& cmd){
      const auto* glyph=std::get_if<graphics::DrawGlyphRun>(&cmd);
      return glyph&&glyph->run.foreground==color;
    });
  };
  CHECK(ink({0x11,0x66,0x55,255}));
  c.dispatchEvent(ui::Input{Down,point(em)});CHECK(p.style().radius==29);
  CHECK(ink({0x99,0x22,0x33,255}));
  c.dispatchEvent(ui::Input{Move,point(hebrew)});CHECK(p.style().radius==29);
  c.dispatchEvent(ui::Input{Up,point(hebrew)});CHECK(p.style().radius==23);
  hover(em,19);c.dispatchEvent(ui::Input{Down,point(em)});
  p.setText("replacement");CHECK(p.style().radius!=29);
  c.dispatchEvent(ui::Input{Cancel});
}

TEST_CASE("Rich inline focus follows keyboard and pointer selection without focusing the text host in CSS") {
  using core::RichText;using core::InlineTag;
  auto link=[](std::string_view text,std::string href) {
    return RichText::mark(InlineTag::A,RichText::text(text),{{"href",std::move(href)}});
  };
  auto rich=RichText::join(RichText::mark(InlineTag::Span,link("first","/first"))," next ",link("second","#second"));
  ui::Context c;
  c.setStyleSheet("A {color:#123456} A:focus {color:#345678} A:focus-visible {color:#456789} "
                  "P:focus {border-radius:11px} P:focus-within {border-radius:13px} "
                  "Panel:has(P span:focus-within) {border-radius:17px} P:has(A:focus-visible) {padding:9px}");
  auto& root=c.createElement<ui::Panel>();
  auto& before=root.createElement<ui::Button>("before");
  auto& paragraph=root.createElement<ui::P>();
  paragraph.setCss("padding:0px; border-width:0px;");
  paragraph.setRichText(rich);
  auto& after=root.createElement<ui::Button>("after");
  c.resize({400,300});c.layout();
  const auto ink=[&](core::InlineColor color) {
    c.layout();graphics::DisplayList list;graphics::Canvas canvas(list);c.paint(canvas);
    return std::ranges::count_if(list.commands(),[&](const auto& command) {
      auto* glyph=std::get_if<graphics::DrawGlyphRun>(&command);
      return glyph&&glyph->run.foreground==color;
    });
  };
  REQUIRE(before.requestFocus());
  REQUIRE(c.focusManager().focusNext());
  CHECK(paragraph.isFocused()); // platform focus owner is still the host
  CHECK(paragraph.style().radius==13);
  CHECK(root.style().radius==17);
  CHECK(ink({0x45,0x67,0x89,255})==1);
  CHECK(ink({0x12,0x34,0x56,255})==1);
  REQUIRE(c.focusManager().focusNext());
  CHECK(paragraph.isFocused());
  CHECK(root.style().radius!=17);
  CHECK(paragraph.style().radius==13);
  CHECK(ink({0x45,0x67,0x89,255})==1);
  REQUIRE(c.focusManager().focusNext());
  CHECK(after.isFocused());
  CHECK(paragraph.style().radius!=13);
  CHECK(ink({0x45,0x67,0x89,255})==0);
  REQUIRE(c.focusManager().focusPrevious());
  CHECK(root.style().radius!=17);
  REQUIRE(c.focusManager().focusPrevious());
  CHECK(root.style().radius==17);
  c.layout();
  auto view=paragraph.bounds();
  auto shaped=text::TextLayoutEngine{}.layout(rich,paragraph.style().font,view.width).aligned(view.width);
  auto spans=rich.links();auto second=shaped.selection(spans[1].start,spans[1].end);
  REQUIRE_FALSE(second.empty());
  const auto box=second.front();
  auto point=ui::Vec2{view.x+box.x+box.width/2,view.y+(view.height-shaped.size.height)/2+box.y+box.height/2};
  c.dispatchEvent(ui::Input{ui::Action::Down,point});
  c.dispatchEvent(ui::Input{ui::Action::Up,point});
  CHECK(paragraph.isFocused());
  CHECK_FALSE(paragraph.focusVisible());
  CHECK(root.style().radius!=17);
  CHECK(ink({0x34,0x56,0x78,255})==1);
  CHECK(ink({0x45,0x67,0x89,255})==0);
  paragraph.setText("Replacement");
  CHECK_FALSE(paragraph.isFocused());
  CHECK(paragraph.style().radius!=13);
}

TEST_CASE("Default submit and indeterminate radio selectors follow retained form and direct groups") {
  using namespace ui;
  Context c;
  c.setStyleSheet("Button:default {padding:17px} RadioButton:indeterminate {padding:19px} "
                  "Panel:has(> RadioButton:indeterminate) {border-radius:23px}");
  auto& root=c.createElement<Panel>();
  auto& form=root.createElement<Form>();
  auto& nested=form.createElement<Panel>();
  auto& first=nested.createElement<Button>("First");
  auto& second=form.createElement<Button>("Second");
  first.setRole(ButtonRole::Submit);second.setRole(ButtonRole::Submit);
  auto& outside=root.createElement<Button>("Outside");outside.setRole(ButtonRole::Submit);
  CHECK(first.style().padding.left==17);CHECK(second.style().padding.left!=17);
  CHECK(outside.style().padding.left!=17);
  first.setEnabled(false);CHECK(first.style().padding.left==17);
  form.moveChild(second,0);CHECK(second.style().padding.left==17);CHECK(first.style().padding.left!=17);
  second.setRole(ButtonRole::Action);CHECK(first.style().padding.left==17);
  auto& group=root.createElement<Panel>();
  auto& a=group.createElement<RadioButton>("A"),&b=group.createElement<RadioButton>("B"),&other=group.createElement<RadioButton>("C");
  a.setGroup("one");b.setGroup("one");other.setGroup("two");
  CHECK(a.style().padding.left==19);CHECK(b.style().padding.left==19);CHECK(other.style().padding.left==19);
  CHECK(group.style().radius==23);
  a.setChecked(true);CHECK(a.style().padding.left!=19);CHECK(b.style().padding.left!=19);CHECK(other.style().padding.left==19);
  a.setEnabled(false);CHECK(b.style().padding.left!=19);
  a.setGroup("two");CHECK(b.style().padding.left==19);CHECK(other.style().padding.left!=19);
  a.setChecked(false);CHECK(other.style().padding.left==19);
  auto& progress=root.createElement<ProgressBar>();progress.setValue(0);
  CHECK(progress.style().padding.left!=19);
}


TEST_CASE("Generated before and after text is scoped and independent of authored labels") {
  using namespace ui::detail;
  auto selector=parseSelector("Label, .hot::before, #id::after");
  CHECK(selector.matchingRank(ui::Type::Label,"id",{"hot"},false)==Specificity({0,0,1}));
  auto before=selector.forPseudo(PseudoElement::Before);
  auto after=selector.forPseudo(PseudoElement::After);
  CHECK(before.matchingRank(ui::Type::Label,"id",{"hot"},false)==Specificity({0,1,1}));
  CHECK(after.matchingRank(ui::Type::Label,"id",{"hot"},false)==Specificity({1,0,1}));
  CHECK_THROWS(parseSelector("Label::before > Label"));
  CHECK_THROWS(parseSelector("Label::before:hover"));
  CHECK_THROWS(parseSelector(":has(Label::before)"));
  ui::Context context;
  auto& root=context.createElement<ui::Panel>();
  auto& empty=root.createElement<ui::Label>("");
  auto& label=root.createElement<ui::Label>("Middle");label.setId("decorated");
  context.resize({460,180});
  context.setStyleSheet("Panel {--prefix: 'Open ';} Label::before {content: var(--prefix);color:#006600;} "
    "Label::after {content:' close';color:#123456;} Label:empty::before {content:'Empty';} "
    "#decorated.hot::after {content:'!';} "
    "Label:empty {border-radius:17px;} Label::before, Label::after {--reserved: 'x';}");
  context.layout();
  CHECK(empty.text().empty());CHECK(empty.style().radius==17);
  CHECK(empty.style().generatedText[0].text=="Empty");
  CHECK(label.style().generatedText[0].text=="Open ");
  CHECK(label.style().generatedText[1].text==" close");
  CHECK(label.text()=="Middle");CHECK((label.style().foreground!=graphics::Color{0,102,0}));
  CHECK(label.style().generatedText[0].color==std::optional(graphics::Color{0,102,0}));
  graphics::DisplayList list;graphics::Canvas canvas(list);context.paint(canvas);
  auto paintedColor=[&](graphics::Color color) {
    return std::ranges::any_of(list.commands(),[&](const auto& command){
      auto* run=std::get_if<graphics::DrawGlyphRun>(&command);
      return run&&run->run.foreground==std::optional(core::InlineColor{color.red,color.green,color.blue,color.alpha});
    });
  };
  CHECK(paintedColor({0,102,0}));CHECK(paintedColor({0x12,0x34,0x56}));
  CHECK(empty.desired().width>0);
  label.setClasses({"hot"});context.layout();
  CHECK(label.style().generatedText[1].text=="!");
  auto original=label.desired().width;
  context.setStyleSheet("Label::before, Label::after {content:none;}");
  context.layout();CHECK(label.style().generatedText[0].text.empty());CHECK(label.style().generatedText[1].text.empty());
  CHECK(label.desired().width<original);CHECK(empty.desired().width==0);
  CHECK_THROWS(context.setStyleSheet("Label::before {content:url('x');}"));
  CHECK_THROWS(context.setStyleSheet("CheckBox::before {content:'pending';}"));
  CHECK_THROWS(context.setStyleSheet("Label::before {content:'x';width:10px;}"));
  CHECK(label.style().generatedText[0].text.empty());
  label.setStyleScope({ui::declarative::inlineStyleSource(":scope::before {content:'Scoped';color:#123456;}")});
  context.layout();CHECK(label.style().generatedText[0].text=="Scoped");
  CHECK(empty.style().generatedText[0].text.empty());
  label.setRichText(core::RichText::text("rich"));
  context.layout();CHECK(label.style().generatedText[0].text=="Scoped");
  label.setText("Middle");context.layout();CHECK(label.style().generatedText[0].text=="Scoped");
  label.clearStyleScope();context.layout();CHECK(label.style().generatedText[0].text.empty());
}

TEST_CASE("Generated stack boxes reserve intrinsic space without becoming authored children") {
  using namespace ui;
  Context context;
  auto& root=context.createElement<Panel>();
  root.setId("generated-panel");root.setOrientation(Orientation::Vertical);
  auto& button=root.createElement<Button>("Real");button.setId("real");
  context.resize({240,180});
  context.setStyleSheet("Panel#generated-panel {gap:4px} "
    "Panel::before {content:'';padding:6px;background-color:#123456} "
    "Panel::after {content:'Footer';padding:3px;background-color:#005500;color:white} "
    "Panel > Button:only-child {border-radius:19px} "
    "Panel.has-before::before {content:'Title'} "
    "Panel.no-generated::before,Panel.no-generated::after {content:none}");
  context.layout();
  CHECK(root.childElements().size()==1);CHECK(root.childElements().front()==&button);
  CHECK(button.style().radius==19);
  CHECK(root.style().generatedText[0].present);
  CHECK(root.style().generatedText[0].text.empty());
  CHECK(root.style().generatedText[0].padding.top==6);
  const auto withEmpty=button.bounds();
  CHECK(withEmpty.y>=16);
  graphics::DisplayList list;graphics::Canvas canvas(list);context.paint(canvas);
  auto boxFor=[&](graphics::Color color)->std::optional<Rect> {
    for(const auto& command:list.commands())
      if(auto* rect=std::get_if<graphics::DrawRect>(&command);rect&&rect->paint.color==color)
        return rect->rect;
    return {};
  };
  auto before=boxFor({0x12,0x34,0x56});auto after=boxFor({0,0x55,0});
  REQUIRE(before);REQUIRE(after);
  CHECK(before->height==12);
  CHECK(withEmpty.y>=before->y+before->height+4);
  CHECK(after->y>=withEmpty.y+withEmpty.height+4);
  root.setClasses({"has-before"});context.layout();
  CHECK(button.bounds().y>withEmpty.y);
  CHECK(root.childElements().size()==1);
  // A decorative box does not give the parent a focusable child or a click
  // handler. User input only activates the actual authored button.
  int clicks=0;auto connection=button.clicked.subscribe<Clicked>([&](const auto&){++clicks;});
  context.dispatchEvent(Input{Action::Down,{5,5}});context.dispatchEvent(Input{Action::Up,{5,5}});
  CHECK(clicks==0);
  root.setClasses({"no-generated"});context.layout();
  CHECK_FALSE(root.style().generatedText[0].present);
  CHECK(button.bounds().y<withEmpty.y);CHECK(button.style().radius==19);
  root.setClasses({});root.setOrientation(Orientation::Horizontal);context.layout();
  const auto ltr=button.bounds();CHECK(ltr.x>=16);
  context.setDirection(Direction::RightToLeft);context.layout();
  list.clear();context.paint(canvas);
  auto rtlBefore=boxFor({0x12,0x34,0x56});auto rtlAfter=boxFor({0,0x55,0});
  REQUIRE(rtlBefore);REQUIRE(rtlAfter);
  CHECK(rtlBefore->x>button.bounds().x);
  CHECK(rtlAfter->x<button.bounds().x);
  CHECK(root.childElements().size()==1);
  CHECK_THROWS(context.setStyleSheet("Label::before {content:'x';padding:4px;}"));
  CHECK_THROWS(context.setStyleSheet(".unknown::before {content:'x';padding:4px;}"));
}

TEST_CASE("Generated boxes do not make a logically empty stack nonempty") {
  using namespace ui;
  Context context;
  auto& stack=context.createElement<Panel>();
  context.resize({200,100});
  context.setStyleSheet("Panel:empty {border-radius:19px} Panel:empty::before {content:'Decorative';padding:4px;}");
  context.layout();
  CHECK(stack.childElements().empty());CHECK(stack.text().empty());
  CHECK(stack.style().radius==19);CHECK(stack.style().generatedText[0].present);
  CHECK(stack.desired().height>8);
}

TEST_CASE("Generated boxes participate in overflow and do not disrupt reordered focus") {
  using namespace ui;
  Context context;
  auto& stack=context.createElement<Panel>();
  auto& a=stack.createElement<Button>("A");
  auto& b=stack.createElement<Button>("B");
  stack.setScrollable(true);
  context.resize({220,100});
  context.setStyleSheet("Panel::before {content:'';padding:40px 0;} "
    "Panel::after {content:'';padding:30px 0;} "
    "Panel.hide::before,Panel.hide::after {content:none;}");
  context.layout();
  CHECK(a.bounds().y>=80);
  const auto initial=a.bounds().y;
  REQUIRE(stack.scrollTo({0,50}));
  context.layout();
  CHECK(stack.scrollOffset().y>0);CHECK(a.bounds().y<initial);
  REQUIRE(a.requestFocus());
  stack.moveChild(a,1);context.layout();
  CHECK((stack.childElements()==std::vector<Element*>{&b,&a}));
  CHECK(a.isFocused());CHECK(a.bounds().y>b.bounds().y);
  stack.setClasses({"hide"});context.layout();
  CHECK_FALSE(stack.style().generatedText[0].present);
  CHECK(a.isFocused());CHECK(stack.childElements().size()==2);
  CHECK(stack.scrollOffset().y==0);
}

TEST_CASE("Generated stack dimensions use independent border-box constraints and uniform rounding") {
  using namespace ui;
  Context context;
  auto& stack=context.createElement<Panel>();
  auto& child=stack.createElement<Label>("Authored");
  context.resize({240,200});
  context.setStyleSheet("Panel {--size:60px;gap:4px} "
    "Panel::before {content:'';width:var(--size);height:20px;padding:6px;border-radius:5px;background-color:#123456} "
    "Panel::after {content:'footer';width:90px;max-width:70px;min-width:40px;height:24px;padding:3px;background-color:#005500} "
    "Panel.invalid {--size:bad} Panel.invalid::before {height:auto}");
  context.layout();
  CHECK(stack.style().generatedText[0].limits.min.width==60);
  CHECK(stack.style().generatedText[0].limits.max.width==60);
  CHECK(stack.style().generatedText[1].limits.min.width==70);
  CHECK(stack.style().generatedText[0].radius==5);
  graphics::DisplayList list;graphics::Canvas canvas(list);context.paint(canvas);
  auto boxFor=[&](graphics::Color color)->std::optional<graphics::DrawRect> {
    for(const auto& command:list.commands())
      if(auto* rect=std::get_if<graphics::DrawRect>(&command);rect&&rect->paint.color==color)
        return *rect;
    return {};
  };
  auto before=boxFor({0x12,0x34,0x56});auto after=boxFor({0,0x55,0});
  REQUIRE(before);REQUIRE(after);
  CHECK(before->rect.width==60);CHECK(before->rect.height==20);CHECK(before->radius==5);
  CHECK(after->rect.width==70);CHECK(after->rect.height==24);
  CHECK(child.bounds().y>=24);
  context.setDirection(Direction::RightToLeft);
  context.layout();list.clear();context.paint(canvas);
  before=boxFor({0x12,0x34,0x56});REQUIRE(before);
  CHECK(before->rect.x==180);CHECK(before->rect.width==60);
  stack.setClasses({"invalid"});context.layout();list.clear();context.paint(canvas);
  before=boxFor({0x12,0x34,0x56});REQUIRE(before);
  CHECK(before->rect.width==240);CHECK(before->rect.height==12);
  CHECK(before->radius==5);
  CHECK(stack.childElements().size()==1);
  CHECK_THROWS(context.setStyleSheet("Panel::before {content:'x';border-radius:2px 6px /;}"));
  CHECK_THROWS(context.setStyleSheet("Label::before {content:'x';width:10px;}"));
}


TEST_CASE("Generated percentage boxes use definite content references and their own corner axes", "[css]") {
  using namespace ui;
  Context c;auto& root=c.createElement<Panel>();auto& child=root.createElement<Label>("Authored");
  root.setCss("padding:10px;gap:4px;--size:50%");
  c.setStyleSheet(R"css(Panel::before {content:"";width:var(--size);height:25%;padding:5%;
    border-radius:50%;background-color:#123456}
    Panel::after {content:"";width:90%;max-width:70%;height:10%;padding-inline-start:5%;background-color:#005500}
  )css");
  c.resize({240,200});c.layout();
  graphics::DisplayList list;graphics::Canvas canvas(list);
  auto verify=[&](float w,float h,bool rtl) {
    list.clear();c.paint(canvas);
    const auto computed=root.style();const auto& spec=computed.generatedText[0];
    CHECK(spec.resolvedPadding({w,h})==(Insets{w*.05f,w*.05f,w*.05f,w*.05f}));
    REQUIRE(spec.cornerShape);
    const auto radii=detail::resolveCornerRadii(*spec.cornerShape,{w*.5f,h*.25f});
    CHECK(radii[0]==(detail::CornerRadius{w*.25f,h*.125f}));
    bool before=false,after=false,paddingClip=false;
    const float start=10+(rtl?w*.5f:0);
    for(const auto& command:list.commands()) {
      if(auto path=std::get_if<graphics::DrawPath>(&command);path&&path->paint.color==graphics::Color{0x12,0x34,0x56}) {
        before=true;REQUIRE(path->path.segments.size()>5);
        CHECK(path->path.segments[1].end.x==start+w*.25f);
        CHECK(path->path.segments[1].end.y==10);
        CHECK(path->path.segments[5].end.x==start+w*.5f);
        CHECK(path->path.segments[5].end.y==10+h*.125f);
      }
      if(auto rect=std::get_if<graphics::DrawRect>(&command);rect&&rect->paint.color==graphics::Color{0,0x55,0}) {
        after=true;CHECK(std::abs(rect->rect.width-w*.7f)<.001f);CHECK(std::abs(rect->rect.height-h*.1f)<.001f);
      }
      if(auto clip=std::get_if<graphics::ClipRect>(&command);clip&&clip->rect.x==start+w*.05f&&clip->rect.y==10+w*.05f) {
        paddingClip=true;CHECK(clip->rect.width==w*.4f);
      }
    }
    CHECK((before&&after&&paddingClip));CHECK(child.bounds().y==10+h*.25f+4);
    CHECK(root.childElements().size()==1);
  };
  verify(220,180,false);
  c.resize({320,260});c.layout();verify(300,240,false);
  c.setDirection(Direction::RightToLeft);c.layout();verify(300,240,true);
}
TEST_CASE("Intrinsic generated percentages stay unresolved until an actual definite axis exists", "[css]") {
  using namespace ui;
  Context c;auto& root=c.createElement<Panel>();auto& panel=root.createElement<Panel>();
  root.setCss("padding:0px");panel.setCss("align-self:start;padding:0px");panel.setId("target");
  c.setStyleSheet("Panel#target::before {content:'';width:50%;height:50%;padding:10%;background-color:red}");
  c.resize({400,300});c.layout();
  CHECK(panel.desired()==(Size{0,0}));
  panel.setCss("align-self:start;padding:0px;width:200px;height:80px");c.layout();
  graphics::DisplayList list;graphics::Canvas canvas(list);c.paint(canvas);
  bool found=false;for(auto& command:list.commands())if(auto r=std::get_if<graphics::DrawRect>(&command);r&&r->paint.color==graphics::Color{255,0,0}) {
    found=true;CHECK(r->rect.width==100);CHECK(r->rect.height==40);
  }
  CHECK(found);
}

TEST_CASE("Generated rich text preserves authored link and Ruby pointer ownership") {
  using core::RichText;using core::InlineTag;
  auto link=RichText::mark(InlineTag::A,RichText::text("learn"),{{"href","/learn"}});
  auto ruby=RichText::mark(InlineTag::Ruby,RichText::join("漢",
    RichText::mark(InlineTag::Rt,RichText::text("かん"))));
  auto rich=RichText::join(link," ",ruby);
  ui::Context c;
  c.setStyleSheet("P::before {content:'🦉 שלום ';color:#116655} "
    "P::after {content:' ✓';color:#123456} P.changed::before {content:'Review: '} "
    "P.hide::before,P.hide::after {content:none} A {color:#806020} Rt {color:#713abc} "
    "P:has(Rt:hover) {border-radius:17px} P:has(A:hover) {border-radius:23px}");
  auto& stack=c.createElement<ui::Panel>();auto& p=stack.createElement<ui::P>();
  p.setCss("padding:0px; border-width:0px; font-size:22px; width:300px;");
  p.setRichText(rich);c.resize({340,220});c.layout();
  std::vector<std::string> activations;
  auto connection=p.events.subscribe<ui::LinkActivated>([&](const auto& event){activations.push_back(event.href);});
  auto point=[&](core::InlineColor ink) {
    c.layout();graphics::DisplayList list;graphics::Canvas canvas(list);c.paint(canvas);
    for(const auto& command:list.commands())if(const auto* glyph=std::get_if<graphics::DrawGlyphRun>(&command);
      glyph&&glyph->run.foreground==ink) {
      auto b=glyph->run.logicalBounds;
      if(b.width>0&&b.height>0)return ui::Vec2{glyph->position.x+b.x+b.width/2,glyph->position.y+b.y+b.height/2};
    }
    FAIL("Expected colored rich text glyph");
    return ui::Vec2{};
  };
  using enum ui::Action;
  auto click=[&](ui::Vec2 at){c.dispatchEvent(ui::Input{Down,at});c.dispatchEvent(ui::Input{Up,at});};
  CHECK(p.text()==rich.plain());CHECK(p.style().generatedText[0].text=="🦉 שלום ");
  click(point({0x11,0x66,0x55,255}));CHECK(activations.empty());
  click(point({0x80,0x60,0x20,255}));CHECK(activations==std::vector<std::string>{"/learn"});
  c.dispatchEvent(ui::Input{Move,point({0x71,0x3a,0xbc,255})});CHECK(p.style().radius==17);
  p.setClasses({"changed"});c.layout();CHECK(p.style().generatedText[0].text=="Review: ");
  click(point({0x80,0x60,0x20,255}));REQUIRE(activations.size()==2);CHECK(activations.back()=="/learn");
  p.setClasses({"hide"});c.layout();CHECK(p.style().generatedText[0].text.empty());
  click(point({0x80,0x60,0x20,255}));REQUIRE(activations.size()==3);
  CHECK(c.dispatchEvent(ui::Input{KeyDown,{},13}));CHECK(c.dispatchEvent(ui::Input{KeyUp,{},13}));
  REQUIRE(activations.size()==4);CHECK(activations.back()=="/learn");
  CHECK(p.text()==rich.plain());
}


TEST_CASE("Generated button captions preserve a single authored focus and activation owner") {
  using namespace ui;
  Context c;
  c.setStyleSheet("Button::before {content:'[ ';color:#116655} Button::after {content:' ✓';color:#123456} "
    "Button.changed::before {content:'Review: '} Button.clear::before,Button.clear::after {content:none} "
    "Button:empty {border-radius:17px} Panel > Button:only-child {padding:7px}");
  auto& stack=c.createElement<Panel>();auto& button=stack.createElement<Button>("Apply");
  c.resize({320,160});c.layout();
  CHECK(button.text()=="Apply");CHECK(button.style().generatedText[0].text=="[ ");
  CHECK(button.style().padding.left==7);CHECK(stack.childElements().size()==1);
  CHECK(button.style().generatedText[0].color==std::optional(graphics::Color{0x11,0x66,0x55}));
  auto point=[&](core::InlineColor ink) {
    c.layout();graphics::DisplayList list;graphics::Canvas canvas(list);c.paint(canvas);
    for(const auto& command:list.commands())if(const auto* glyph=std::get_if<graphics::DrawGlyphRun>(&command);
      glyph&&glyph->run.foreground==ink) {
      auto b=glyph->run.logicalBounds;
      if(b.width>0&&b.height>0)return Vec2{glyph->position.x+b.x+b.width/2,glyph->position.y+b.y+b.height/2};
    }
    FAIL("Expected colored button decoration");return Vec2{};
  };
  int clicks=0;auto conn=button.clicked.subscribe<Clicked>([&](const auto&){++clicks;});
  auto click=[&](Vec2 p){c.dispatchEvent(Input{Action::Down,p});c.dispatchEvent(Input{Action::Up,p});};
  click(point({0x11,0x66,0x55,255}));CHECK(clicks==1);CHECK(button.isFocused());
  click(point({0x12,0x34,0x56,255}));CHECK(clicks==2);
  REQUIRE(button.requestFocus());CHECK(c.dispatchEvent(Input{Action::KeyDown,{},13}));
  CHECK(c.dispatchEvent(Input{Action::KeyUp,{},13}));CHECK(clicks==3);
  auto width=button.desired().width;
  button.setClasses({"changed"});c.layout();CHECK(button.desired().width>width);CHECK(button.text()=="Apply");
  button.setClasses({"clear"});c.layout();CHECK(button.desired().width<width);
  CHECK(button.style().generatedText[0].text.empty());CHECK(button.isFocused());
  button.setClasses({});button.setText("");c.layout();CHECK(button.text().empty());CHECK(button.style().radius==17);
  click(point({0x11,0x66,0x55,255}));CHECK(clicks==4);
  button.setEnabled(false);c.layout();click(point({0x12,0x34,0x56,255}));CHECK(clicks==4);
  CHECK(stack.childElements().size()==1);
}


TEST_CASE("Placeholder pseudo-element colors the hint without changing an editor value or text color") {
  using namespace ui;
  using detail::parseSelector;using detail::PseudoElement;
  auto selector=parseSelector("TextInput, TextInput#hint:placeholder-shown::placeholder");
  CHECK(selector.forPseudo(PseudoElement::Placeholder).matchingRank(Type::TextInput,"hint",{},false,
    {.placeholderShown=true})==detail::Specificity({1,1,2}));
  CHECK_THROWS(parseSelector("TextInput:placeholder"));
  CHECK_THROWS(parseSelector("TextInput::placeholder > Label"));
  CHECK_THROWS(parseSelector("TextInput::placeholder:hover"));
  CHECK_THROWS(parseSelector("Panel:has(TextInput::placeholder)"));
  Context c;
  c.setStyleSheet("Panel {--hint:#116655} TextInput,TextArea {color:#123456;placeholder-color:#778899} "
    "TextInput::placeholder {color:var(--hint)} TextArea::placeholder {color:#806020} "
    "TextInput#hint:placeholder-shown::placeholder {color:#992233} "
    "TextInput#hint.active::placeholder {color:currentColor} "
    "TextInput#hint.invalid::placeholder {color:var(--missing)}");
  auto& stack=c.createElement<Panel>();auto& input=stack.createElement<TextInput>();input.setId("hint");
  auto& area=stack.createElement<TextArea>();auto& label=stack.createElement<Label>("Authored");
  input.setPlaceholder("Username");area.setPlaceholder("Notes");c.resize({360,220});c.layout();
  CHECK(input.style().placeholder==(graphics::Color{0x99,0x22,0x33}));
  CHECK(input.style().foreground==(graphics::Color{0x12,0x34,0x56}));
  CHECK(area.style().placeholder==(graphics::Color{0x80,0x60,0x20}));
  const auto painted=[&](graphics::Color color) {
    c.layout();graphics::DisplayList list;graphics::Canvas canvas(list);c.paint(canvas);
    return std::ranges::any_of(list.commands(),[&](const auto& command) {
      auto* glyph=std::get_if<graphics::DrawGlyphRun>(&command);return glyph&&glyph->color==color;
    });
  };
  CHECK(painted({0x99,0x22,0x33}));CHECK(painted({0x80,0x60,0x20}));
  input.setValue("Alice");CHECK(input.value()=="Alice");
  CHECK(input.style().placeholder==(graphics::Color{0x11,0x66,0x55}));
  CHECK_FALSE(painted({0x11,0x66,0x55}));CHECK_FALSE(painted({0x99,0x22,0x33}));
  CHECK(painted({0x12,0x34,0x56}));
  input.setValue("");input.setClasses({"active"});
  CHECK(input.style().placeholder==input.style().foreground);
  input.setClasses({"invalid"});CHECK(input.style().placeholder==input.style().foreground);
  input.setClasses({});CHECK(input.style().placeholder==(graphics::Color{0x99,0x22,0x33}));
  area.setStyleScope({declarative::inlineStyleSource(":scope::placeholder {--hint:#123987;color:var(--hint)}")});
  CHECK(area.style().placeholder==(graphics::Color{0x12,0x39,0x87}));
  CHECK(input.style().placeholder==(graphics::Color{0x99,0x22,0x33}));
  // A higher-ranked custom-property-only pseudo rule does not overwrite the
  // color; the legacy declaration remains when no pseudo color was specified.
  c.setStyleSheet("TextInput {placeholder-color:#778899} ::placeholder {--hint:green}");
  CHECK(input.style().placeholder==(graphics::Color{0x77,0x88,0x99}));
  CHECK(label.style().generatedText[0].text.empty());
  CHECK_THROWS(c.setStyleSheet("Label::placeholder {color:red}"));
  CHECK_THROWS(c.setStyleSheet("TextInput::placeholder {content:'x'}"));
  CHECK_THROWS(c.setStyleSheet("TextInput::placeholder {font-size:20px}"));
  CHECK(input.style().placeholder==(graphics::Color{0x77,0x88,0x99}));
}


TEST_CASE("List marker pseudo-element colors the actual ordinal without changing list item text or numbering") {
  using namespace ui;
  using detail::parseSelector;using detail::PseudoElement;
  CHECK(parseSelector("Ol > Li::marker").forPseudo(PseudoElement::Marker).arms.size()==1);
  CHECK_THROWS(parseSelector("Li:marker"));
  CHECK_THROWS(parseSelector("Li::marker > Label"));
  CHECK_THROWS(parseSelector("Panel:has(Li::marker)"));
  Context c;
  c.setStyleSheet("Ol {--ink:#116655;list-style-type:decimal;color:#123456} "
    "Li::marker {color:var(--ink)} Li:first-child::marker {color:#992233} "
    "Li.active::marker {color:currentColor} Li.invalid::marker {color:var(--missing)}");
  auto& list=c.createElement<Ol>();auto& a=list.createElement<Li>();auto& b=list.createElement<Li>();
  auto& alpha=a.createElement<Label>("Alpha");b.createElement<Label>("Beta");
  c.resize({320,220});c.layout();
  CHECK(a.style().markerColor==std::optional(graphics::Color{0x99,0x22,0x33}));
  CHECK(b.style().markerColor==std::optional(graphics::Color{0x11,0x66,0x55}));
  CHECK(alpha.style().foreground==(graphics::Color{0x12,0x34,0x56}));
  const auto glyphs=[&](Li& row) {
    graphics::DisplayList paints;graphics::Canvas canvas(paints);row.paint(canvas);
    std::vector<std::pair<graphics::Color,std::uint32_t>> found;
    for(const auto& command:paints.commands())if(const auto* glyph=std::get_if<graphics::DrawGlyphRun>(&command);
      glyph&&!glyph->run.glyphs.empty())found.emplace_back(glyph->color,glyph->run.glyphs.front().id);
    return found;
  };
  auto first=glyphs(a),second=glyphs(b);REQUIRE(first.size()>=2);REQUIRE(second.size()>=2);
  CHECK(first.front().first==(graphics::Color{0x99,0x22,0x33}));
  CHECK(second.front().first==(graphics::Color{0x11,0x66,0x55}));
  CHECK(first.front().second!=second.front().second);
  CHECK(first.back().first==(graphics::Color{0x12,0x34,0x56}));
  list.moveChild(b,0);c.layout();
  CHECK(glyphs(b).front()==first.front());CHECK(glyphs(a).front()==second.front());
  a.setClasses({"active"});c.layout();CHECK(!a.style().markerColor);
  CHECK(glyphs(a).front().first==alpha.style().foreground);
  a.setClasses({"invalid"});c.layout();CHECK(!a.style().markerColor);
  a.setClasses({});c.layout();CHECK(glyphs(a).front()==second.front());
  c.setDirection(Direction::RightToLeft);c.layout();CHECK(glyphs(a).front()==second.front());
  a.setCss("list-style-type:none");c.layout();auto hidden=glyphs(a);REQUIRE(!hidden.empty());
  CHECK(std::ranges::none_of(hidden,[](const auto& glyph){return glyph.first==graphics::Color{0x11,0x66,0x55};}));
  CHECK(alpha.text()=="Alpha");CHECK(a.childElements().size()==1);CHECK(!a.focusable());
  CHECK_THROWS(c.setStyleSheet("Label::marker {color:red}"));
  CHECK_THROWS(c.setStyleSheet("Li::marker {content:'x'}"));
}


TEST_CASE("Modal dialog backdrop paints the viewport without changing blocking and authored dialog surface") {
  using namespace ui;
  using detail::parseSelector;using detail::PseudoElement;
  CHECK(parseSelector("Dialog:modal::backdrop").forPseudo(PseudoElement::Backdrop).arms.size()==1);
  CHECK_THROWS(parseSelector("Dialog:backdrop"));
  CHECK_THROWS(parseSelector("Dialog::backdrop > Label"));
  Context c;
  c.setViewportMetrics({{320,220},{10,20,10,5},1});
  auto& stack=c.createElement<Panel>();auto& behind=stack.createElement<Button>("Behind");
  auto& first=stack.createElement<Dialog>();first.setId("first");first.setModal(true);
  first.createElement<Button>("First");
  auto& second=stack.createElement<Dialog>();second.setId("second");second.setModal(true);
  second.createElement<Button>("Second");
  c.setStyleSheet("Panel {--scrim:red} Dialog {background-color:#edebdd} "
    "Dialog:modal::backdrop {--scrim:#12345680;background-color:var(--scrim)} "
    "Dialog#second:modal::backdrop {background-color:#81010055} "
    "Dialog#first.clear::backdrop {background-color:transparent}");
  const auto lower=graphics::Color{0x12,0x34,0x56,0x80},upper=graphics::Color{0x81,1,0,0x55};
  auto paints=[&] {
    graphics::DisplayList list;graphics::Canvas canvas(list);c.paint(canvas);
    std::vector<graphics::DrawRect> boxes;
    for(const auto& command:list.commands())if(const auto* rect=std::get_if<graphics::DrawRect>(&command);
      rect&&rect->rect.x==0&&rect->rect.y==0&&rect->rect.width==320&&rect->rect.height==220)boxes.push_back(*rect);
    return boxes;
  };
  auto has=[&](graphics::Color ink) {
    auto boxes=paints();return std::ranges::any_of(boxes,[&](const auto& b){return b.paint.color==ink;});
  };
  CHECK_FALSE(has(lower));CHECK_FALSE(has(upper));
  first.setOpen(true);CHECK(has(lower));CHECK_FALSE(has(upper));
  CHECK(first.style().background==(graphics::Color{0xed,0xeb,0xdd}));
  CHECK(first.style().backdropColor==std::optional(lower));
  second.setOpen(true);auto boxes=paints();
  auto a=std::ranges::find_if(boxes,[&](const auto& box){return box.paint.color==lower;});
  auto b=std::ranges::find_if(boxes,[&](const auto& box){return box.paint.color==upper;});
  REQUIRE(a!=boxes.end());REQUIRE(b!=boxes.end());CHECK(a<b);
  second.setOpen(false);CHECK(has(lower));CHECK_FALSE(has(upper));
  first.setClasses({"clear"});CHECK_FALSE(has(lower));CHECK(has({0,0,0,0}));
  int clicks=0;auto conn=behind.clicked.subscribe<Clicked>([&](const auto&){++clicks;});
  auto target=behind.bounds();
  auto at=Vec2{target.x+target.width/2,target.y+target.height/2};
  c.dispatchEvent(Input{Action::Down,at});c.dispatchEvent(Input{Action::Up,at});
  CHECK(clicks==0);CHECK(first.isOpen()); // transparency does not remove modal barrier
  first.setOpen(false);CHECK_FALSE(has(lower));CHECK_FALSE(has(upper));
  c.dispatchEvent(Input{Action::Down,at});c.dispatchEvent(Input{Action::Up,at});CHECK(clicks==1);
  first.setClasses({});first.setModal(false);first.setOpen(true);CHECK_FALSE(has(lower));
  first.setOpen(false);
  CHECK_THROWS(c.setStyleSheet("Popup::backdrop {background-color:red}"));
  CHECK_THROWS(c.setStyleSheet("Dialog::backdrop {content:'x'}"));
  CHECK_THROWS(c.setStyleSheet("Dialog::backdrop {width:20px}"));
}


TEST_CASE("Ordinary important priority beats normal specificity and inline styles across supported shorthands") {
  using namespace ui;
  Context c;auto& root=c.createElement<Panel>();auto& button=root.createElement<Button>("Apply");
  button.setId("target");
  auto& label=root.createElement<Label>("Own normal");
  c.setStyleSheet("Panel {color:green !important} Label {color:blue} "
    "Button {color:#116655 !important; padding:8px !important; direction:rtl !important; "
    "border:2px solid red !important} "
    "#target {color:#123456; padding-left:99px; direction:ltr; border-left-color:blue} "
    "#target.hot {color:#992233 !important; padding-inline-start:13px !important} "
    "Button::before {content:'A' !important;color:red !important} #target::before {content:'B';color:blue} "
    "Button.hot::before {color:#abcdef !important}");
  button.setCss("color:#810100; padding-left:77px; direction:ltr");
  CHECK(button.style().foreground==(graphics::Color{0x11,0x66,0x55}));
  CHECK(button.style().padding.left==8);CHECK(button.style().padding.right==8);
  CHECK(button.style().direction==Direction::RightToLeft);
  CHECK(button.style().border==(graphics::Color{255,0,0}));CHECK(button.style().borderWidth==2);
  CHECK(label.style().foreground==(graphics::Color{0,0,255})); // inherited important is only a value
  CHECK(button.style().generatedText[0].text=="A");
  CHECK(button.style().generatedText[0].color==std::optional(graphics::Color{255,0,0}));
  button.setClasses({"hot"});
  CHECK(button.style().foreground==(graphics::Color{0x99,0x22,0x33}));
  CHECK(button.style().padding.left==8);CHECK(button.style().padding.right==13);
  CHECK(button.style().generatedText[0].color==std::optional(graphics::Color{0xab,0xcd,0xef}));
  button.setStyleScope({declarative::inlineStyleSource(":scope#target.hot {color:#345678 !important}")});
  CHECK(button.style().foreground==(graphics::Color{0x34,0x56,0x78}));
  button.setCss("color:#abcdef !important; padding-left:17px !important; direction:ltr !important; border-left-color:#123456 !important");
  CHECK(button.style().foreground==(graphics::Color{0xab,0xcd,0xef}));
  CHECK(button.style().direction==Direction::LeftToRight);
  CHECK(button.style().padding.left==17);CHECK(button.style().padding.right==8);
  CHECK(button.style().frame.sides[3].color==std::optional(graphics::Color{0x12,0x34,0x56}));
  button.setCss("color:var(--missing) !important; color:red");
  CHECK(button.style().foreground==(graphics::Color{0,128,0})); // winning invalid computed color inherits
  CHECK_THROWS(button.setCss("padding:invalid !important"));
  CHECK(button.style().foreground==(graphics::Color{0,128,0}));
  Element isolated;
  isolated.setCss("color:red !important; color:blue");
  CHECK(isolated.style().foreground==(graphics::Color{255,0,0}));
}

TEST_CASE("Important rich inline declarations and pseudo-element variables keep author priority") {
  using namespace ui;using core::RichText;using core::InlineTag;
  Context c;auto& stack=c.createElement<Panel>();auto& paragraph=stack.createElement<P>();
  auto& input=stack.createElement<TextInput>();input.setPlaceholder("Hint");
  c.setStyleSheet("Strong {color:#116655 !important} Strong#word {color:blue} "
    "TextInput::placeholder {--ink:#123456 !important;--ink:red;color:var(--ink) !important} "
    "TextInput#hint::placeholder {color:blue}");
  input.setId("hint");
  CHECK(input.style().placeholder==(graphics::Color{0x12,0x34,0x56}));
  const auto rich=[](std::string value) {
    return RichText::mark(InlineTag::Strong,RichText::text("Word"),{{"id","word"},{"style",std::move(value)}});
  };
  paragraph.setRichText(rich("color:red"));
  c.resize({400,160});c.layout();
  const auto ink=[&](core::InlineColor tint) {
    c.layout();graphics::DisplayList paints;graphics::Canvas canvas(paints);c.paint(canvas);
    return std::ranges::any_of(paints.commands(),[&](const auto& command) {
      auto* glyph=std::get_if<graphics::DrawGlyphRun>(&command);return glyph&&glyph->run.foreground==tint;
    });
  };
  CHECK(ink({0x11,0x66,0x55,255}));CHECK_FALSE(ink({255,0,0,255}));
  paragraph.setRichText(rich("color:red !important;color:blue"));
  CHECK(ink({255,0,0,255}));CHECK_FALSE(ink({0x11,0x66,0x55,255}));
}

TEST_CASE("Author revert restores theme edges and inherited values without reviving losing declarations") {
  using namespace ui;
  Context c;auto& root=c.createElement<Panel>();auto& button=root.createElement<Button>("Apply");
  auto baseline=button.style().padding;
  button.setId("target");
  c.setStyleSheet("Panel {color:green; direction:ltr} "
    "Button {padding:8px; color:red; direction:rtl; width:90px; overflow:hidden} "
    "#target {padding-inline-start:var(--missing,revert); color:REVERT !important; direction:revert; width:revert }");
  CHECK(button.style().foreground==(graphics::Color{0,128,0}));
  CHECK(button.style().direction==Direction::LeftToRight);
  CHECK(button.style().padding.left==baseline.left);
  CHECK(button.style().padding.right==8);
  CHECK(button.style().padding.top==8);
  button.setCss("padding:initial; color:blue");
  CHECK(button.style().padding.left==0);
  CHECK(button.style().foreground==(graphics::Color{0,128,0}));
  button.setCss("padding:revert; color:inherit");
  CHECK(button.style().padding.left==baseline.left);
  CHECK(button.style().padding.right==baseline.right);
  button.setCss("padding:5px; padding-right:unset");
  CHECK(button.style().padding.left==5);
  CHECK(button.style().padding.right==0);
}

TEST_CASE("SDL extended CSS reset values preserve independent overflow axes and default transition") {
  using namespace ui;
  Context c;auto& root=c.createElement<Panel>();auto& child=root.createElement<Panel>();
  child.setId("target");
  const auto baseline=child.style();
  c.setStyleSheet("Panel {overflow:scroll; scrollbar-width:thin;transition-duration:2s} "
    "#target {overflow-x:revert;scrollbar-width:revert;transition-duration:REVERT;background-image:revert}");
  CHECK(child.style().scrollX.value_or(child.style().scrollable)==baseline.scrollX.value_or(baseline.scrollable));
  CHECK(child.style().scrollY==std::optional(true));
  CHECK(child.style().scrollbarWidth==baseline.scrollbarWidth);
  CHECK(child.style().transition.duration==baseline.transition.duration);
  CHECK_FALSE(child.style().backgroundImage);
  child.setCss("overflow-x:INHERIT; scrollbar-width:inherit");
  CHECK(child.style().scrollX==std::optional(true));
  CHECK(child.style().scrollbarWidth==ScrollbarWidth::Thin);
}

TEST_CASE("Pseudo author revert restores native hints and scrims without clearing retained controls") {
  using namespace ui;
  Context c;auto& root=c.createElement<Panel>();
  auto& input=root.createElement<TextInput>();input.setPlaceholder("Hint");
  auto hint=input.style().placeholder;
  auto& list=root.createElement<Ol>();auto& item=list.createElement<Li>();
  item.createElement<Label>("Row");
  auto& dialog=root.createElement<Dialog>();dialog.setModal(true);
  auto& box=root.createElement<Panel>();box.setId("box");
  c.setStyleSheet("TextInput::placeholder {color:red !important} "
    "TextInput.reset::placeholder {color:var(--missing,REVERT) !important} "
    "Li::marker {color:red} Li.reset::marker {color:revert} "
    "Dialog:modal::backdrop {background-color:red} Dialog.reset::backdrop {background-color:revert} "
    "Dialog.clear::backdrop {background-color:initial} "
    "Panel#box::before {content:'Before';padding:8px;background-color:red} "
    "Panel#box.reset::before {padding-left:revert;background-color:unset} "
    "Panel#box.hide::before {content:initial}");
  CHECK(input.style().placeholder==(graphics::Color{255,0,0}));
  input.setClasses({"reset"});CHECK(input.style().placeholder==hint);
  input.setClasses({});CHECK(input.style().placeholder==(graphics::Color{255,0,0}));
  CHECK(item.style().markerColor==std::optional(graphics::Color{255,0,0}));
  item.setClasses({"reset"});CHECK(!item.style().markerColor);
  dialog.setOpen(true);CHECK(dialog.style().backdropColor==std::optional(graphics::Color{255,0,0}));
  dialog.setClasses({"reset"});CHECK(!dialog.style().backdropColor);CHECK(dialog.isOpen());
  dialog.setClasses({"clear"});CHECK(dialog.style().backdropColor==std::optional(graphics::Color{0,0,0,0}));
  auto generated=box.style().generatedText[0];
  CHECK(generated.present);CHECK(generated.padding.left==8);
  box.setClasses({"reset"});generated=box.style().generatedText[0];
  CHECK(generated.present);CHECK(generated.padding.left==0);CHECK(generated.padding.right==8);
  CHECK(generated.background==std::optional(graphics::Color{0,0,0,0}));
  box.setClasses({"hide"});CHECK(!box.style().generatedText[0].present);
}

TEST_CASE("Generated pseudo boxes inherit computed origin dimensions without using laid-out bounds") {
  using namespace ui;
  Context c;auto& root=c.createElement<Panel>();auto& target=root.createElement<Panel>();
  target.setId("target");target.createElement<Label>("Authored child");
  auto& dialog=root.createElement<Dialog>();dialog.setModal(true);
  c.setStyleSheet("Panel#target {padding:11px; background-color:#123456;width:80px;height:40px;border-radius:9px} "
    "Panel#target::before {content:'Before'; padding:inherit; padding-right:4px; background-color:INHERIT; "
    "width:inherit;height:var(--missing,inherit);border-radius:inherit} "
    "Panel#target::after {content:'After';content:inherit} "
    "Dialog {background-color:red} Dialog:modal::backdrop {background-color:inherit}");
  auto box=target.style().generatedText[0];
  CHECK(box.present);CHECK(box.padding.left==11);CHECK(box.padding.right==4);
  CHECK(box.background==std::optional(graphics::Color{0x12,0x34,0x56}));
  CHECK(box.limits.min.width==80);CHECK(box.limits.max.width==80);
  CHECK(box.limits.min.height==40);CHECK(box.limits.max.height==40);
  CHECK(box.radius==9);CHECK(!target.style().generatedText[1].present);
  target.setCss("padding-left:21px;width:auto;background-color:transparent;border-radius:13px");
  box=target.style().generatedText[0];
  CHECK(box.padding.left==21);CHECK(box.padding.right==4);
  CHECK(box.background==std::optional(graphics::Color{0,0,0,0}));
  CHECK(box.limits.max.width==unbounded);CHECK(box.radius==13);
  CHECK(target.childElements().size()==1);
  dialog.setOpen(true);
  CHECK(dialog.style().backdropColor==std::optional(graphics::Color{255,0,0}));
}

TEST_CASE("CSS all respects priority and resets standard native properties without direction or custom properties") {
  using namespace ui;
  Context c;auto& root=c.createElement<Panel>();auto& target=root.createElement<Button>("Apply");
  target.setId("target");
  const auto baseline=target.style();
  c.setStyleSheet("Panel {color:green; --ink:#123456; padding:19px; direction:ltr} "
    "Button {color:red; background-color:red; padding:8px; width:80px; direction:rtl; "
    "border:2px solid red; scrollbar-width:thin;transition-duration:2s; --ink:#654321} "
    "#target.reset {all:unset !important; color:var(--ink) !important; padding-right:13px !important}");
  target.setCss("color:blue; padding-left:99px");
  target.setClasses({"reset"});
  auto style=target.style();
  CHECK(style.foreground==(graphics::Color{0x65,0x43,0x21}));
  CHECK(style.background==(graphics::Color{0,0,0,0}));
  CHECK(style.padding.left==0);CHECK(style.padding.right==13);
  CHECK(!style.width);
  CHECK(style.direction==Direction::RightToLeft);
  CHECK(style.scrollbarWidth==baseline.scrollbarWidth);
  CHECK(style.transition.duration==baseline.transition.duration);
  target.setClasses({});target.setCss("all:inherit");
  CHECK(target.style().padding.left==19);
  CHECK(target.style().foreground==(graphics::Color{0,128,0}));
  CHECK(target.style().direction==Direction::RightToLeft);
  target.setCss("all:revert");
  CHECK(target.style().padding==baseline.padding);
  CHECK(target.style().background==baseline.background);
  CHECK(target.style().foreground==(graphics::Color{0,128,0}));
  CHECK(target.style().direction==Direction::RightToLeft);
  target.setCss("all:var(--missing,initial); color:var(--ink)");
  CHECK(target.style().foreground==(graphics::Color{0x65,0x43,0x21}));
  CHECK(target.style().padding.left==0);
  target.setCss("all:var(--missing,red)");
  CHECK(target.style().foreground==(graphics::Color{0,128,0}));
  CHECK_THROWS(target.setCss("all:garbage"));
  CHECK(target.style().foreground==(graphics::Color{0,128,0}));
}

TEST_CASE("Native author layers order before specificity across sheets and retained scopes") {
  using namespace ui;using core::RichText;using core::InlineTag;
  Context c;
  const std::string base=R"css(
    @layer reset, theme;
    @layer theme {
      Button {color:blue; background-color:blue !important; --ink:blue !important; padding:7px; direction:ltr}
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
  )css";
  std::map<std::string,std::string> files{
    {"app://more.css","@layer theme {Button {color:#123456}}"},
    {"app://scope.css","@layer reset {Button#target {background-color:#abcdef !important}} @layer theme {Button#target {color:#334455}}"}
  };
  c.setStyleLoader([&](const std::string& uri) {
    auto parsed=css::parse(files.at(uri));REQUIRE(parsed);
    return Context::StyleSource{std::make_shared<css::Stylesheet>(std::move(*parsed))};
  },{},{});
  c.setStyleSheet(base);
  auto& root=c.createElement<Panel>();auto& group=root.createElement<Panel>();
  auto& button=group.createElement<Button>("Apply");button.setId("target");
  auto& other=root.createElement<Button>("Other");
  auto& paragraph=group.createElement<P>();
  auto rich=RichText::mark(InlineTag::Strong,RichText::text("Word"),{{"id","word"}});
  paragraph.setRichText(rich);
  CHECK(button.style().foreground==(graphics::Color{0,0,255}));
  CHECK(button.style().background==(graphics::Color{255,0,0}));
  CHECK(button.style().border==(graphics::Color{0,128,0}));
  CHECK(button.style().padding.left==7);
  CHECK(button.style().direction==Direction::LeftToRight);
  CHECK(button.style().generatedText[0].text=="Plain");
  CHECK(button.style().generatedText[0].color==std::optional(graphics::Color{255,0,0}));
  c.resize({480,280});c.layout();
  graphics::DisplayList paints;graphics::Canvas canvas(paints);paragraph.paint(canvas);
  CHECK(std::ranges::any_of(paints.commands(),[](const auto& command) {
    const auto* glyph=std::get_if<graphics::DrawGlyphRun>(&command);
    return glyph&&glyph->run.foreground==core::InlineColor{255,0,0,255};
  }));
  c.attachStyleSheet("app://more.css");
  CHECK(button.style().foreground==(graphics::Color{0x12,0x34,0x56}));
  group.setStyleScope({"app://scope.css"});
  CHECK(button.style().foreground==(graphics::Color{0x33,0x44,0x55}));
  CHECK(button.style().background==(graphics::Color{0xab,0xcd,0xef}));
  CHECK(other.style().foreground==(graphics::Color{0x12,0x34,0x56}));
  button.setClasses({"unlayered"});CHECK(button.style().foreground==(graphics::Color{0x65,0x43,0x21}));
  button.setCss("color:green;background-color:white");
  CHECK(button.style().foreground==(graphics::Color{0,128,0}));
  CHECK(button.style().background==(graphics::Color{0xab,0xcd,0xef}));
  button.setCss("background-color:white !important");
  CHECK(button.style().background==(graphics::Color{255,255,255}));
  button.setCss("");button.setClasses({});group.clearStyleScope();
  CHECK(button.style().background==(graphics::Color{255,0,0}));
  c.detachStyleSheet("app://more.css");
  CHECK(button.style().foreground==(graphics::Color{0,0,255}));
  CHECK_THROWS(c.setStyleSheet("@layer a,b {Button {color:red}}"));
  CHECK(button.style().foreground==(graphics::Color{0,0,255}));
  c.setStyleSheet("@layer outer { @layer child {Button {color:red !important;width:30px}} "
    "Button {color:blue !important;width:40px}} @layer {Button {color:green !important;width:60px}}");
  CHECK(button.style().foreground==(graphics::Color{255,0,0}));
  CHECK(button.style().width==60);
}

TEST_CASE("Ordinary revert-layer restores property-specific normal prefixes and inline stylesheet values") {
  using namespace ui;
  Context c;auto& root=c.createElement<Panel>();auto& target=root.createElement<Button>("Rollback");
  target.setId("target");
  auto& all=root.createElement<Button>("All rollback");all.setId("all");
  auto& theme=root.createElement<Button>("Native fallback");theme.setId("native");
  const auto baseline=theme.style().padding;
  c.setStyleSheet(R"css(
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
  )css");
  auto style=target.style();
  CHECK(style.foreground==(graphics::Color{0,128,0}));
  CHECK(style.background==(graphics::Color{0,128,0}));
  CHECK(style.border==(graphics::Color{0,128,0}));
  CHECK(style.direction==Direction::RightToLeft);
  CHECK(style.padding.left==12);CHECK(style.padding.right==8);
  CHECK(all.style().foreground==(graphics::Color{0,128,0}));
  CHECK(all.style().width==80);CHECK(all.style().height==40);
  CHECK(all.style().padding.left==8);
  CHECK(theme.style().padding==baseline);
  target.setCss("color:blue;color:revert-layer;background-color:white!important;background-color:revert-layer!important");
  CHECK(target.style().foreground==(graphics::Color{0,128,0}));
  CHECK(target.style().background==(graphics::Color{0,128,0}));
  target.setCss("--ink:red!important;--ink:revert-layer!important");
  CHECK(target.style().border==(graphics::Color{0,128,0}));
  target.setCss("background-color:blue!important");
  CHECK(target.style().background==(graphics::Color{0,0,255}));
  target.setCss("background-color:blue!important;background-color:revert-layer!important");
  CHECK(target.style().background==(graphics::Color{0,128,0}));
}

TEST_CASE("Layer rollback preserves prior rich and pseudo presentation values") {
  using namespace ui;using core::RichText;using core::InlineTag;
  Context c;auto& root=c.createElement<Panel>();
  auto& input=root.createElement<TextInput>();input.setPlaceholder("Hint");
  auto& list=root.createElement<Ol>();auto& item=list.createElement<Li>();item.createElement<Label>("Row");
  auto& dialog=root.createElement<Dialog>();dialog.setModal(true);
  auto& box=root.createElement<Panel>();box.setId("box");
  auto& paragraph=root.createElement<P>();
  auto rich=RichText::mark(InlineTag::Strong,RichText::text("Word"),
    {{"style","color:white!important;color:revert-layer!important"}});
  paragraph.setRichText(rich);
  c.setStyleSheet(R"css(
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
  )css");
  CHECK(input.style().placeholder==(graphics::Color{0,128,0}));
  CHECK(item.style().markerColor==std::optional(graphics::Color{0,128,0}));
  dialog.setOpen(true);
  CHECK(dialog.style().backdropColor==std::optional(graphics::Color{0,128,0}));
  auto generated=box.style().generatedText[0];
  CHECK(generated.present);CHECK(generated.text=="Early");
  CHECK(generated.padding.left==8);CHECK(generated.padding.right==12);
  CHECK(generated.background==std::optional(graphics::Color{0,128,0}));
  dialog.setOpen(false);c.resize({480,280});c.layout();
  graphics::DisplayList paints;graphics::Canvas canvas(paints);paragraph.paint(canvas);
  CHECK(std::ranges::any_of(paints.commands(),[](const auto& command) {
    const auto* glyph=std::get_if<graphics::DrawGlyphRun>(&command);
    return glyph&&glyph->run.foreground==core::InlineColor{0,128,0,255};
  }));
}

TEST_CASE("Packaged font aliases use active normal layer order and retained rich run weights") {
  using namespace ui;
  using core::RichText;using core::InlineTag;
  Context c;
  const std::string regular="@font-face {font-family:Alias;src:url(face.ttf)}";
  const std::string bold="@font-face {font-family:Alias;src:url(bold.ttf);font-weight:bold}";
  std::map<std::string,std::string> files{
    {"high","@layer high {"+regular+bold+"}"},
    {"low","@layer low {"+regular+"}"},
    {"reopen","@layer high {"+regular+"}"},
    {"scope","@layer high {"+regular+"}"},
    {"plain",regular},
    {"failed",regular},
    {"anonymous","@layer {"+regular+"}@layer {"+regular+"}"}
  };
  std::vector<std::string> requests;
  c.setStyleLoader([&](const std::string& uri) {
    auto parsed=css::parse(files.at(uri));REQUIRE(parsed);
    Context::StyleSource source{std::make_shared<css::Stylesheet>(std::move(*parsed))};
    css::LayerRegistry registry;auto rules=registry.append(*source.sheet);
    for(std::size_t i=0;i<rules.size();++i) {
      const auto* node=rules[i].rule;
      if(node->kind!=css::NodeKind::AtRule||node->name!="font-face")continue;
      bool isBold=std::ranges::any_of(node->children,[](const auto& d){return d.name=="font-weight"&&d.value=="bold";});
      source.fontFaces.push_back({i,"Alias",isBold,false});
    }
    source.loadFontFace=[&,uri](std::size_t index)->std::optional<std::string> {
      requests.push_back(uri+std::to_string(index));
      if(uri=="failed")return std::nullopt;
      if(uri=="high"&&index==1)return "DejaVu Serif";
      return uri+std::to_string(index);
    };
    return source;
  },{},{});
  c.setStyleSheet("@layer low, high; Label, P {font-family:alias}");
  c.attachStyleSheet("high");
  c.attachStyleSheet("low");
  auto& root=c.createElement<Panel>();auto& group=root.createElement<Panel>();
  auto& label=group.createElement<Label>();auto& outside=root.createElement<Label>();
  requests.clear();CHECK(label.style().font.family=="high0");
  REQUIRE(requests.size()==1);CHECK(requests.front()=="high0");
  c.attachStyleSheet("reopen");
  CHECK(label.style().font.family=="reopen0");
  group.setStyleScope({"scope"});
  CHECK(label.style().font.family=="scope0");
  CHECK(outside.style().font.family=="reopen0");
  c.attachStyleSheet("anonymous");
  CHECK(label.style().font.family=="anonymous1");
  c.attachStyleSheet("plain");c.attachStyleSheet("failed");
  requests.clear();CHECK(label.style().font.family=="plain0");
  CHECK((requests==std::vector<std::string>{"failed0","plain0"}));
  c.detachStyleSheet("plain");c.detachStyleSheet("failed");c.detachStyleSheet("anonymous");
  auto& paragraph=group.createElement<P>();
  paragraph.setRichText(RichText::mark(InlineTag::Strong,RichText::text("Bold face")));
  requests.clear();c.resize({360,200});c.layout();
  CHECK(std::ranges::find(requests,"high1")!=requests.end());
  CHECK(std::ranges::find(requests,"low0")==requests.end());
}

TEST_CASE("CSS nesting preserves maximum parent specificity, source order, layers and scopes") {
  using namespace ui;
  Context c;
  c.setStyleSheet(R"css(
    @layer reset,theme;
    & {color:red}
    :where(:root) {color:green}
    Panel.group,#unmatched { > Button {color:blue} }
    .group > Button {color:red}
    Button#mixed {padding:2px; & {padding:4px} padding:8px;}
    Panel.group { + Label + & {gap:17px}
      @layer theme { > Label.theme {background-color:blue} }
    }
    @layer reset {Panel.group > Label.theme {background-color:red}}
    Label::before {content:'X'}
    Label#pseudo, Label#pseudo::before {color:red; & {color:green}}
    Label#mixed-pseudo, Label#mixed-pseudo::before {color:red; & {color:green} color:blue;}
    P { Strong {color:#116655} }
    Label[data-name="a&b"] {padding:6px}
  )css");
  auto& root=c.createElement<Panel>();
  auto& group=root.createElement<Panel>();group.setClasses({"group"});
  auto& b=group.createElement<Button>("Apply");b.setId("mixed");
  auto& theme=group.createElement<Label>();theme.setClasses({"theme"});
  auto& pseudo=group.createElement<Label>();pseudo.setId("pseudo");
  auto& mixed=group.createElement<Label>();mixed.setId("mixed-pseudo");
  auto& attributed=group.createElement<Label>();attributed.setDataAttribute("data-name","a&b");
  auto& p=group.createElement<P>();
  p.setRichText(core::RichText::mark(core::InlineTag::Strong,core::RichText::text("Word")));
  root.createElement<Label>();
  auto& second=root.createElement<Panel>();second.setClasses({"group"});
  auto& outside=second.createElement<Button>("Other");
  CHECK(root.style().foreground==(graphics::Color{0,128,0}));
  CHECK(b.style().foreground==(graphics::Color{0,0,255}));
  CHECK(b.style().padding.left==8);
  CHECK(second.style().gap==17);
  CHECK(theme.style().background==(graphics::Color{0,0,255}));
  CHECK(pseudo.style().foreground==(graphics::Color{0,128,0}));
  CHECK(pseudo.style().generatedText[0].color==std::optional(graphics::Color{255,0,0}));
  CHECK(mixed.style().foreground==(graphics::Color{0,0,255}));
  CHECK(mixed.style().generatedText[0].color==std::optional(graphics::Color{0,0,255}));
  CHECK(attributed.style().padding.left==6);
  c.resize({480,300});c.layout();
  graphics::DisplayList paints;graphics::Canvas canvas(paints);p.paint(canvas);
  CHECK(std::ranges::any_of(paints.commands(),[](const auto& command) {
    const auto* glyph=std::get_if<graphics::DrawGlyphRun>(&command);
    return glyph&&glyph->run.foreground==core::InlineColor{0x11,0x66,0x55,255};
  }));
  group.setStyleScope({declarative::inlineStyleSource(":scope { > Button {margin:11px} }")});
  REQUIRE(b.style().margin);CHECK(b.style().margin->left==11);
  CHECK_FALSE((outside.style().margin&&outside.style().margin->left==11));
  CHECK_THROWS(c.setStyleSheet("Panel {&Suffix {color:red}}"));
  CHECK(b.style().foreground==(graphics::Color{0,0,255}));
}

TEST_CASE("Relative colors use exact inherited and final native foreground across presentation", "[css]") {
  using namespace ui;
  Context c;auto& root=c.createElement<Panel>();root.setId("relative-root");
  auto& box=root.createElement<Panel>();box.setId("relative-box");
  auto& child=box.createElement<Panel>();child.setId("relative-child");
  auto& input=box.createElement<TextInput>();input.setPlaceholder("Hint");
  auto& para=box.createElement<P>();
  para.setRichText(core::RichText::mark(core::InlineTag::Span,core::RichText::text("Relative"),
    {{"style","color:rgb(from currentColor b r g);background-color:rgb(from currentColor r g b / .5)"}}));
  auto& list=box.createElement<Ol>();auto& item=list.createElement<Li>();item.createElement<Label>("Row");
  auto& dialog=root.createElement<Dialog>();dialog.setModal(true);dialog.createElement<Label>("Dialog");
  c.setStyleSheet(R"css(
    #relative-root {--base:rgb(40 80 120);color:var(--base)}
    #relative-box {background-color:rgb(from currentColor r g b / 50%);
      color:rgb(from currentColor calc(r + 20) b g);
      border:2px solid rgb(from currentColor calc(r / 2) g b)}
    #relative-child {color:lime;background-color:inherit}
    TextInput::placeholder {color:rgb(from currentColor b r g)}
    Panel#relative-box::before {content:"";color:rgb(from currentColor b r g);
      background-color:rgb(from currentColor r g b / .5);width:10px;height:8px}
    Li::marker {color:rgb(from currentColor b r g)}
    Dialog:modal::backdrop {color:rgb(from currentColor b r g);background-color:rgb(from currentColor r g b / .5)}
  )css");
  c.resize({420,350});c.layout();
  CHECK(box.style().foreground==Color{60,120,80});
  CHECK(box.style().background==Color{60,120,80,128});
  CHECK(box.style().border==Color{30,120,80});
  CHECK(child.style().background==Color{0,255,0,128});
  CHECK(input.style().placeholder==Color{80,60,120});CHECK(item.style().markerColor==Color{80,60,120});
  REQUIRE_FALSE(box.style().generatedText.empty());
  CHECK(box.style().generatedText[0].color==Color{80,60,120});
  CHECK(box.style().generatedText[0].background==Color{80,60,120,128});
  graphics::DisplayList paints;graphics::Canvas canvas(paints);c.paint(canvas);
  CHECK(std::ranges::any_of(paints.commands(),[](const auto& command){
    auto* glyph=std::get_if<graphics::DrawGlyphRun>(&command);
    return glyph&&glyph->run.foreground==core::InlineColor{80,60,120,255};
  }));
  dialog.setOpen(true);c.layout();CHECK(dialog.style().backdropColor==Color{120,40,80,128});dialog.setOpen(false);
  root.setCss("color:rgb(90 70 50)");c.layout();
  CHECK(box.style().foreground==Color{110,50,70});
  CHECK(box.style().background==Color{110,50,70,128});
  CHECK(child.style().background==Color{0,255,0,128});
}

TEST_CASE("Contrast-color follows native foreground cascade and inherited contextual presentation", "[css]") {
  using namespace ui;
  Context c;auto& root=c.createElement<Panel>();root.setId("contrast-root");
  auto& box=root.createElement<Panel>();box.setId("contrast-box");
  auto& child=box.createElement<Panel>();child.setId("contrast-child");
  auto& input=box.createElement<TextInput>();input.setPlaceholder("Hint");
  auto& para=box.createElement<P>();
  para.setRichText(core::RichText::mark(core::InlineTag::Span,core::RichText::text("Contrast"),
    {{"style","color:contrast-color(currentColor);background-color:contrast-color(currentColor)"}}));
  auto& list=box.createElement<Ol>();auto& item=list.createElement<Li>();item.createElement<Label>("Row");
  auto& dialog=root.createElement<Dialog>();dialog.setModal(true);dialog.createElement<Label>("Dialog");
  c.setStyleSheet(R"css(
    #contrast-root {color:black}
    #contrast-box {color:contrast-color(currentColor);background:contrast-color(currentColor);
      border:1px solid contrast-color(currentColor)}
    #contrast-child {color:black;background-color:inherit}
    TextInput::placeholder {color:contrast-color(currentColor)}
    Panel#contrast-box::before {content:"";color:contrast-color(currentColor);
      background-color:contrast-color(currentColor);width:10px;height:8px}
    Li::marker {color:contrast-color(currentColor)}
    Dialog:modal::backdrop {color:contrast-color(currentColor);background-color:contrast-color(currentColor)}
  )css");
  c.resize({420,350});c.layout();
  CHECK(box.style().foreground==Color{255,255,255});CHECK(box.style().background==Color{0,0,0});
  CHECK(box.style().border==Color{0,0,0});CHECK(child.style().background==Color{255,255,255});
  CHECK(input.style().placeholder==Color{0,0,0});CHECK(item.style().markerColor==Color{0,0,0});
  REQUIRE_FALSE(box.style().generatedText.empty());
  CHECK(box.style().generatedText[0].color==Color{0,0,0});CHECK(box.style().generatedText[0].background==Color{255,255,255});
  graphics::DisplayList paints;graphics::Canvas canvas(paints);c.paint(canvas);
  CHECK(std::ranges::any_of(paints.commands(),[](const auto& command){
    auto* glyph=std::get_if<graphics::DrawGlyphRun>(&command);
    return glyph&&glyph->run.foreground==core::InlineColor{0,0,0,255}&&glyph->run.background==core::InlineColor{255,255,255,255};
  }));
  dialog.setOpen(true);c.layout();CHECK(dialog.style().backdropColor==Color{0,0,0});dialog.setOpen(false);
  root.setCss("color:white");c.layout();
  CHECK(box.style().foreground==Color{0,0,0});CHECK(box.style().background==Color{255,255,255});
  CHECK(child.style().background==Color{255,255,255});
}

TEST_CASE("Device CMYK display colors work in shared native presentation and nested colors", "[css]") {
  using namespace ui;
  Context c;auto& root=c.createElement<Panel>();auto& box=root.createElement<Panel>();box.setId("ink");
  auto& child=box.createElement<Panel>();child.setId("ink-child");
  auto& input=box.createElement<TextInput>();input.setPlaceholder("Hint");
  auto& para=box.createElement<P>();
  para.setRichText(core::RichText::mark(core::InlineTag::Span,core::RichText::text("Ink"),
    {{"style","color:device-cmyk(0 1 0 0);background-color:device-cmyk(1 0 0 0)"}}));
  auto& list=box.createElement<Ol>();auto& item=list.createElement<Li>();item.createElement<Label>("Row");
  auto& dialog=root.createElement<Dialog>();dialog.setModal(true);dialog.createElement<Label>("Dialog");
  c.setStyleSheet(R"css(
    #ink {--ink:device-cmyk(0 1 1 0 / .8);color:var(--ink);
      background:device-cmyk(1 0 0 0 / .5);border:1px solid device-cmyk(0,0,1,0)}
    #ink-child {color:rgb(from currentColor b r g / alpha)}
    TextInput::placeholder {color:device-cmyk(0 0 1 0)}
    Panel#ink::before {content:"";color:device-cmyk(0 1 0 0);background-color:device-cmyk(1 0 0 0);width:10px;height:8px}
    Li::marker {color:device-cmyk(0 0 1 0)}
    Dialog:modal::backdrop {background-color:device-cmyk(0 0 0 1 / 40%)}
  )css");
  c.resize({420,350});c.layout();
  CHECK(box.style().foreground==Color{255,0,0,204});CHECK(box.style().background==Color{0,255,255,128});
  CHECK(box.style().border==Color{255,255,0});CHECK(child.style().foreground==Color{0,255,0,204});
  CHECK(input.style().placeholder==Color{255,255,0});CHECK(item.style().markerColor==Color{255,255,0});
  REQUIRE_FALSE(box.style().generatedText.empty());
  CHECK(box.style().generatedText[0].color==Color{255,0,255});CHECK(box.style().generatedText[0].background==Color{0,255,255});
  graphics::DisplayList paints;graphics::Canvas canvas(paints);c.paint(canvas);
  CHECK(std::ranges::any_of(paints.commands(),[](const auto& command){
    auto* glyph=std::get_if<graphics::DrawGlyphRun>(&command);
    return glyph&&glyph->run.foreground==core::InlineColor{255,0,255,255}&&glyph->run.background==core::InlineColor{0,255,255,255};
  }));
  dialog.setOpen(true);c.layout();CHECK(dialog.style().backdropColor==Color{0,0,0,102});dialog.setOpen(false);
  box.setCss("color:light-dark(device-cmyk(0 1 1 0),device-cmyk(1 1 0 0));color-scheme:dark");
  c.layout();CHECK(box.style().foreground==Color{0,0,255});
}

TEST_CASE("Standard CSS scope binds roots and limits with proximity before source order", "[css]") {
  using namespace ui;
  CHECK_NOTHROW(document::validateRuntimeStyle("@scope (.a){Label{color:red}}"));
  CHECK_THROWS(document::validateRuntimeStyle("@scope (.a){@import 'bad.css';}"));
  CHECK_THROWS(document::validateRuntimeStyle("@scope (.a){Label{background:u/**/rl(x)}}"));
  CHECK_THROWS(document::validateRuntimeStyle("@scope-x (.a){Label{color:red}}"));
  Context c;auto& root=c.createElement<Panel>();root.setId("scope-root");
  auto& outer=root.createElement<Panel>();outer.setClasses({"outer"});
  auto& near=outer.createElement<Panel>();near.setClasses({"inner"});
  auto& target=near.createElement<Label>("target");target.setClasses({"item"});
  auto& outside=root.createElement<Label>("outside");outside.setClasses({"item"});
  auto& stop=outer.createElement<Panel>();stop.setClasses({"stop"});
  auto& excluded=stop.createElement<Label>("excluded");excluded.setClasses({"item"});
  auto& direct=outer.createElement<Label>("direct");direct.setClasses({"item"});
  auto& input=near.createElement<TextInput>();input.setPlaceholder("hint");
  auto& p=near.createElement<P>();
  p.setRichText(core::RichText::mark(core::InlineTag::Span,core::RichText::text("scope"),{{"class","ink"}}));
  c.setStyleSheet(R"css(
    .item {color:black}
    @scope (.inner) { .item {color:blue} > Label {padding:8px} TextInput::placeholder {color:purple} span.ink {color:green} }
    @scope (.outer) to (.stop) { :scope {background-color:red} .item {color:red}
      @scope (.inner) { > Label {background-color:lime} #scope-root :scope > Label {margin:3px} }
    }
    .item {color:black}
    @scope (.outer) { .outer {background-color:blue} }
  )css");
  c.resize({420,350});c.layout();
  CHECK(outer.style().background==Color{255,0,0});
  CHECK(target.style().foreground==Color{0,0,255});
  CHECK(target.style().background==Color{0,255,0});
  CHECK(target.style().padding.left==8);REQUIRE(target.style().margin);CHECK(target.style().margin->left==3);
  CHECK(direct.style().foreground==Color{255,0,0});
  CHECK(excluded.style().foreground==Color{0,0,0});
  CHECK(outside.style().foreground==Color{0,0,0});
  CHECK(input.style().placeholder==Color{128,0,128});
  graphics::DisplayList paints;graphics::Canvas canvas(paints);c.paint(canvas);
  CHECK(std::ranges::any_of(paints.commands(),[](const auto& command){
    auto* glyph=std::get_if<graphics::DrawGlyphRun>(&command);
    return glyph&&glyph->run.foreground==core::InlineColor{0,128,0,255};
  }));
  near.setClasses({});c.layout();CHECK(target.style().foreground==Color{255,0,0});
  stop.setClasses({});c.layout();CHECK(excluded.style().foreground==Color{255,0,0});
  c.setStyleSheet(R"css(
    @layer early { @scope (.outer) {.item {color:red!important}} }
    @layer late { @scope (.inner) {.item {color:blue!important}} }
    @scope (.outer) {.item {background-color:green}}
    @scope (.inner) {.item {background-color:red}}
    Label.item {background-color:blue}
  )css");
  near.setClasses({"inner"});c.layout();
  CHECK(target.style().foreground==Color{255,0,0});CHECK(target.style().background==Color{0,0,255});
  c.setStyleSheet(".item {color:black} @scope (.outer) to (:scope) {.item {color:green} :scope {background-color:red}}");
  c.layout();CHECK(target.style().foreground==Color{0,0,0});
  c.setStyleSheet("@scope (.outer) { > Panel { > Label {color:green} }}");
  c.layout();CHECK(target.style().foreground==Color{0,128,0});
  CHECK_THROWS(c.setStyleSheet("@scope (.outer::before) {Label {color:red}}"));
  CHECK_THROWS(c.setStyleSheet("@scope (.outer) to () {Label {color:red}}"));
  c.setStyleSheet(".item {color:black}");
  outer.setStyleScope({declarative::inlineStyleSource("@scope (.outer) {.item {color:green}} .item {color:blue}")});
  c.layout();CHECK(target.style().foreground==Color{0,0,255});
  outer.setStyleScope({declarative::inlineStyleSource(".item {color:blue} @scope (.outer) {.item {color:green}}")});
  c.layout();CHECK(target.style().foreground==Color{0,128,0});
  outer.setStyleScope({declarative::inlineStyleSource("@scope (.inner) {.item {color:green}} .item {color:blue}")});
  c.layout();CHECK(target.style().foreground==Color{0,128,0});
  CHECK(outside.style().foreground==Color{0,0,0});
}

TEST_CASE("Lazy font cascade evaluates only actual winners and selected layer rollback","[css]") {
  using namespace ui::detail;
  auto source=css::parse(R"CSS(Panel {font-size:var(--loser);font-size:30px;line-height:var(--unused);line-height:1.5;})CSS");
  REQUIRE(source);std::vector<RankedCssNode> ordered;
  for(const auto& declaration:source->rules.front().children)ordered.push_back({&declaration});
  auto cached=[](const auto&)->const BasicCssStyle* {return nullptr;};
  std::vector<std::string> calls;
  auto substitute=[&](const css::Node& node)->std::optional<std::string> {calls.push_back(node.value);return node.value;};
  CHECK(lazyCascadeFontSize(ordered,20.f,20.f,16.f,cached,substitute)==30.f);
  CHECK(calls==std::vector<std::string>{"30px"});
  calls.clear();
  auto line=lazyCascadeLineHeight(ordered,text::LineHeight{text::LineHeight::Kind::Factor,2.f},text::LineHeight{text::LineHeight::Kind::Factor,2.f},cached,substitute,
    FontLengthReferences{20.f,16.f,30.f});
  REQUIRE(line);CHECK(line==(text::LineHeight{text::LineHeight::Kind::Factor,1.5f}));
  CHECK(calls==std::vector<std::string>{"1.5"});

  auto layers=css::parse(R"CSS(@layer base,theme;@layer base {Panel{font-size:14px;}}
    @layer theme {Panel{font-size:18px;}} Panel{font-size:var(--rollback);})CSS");
  REQUIRE(layers);
  css::LayerRegistry registry;auto flattened=registry.append(*layers);ordered.clear();
  for(const auto& rule:flattened)
    for(const auto& d:rule.rule->children)ordered.push_back({&d,rule.layer==css::LayerRegistry::unlayered()?css::LayerRank{}:rule.layer});
  orderAuthorDeclarations(ordered);calls.clear();
  auto dynamic=[&](const css::Node& node)->std::optional<std::string>{
    calls.push_back(node.value);return node.value=="var(--rollback)"?std::optional(std::string("revert-layer")):std::optional(node.value);
  };
  CHECK(lazyCascadeFontSize(ordered,20.f,20.f,16.f,cached,dynamic)==18.f);
  CHECK(calls==std::vector<std::string>{"var(--rollback)","18px"});
  ordered.back().inlineStyle=true;
  calls.clear();CHECK(lazyCascadeFontSize(ordered,20.f,20.f,16.f,cached,dynamic)==18.f);
  CHECK(calls==std::vector<std::string>{"var(--rollback)","18px"});
}

TEST_CASE("Registered primitive context uses lazy ordinary font cascade and actual host references","[css]") {
  using namespace ui::detail;
  using namespace css::detail;
  const DependencyKey fontKey{DependencyKind::FontSize,"font-size"};
  auto definitions=css::parse(R"CSS(@property --s {syntax:"<length>";inherits:false;initial-value:3px;})CSS");
  REQUIRE(definitions);css::PropertyRegistry registry;
  RegisteredCssReferences neutral;neutral.viewport={{800,600},{800,600},{800,600}};
  registry.append(*definitions,[&](const auto& reg,std::string_view value,bool initial){
    return registeredPrimitiveValue(reg,value,initial,{},neutral);
  });
  auto run=[&](std::string_view declarations) {
    auto tree=css::parse(std::string("Panel{")+std::string(declarations)+"}");
    REQUIRE(tree);std::vector<RankedCssNode> ordered;
    for(const auto& declaration:tree->rules.front().children)ordered.push_back({&declaration});
    orderAuthorDeclarations(ordered);
    std::function<std::optional<std::string>()> evaluateFont;
    RegisteredPropertyEvaluation transaction(layeredVariableCascade(ordered).specified(),{}, {},registry.properties(),
      [&](const auto& reg,std::string_view value,bool initial,const auto& deps,auto& evaluation) {
        RegisteredCssReferences refs=neutral;
        refs.elementFont=[&]()->std::optional<float>{
          auto computed=evaluation.external(fontKey,evaluateFont);if(!computed)return {};
          auto length=parseLength(*computed);if(!length)return {};
          auto px=resolveLengthDouble(*length,{});return px?std::optional(float(*px)):std::nullopt;
        };
        refs.rootFont=[] {return std::optional(16.f);};
        refs.elementMetrics=[] {return ui::detail::FontMetricReferences{7,9,10,20,24};};
        refs.elementLine=[] {return std::optional(40.f);};
        return registeredPrimitiveValue(reg,value,initial,deps,refs);
      });
    auto cached=[](const auto&)->const BasicCssStyle*{return nullptr;};
    evaluateFont=[&]()->std::optional<std::string>{
      auto value=lazyCascadeFontSize(ordered,20.f,20.f,16.f,cached,[&](const css::Node& node){return transaction.substitute(node.value);},neutral.viewport);
      if(!value)return {};
      return std::to_string(*value)+"px";
    };
    auto font=transaction.external(fontKey,evaluateFont);
    return std::pair{font,transaction.all()};
  };
  auto [font,vars]=run("--s:2em;font-size:var(--s);font-size:30px;");
  REQUIRE(font);CHECK(parseLength(*font)->value==30.f);CHECK(vars.at("--s")=="60px");
  auto [cyclicFont,cyclicVars]=run("--s:2em;font-size:var(--s);");
  CHECK_FALSE(cyclicFont);CHECK(cyclicVars.at("--s")=="3px");
  auto [rootFont,rootVars]=run("--s:2rem;font-size:var(--s);");
  REQUIRE(rootFont);CHECK(parseLength(*rootFont)->value==32.f);CHECK(rootVars.at("--s")=="32px");
  auto [viewportFont,viewportVars]=run("--s:2vw;font-size:var(--s);");
  REQUIRE(viewportFont);CHECK(parseLength(*viewportFont)->value==16.f);CHECK(viewportVars.at("--s")=="16px");
  auto [metricFont,metricVars]=run("--s:3ch;font-size:20px;");
  REQUIRE(metricFont);CHECK(metricVars.at("--s")=="30px");
  auto [lineFont,lineVars]=run("--s:2lh;font-size:20px;");
  REQUIRE(lineFont);CHECK(lineVars.at("--s")=="80px");
}

TEST_CASE("Shared registered typography prelude resolves font face, line and root references before native geometry","[css]") {
  using namespace ui::detail;
  auto definitions=css::parse(R"CSS(@property --s {syntax:"<length>";inherits:false;initial-value:3px;}
    @property --family {syntax:"<custom-ident>";inherits:false;initial-value:serif;})CSS");
  REQUIRE(definitions);css::PropertyRegistry registry;
  RegisteredCssReferences neutral;neutral.viewport={{800,600},{800,600},{800,600}};
  registry.append(*definitions,[&](const auto& reg,std::string_view value,bool initial){
    return registeredPrimitiveValue(reg,value,initial,{},neutral);
  });
  RegisteredTypographyInput input;
  input.defaultFont=input.parentFont=20;input.rootFont=16;
  input.origin.fontSize=input.inherited.fontSize=input.parent.fontSize=20.f;
  input.origin.lineHeight=input.inherited.lineHeight=input.parent.lineHeight=text::LineHeight{text::LineHeight::Kind::Factor,2.f};
  input.viewport=neutral.viewport;
  input.parentMetrics=[] {return FontMetricReferences{10,12,10,20,24};};
  input.rootMetrics=[] {return FontMetricReferences{8,10,8,16,19};};
  input.parentLine=[] {return std::optional(40.f);};
  input.rootLine=[] {return std::optional(19.f);};
  input.measure=[](const BasicCssStyle& face,float size)->FontMetricProvider {
    const auto ch=face.family=="monospace"?size*.6f:size*.5f;
    return [size,ch]{return FontMetricReferences{size*.5f,size*.6f,ch,size,size*1.2f};};
  };
  auto run=[&](std::string_view declarations,RegisteredTypographyInput settings) {
    auto tree=css::parse(std::string("Panel{")+std::string(declarations)+"}");
    REQUIRE(tree);std::vector<RankedCssNode> ordered;
    for(const auto& declaration:tree->rules.front().children)ordered.push_back({&declaration});
    orderAuthorDeclarations(ordered);
    return registeredTypography(ordered,{},registry.properties(),settings,
      [](const auto&)->const BasicCssStyle*{return nullptr;});
  };
  auto normal=run("--s:2em;font-size:30px;",input);
  CHECK(normal.effectiveFont==30.f);CHECK(normal.variables.at("--s")=="60px");
  REQUIRE(normal.line);CHECK(normal.line()==60.f);
  auto cycle=run("--s:2em;font-size:var(--s);",input);
  CHECK(cycle.effectiveFont==20.f);CHECK(cycle.variables.at("--s")=="3px");
  auto losing=run("--s:2em;font-size:var(--s);font-size:30px;",input);
  CHECK(losing.effectiveFont==30.f);CHECK(losing.variables.at("--s")=="60px");
  auto lineCycle=run("--s:2lh;line-height:var(--s);",input);
  CHECK(lineCycle.variables.at("--s")=="3px");REQUIRE(lineCycle.line);CHECK(lineCycle.line()==40.f);
  auto fontLhCycle=run("--s:2lh;font-size:var(--s);line-height:20px;",input);
  CHECK(fontLhCycle.effectiveFont==20.f);CHECK(fontLhCycle.variables.at("--s")=="3px");
  REQUIRE(fontLhCycle.line);CHECK(fontLhCycle.line()==20.f);
  auto line=run("--s:2lh;line-height:1.5;font-size:30px;",input);
  CHECK(line.variables.at("--s")=="90px");
  auto rootRef=run("--s:2rem;font-size:var(--s);",input);
  CHECK(rootRef.effectiveFont==32.f);CHECK(rootRef.variables.at("--s")=="32px");
  auto root=input;root.rootFont.reset();root.rootMetrics={};root.rootLine={};
  auto rootCycle=run("--s:2rem;font-size:var(--s);",root);
  CHECK(rootCycle.effectiveFont==20.f);CHECK(rootCycle.variables.at("--s")=="3px");
  auto measured=run("--family:monospace;font-family:var(--family);--s:2ch;font-size:20px;",input);
  CHECK(measured.face.family=="monospace");CHECK(measured.variables.at("--s")=="24px");
  REQUIRE(measured.metrics);CHECK(measured.metrics().ch==12.f);
}

TEST_CASE("SDL registered CSS variables use originating typography and document defaults","[css]") {
  using namespace ui;
  Context c;auto& root=c.createElement<Panel>();
  auto& inherited=root.createElement<Panel>();inherited.setId("inherit");
  auto& invalid=root.createElement<Panel>();invalid.setId("invalid");
  auto& cyclic=root.createElement<Panel>();cyclic.setId("cyclic");
  auto& winner=root.createElement<Panel>();winner.setId("winner");
  c.setStyleSheet(R"CSS(
    @property --len {syntax:"<length>";inherits:true;initial-value:5px;}
    @property --n {syntax:"<number>";inherits:false;initial-value:6;}
    @property --cycle {syntax:"<length>";inherits:false;initial-value:3px;}
    :root {font-size:20px;--len:2em;--n:9;}
    #inherit {font-size:40px;width:var(--len);height:calc(var(--n)*1px);}
    #invalid {font-size:40px;--len:bad;--n:bad;width:var(--len);height:calc(var(--n)*1px);}
    #cyclic {--cycle:2em;font-size:var(--cycle);width:var(--cycle);height:20px}
    #winner {--cycle:2em;font-size:var(--cycle);font-size:30px;width:var(--cycle);height:20px}
  )CSS");
  c.resize({400,300});c.layout();
  CHECK(inherited.style().font.size==40.f);CHECK(inherited.style().width==40.f);CHECK(inherited.style().height==6.f);
  CHECK(invalid.style().width==40.f);CHECK(invalid.style().height==6.f);
  CHECK(cyclic.style().font.size==20.f);CHECK(cyclic.style().width==3.f);
  CHECK(winner.style().font.size==30.f);CHECK(winner.style().width==60.f);
  c.setStyleSheet(R"CSS(:root {font-size:20px;--len:2em;} #inherit{font-size:40px;width:var(--len);height:20px;})CSS");c.layout();
  CHECK(inherited.style().width==80.f);
}

TEST_CASE("Registered colors and lengths reach native generated and rich presentations", "[css]") {
  using namespace ui;using core::RichText;using core::InlineTag;
  auto material=std::make_shared<MaterialTheme>("system");
  auto dark=*material->tokens(true),light=*material->tokens(false);
  Context c;c.setTheme(material);auto& root=c.createElement<Panel>();
  auto& p=root.createElement<P>();p.setId("rich");
  auto& box=root.createElement<Panel>();box.setId("generated");
  auto& editor=root.createElement<TextInput>();editor.setPlaceholder("Hint");
  auto& child=root.createElement<Label>();child.setId("child");child.setText("Child");
  c.setStyleSheet(R"CSS(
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
  )CSS");
  p.setRichText(RichText::mark(InlineTag::Span,RichText::text("Inherited size"),
    {{"style","font-size:var(--len);color:var(--ink)"}}));
  c.resize({600,280});c.layout();
  CHECK(box.style().generatedText[0].width==40.f);
  CHECK(box.style().generatedText[0].height==6.f);
  CHECK(box.style().generatedText[0].background==std::optional(graphics::Color{0,0,255,255}));
  CHECK(editor.style().placeholder==graphics::Color{0,0,255,255});
  CHECK(child.style().background==dark.onSurface);
  CHECK(child.style().border==graphics::Color{128,128,255,255});
  graphics::DisplayList paints;graphics::Canvas canvas(paints);c.paint(canvas);
  bool found=false;for(const auto& command:paints.commands())
    if(auto glyph=std::get_if<graphics::DrawGlyphRun>(&command);glyph&&glyph->run.foreground==core::InlineColor{0,0,255,255}&&glyph->run.fontSize==40.f)found=true;
  CHECK(found);
  p.setRichText(RichText::mark(InlineTag::Span,RichText::text("Local cycle"),
    {{"style","--len:2em;font-size:var(--len);color:red"}}));
  c.layout();paints.clear();c.paint(canvas);found=false;
  for(const auto& command:paints.commands())
    if(auto glyph=std::get_if<graphics::DrawGlyphRun>(&command);glyph&&glyph->run.foreground==core::InlineColor{255,0,0,255}&&glyph->run.fontSize==30.f)found=true;
  CHECK(found);
}

TEST_CASE("Registered styles reload and detach without leaking into component scopes", "[css]") {
  using namespace ui;
  Context c;
  std::map<std::string,std::string> files{
    {"global","@property --measure {syntax:\"<length>\";inherits:false;initial-value:11px;}"},
    {"scope","Button {width:var(--measure,7px);}"}
  };
  c.setStyleLoader([&](const std::string& uri) {
    auto parsed=css::parse(files.at(uri));REQUIRE(parsed);
    return Context::StyleSource{std::make_shared<css::Stylesheet>(std::move(*parsed))};
  },{},{});
  auto& root=c.createElement<Panel>();auto& boundary=root.createElement<Panel>();
  auto& target=boundary.createElement<Button>("registered");
  boundary.setStyleScope({"scope"});
  c.attachStyleSheet("global");c.resize({300,200});c.layout();
  CHECK(target.style().width==11.f);
  files["global"]="@property --measure {syntax:\"<length>\";inherits:false;initial-value:21px;}";
  c.reloadStyleSheets();c.layout();CHECK(target.style().width==21.f);
  files["scope"]="@property --measure {syntax:\"<length>\";inherits:false;initial-value:99px;} Button {width:99px;}";
  CHECK_THROWS_AS(c.reloadStyleSheets(),std::invalid_argument);
  c.layout();CHECK(target.style().width==21.f);
  files["scope"]="Button {width:var(--measure,7px);}";
  c.detachStyleSheet("global");c.layout();CHECK(target.style().width==7.f);
  CHECK_THROWS_AS(c.setStyleSheet("@property --image {syntax:\"<image>\";inherits:false;initial-value:url(app://img.png);}"),std::invalid_argument);
}

TEST_CASE("Registered variables honor computed layer rollback", "[css]") {
  using namespace ui;
  Context c;auto& root=c.createElement<Panel>();auto& target=root.createElement<Button>("Rollback");
  c.setStyleSheet(R"CSS(
    @property --r {syntax:"<length>";inherits:false;initial-value:3px;}
    @layer base,theme;
    @layer base {Button {--r:15px;--u:6px;}}
    @layer theme {Button {--r:var(--missing,revert-layer);--u:var(--missing,revert-layer);}}
    Button {width:var(--r);height:var(--u);}
  )CSS");
  c.resize({300,200});c.layout();
  CHECK(target.style().width==15.f);CHECK(target.style().height==6.f);
  target.setCss("--r:var(--missing,revert-layer);--u:var(--missing,revert-layer);");c.layout();
  CHECK(target.style().width==15.f);CHECK(target.style().height==6.f);
  target.setCss("--r:var(--missing,revert);--u:var(--missing,revert);");c.layout();
  CHECK(target.style().width==3.f);
}

TEST_CASE("Document Head accepts resource-free registered values and layers", "[css]") {
  using namespace ui;using namespace ui::document;
  const std::string css=R"CSS(
    @layer low, high;
    @layer high {
      @property --head-ink {syntax:"<color>";inherits:false;initial-value:green;}
      #head-child {color:var(--head-ink); padding:var(--head-padding);}
    }
    @layer low {
      @property --head-ink {syntax:"<color>";inherits:false;initial-value:red;}
      #head-child {color:blue;padding:1px;}
    }
    @layer outer { @layer inner { #head-child{margin-left:7px;} } }
    @layer { #head-child{margin-top:5px;} }
    @property --head-padding {syntax:"<length>";inherits:true;initial-value:3px;}
    :root {font-size:20px;--head-padding:1em;}
  )CSS";
  Context context;
  context.setHead(makeHead(document::Style(css)));
  auto& root=context.createElement<Panel>();
  auto& child=root.createElement<Label>("Head");child.setId("head-child");
  CHECK(child.style().foreground==graphics::Color{0,128,0});
  CHECK(child.style().padding.left==20.f);
  REQUIRE(child.style().margin); CHECK(child.style().margin->left==7.f); CHECK(child.style().margin->top==5.f);
  CHECK_THROWS(declarative::inlineStyleSource(css));
  for(auto invalid:{"@layer a{@import 'remote.css';}",
      "@property --x{syntax:\"*\";inherits:false;initial-value:u/**/rl(x);}",
      "@layerx a{Label{color:red}}","@property-x --x{syntax:\"*\";inherits:false;}",
      "@property --x{syntax:\"*\";inherits:false;initial-value:image-set(\"remote.png\" 1x);}"}){
    CHECK_THROWS(makeHead(document::Style(invalid)));
  }
}

TEST_CASE("SDL media CSS activates on raw viewport resize and recomputes registered defaults","[css]") {
  using namespace ui;
  Context c;
  c.setViewportMetrics({{800,600},{80,0,80,0}});
  auto& root=c.createElement<Panel>();
  auto& child=root.createElement<Panel>();child.setId("media");
  auto& rich=root.createElement<P>();rich.setId("media-rich");
  rich.setRichText(core::RichText::mark(core::InlineTag::Span,core::RichText::text("Responsive")));
  c.setStyleSheet(R"CSS(
    @media (width >= 700px) {
      @layer high,low;
      @property --media-size {syntax:"<length>";inherits:false;initial-value:80px}
      #media {border-radius:8px;} #media-rich Span {font-size:23px;color:red;}
      Panel#media::before {content:"";width:12px;height:7px;background-color:green;}
    }
    @layer low{#media{color:red}} @layer high{#media{color:blue}}
    @media (width < 700px) {
      @property --media-size {syntax:"<length>";inherits:false;initial-value:30px}
      #media {border-radius:3px;} #media-rich Span {font-size:17px;color:blue;}
    }
    #media {width:var(--media-size);height:40px}
  )CSS");
  auto painted=[&](float size,core::InlineColor color){
    graphics::DisplayList paints;graphics::Canvas canvas(paints);c.paint(canvas);
    return std::ranges::any_of(paints.commands(),[&](const auto& command){
      auto glyph=std::get_if<graphics::DrawGlyphRun>(&command);
      return glyph&&glyph->run.foreground==color&&glyph->run.fontSize==size;
    });
  };
  c.layout();
  CHECK(child.style().width==80.f);
  CHECK(child.style().foreground==graphics::Color{255,0,0});
  CHECK(child.style().radius==8.f);
  CHECK(child.style().generatedText[0].width==12.f);
  CHECK(painted(23.f,{255,0,0,255}));
  c.setViewportMetrics({{600,800},{0,0,0,0}});c.layout();
  CHECK(child.style().width==30.f);
  CHECK(child.style().foreground==graphics::Color{0,0,255});
  CHECK(child.style().radius==3.f);
  CHECK_FALSE(child.style().generatedText[0].present);
  CHECK(painted(17.f,{0,0,255,255}));
  c.setViewportMetrics({{800,600},{80,0,80,0}});c.layout();
  CHECK(child.style().width==80.f);
  CHECK(child.style().foreground==graphics::Color{255,0,0});
}

TEST_CASE("Media and supports-resolved packaged font aliases follow active leaf ordinals on resize","[css]") {
  using namespace ui;
  Context c;
  c.setStyleLoader([](const std::string&) {
    auto parsed=css::parse(R"CSS(
      @supports (display:grid) {
        @font-face {invalid:bad}
      }
      @supports (color:red) {
        @media (width >= 700px) {
          @font-face {font-family:Alias;src:url(wide.ttf)}
        }
        @media (width < 700px) {
          @font-face {font-family:Alias;src:url(narrow.ttf)}
        }
      }
      Label{font-family:Alias}
    )CSS");
    REQUIRE(parsed);
    Context::StyleSource source{std::make_shared<css::Stylesheet>(std::move(*parsed))};
    auto supports=css::compileSupportsSelection(*source.sheet,detail::sdlSupportsEnvironment());
    css::LayerRegistry all;auto rules=all.appendAllMedia(*source.sheet,supports);
    for(const auto& rule:rules)if(rule.rule->name=="font-face")
      source.fontFaces.push_back({rule.sourceOrdinal,"Alias",false,false});
    REQUIRE(source.fontFaces.size()==2);
    CHECK(source.fontFaces[0].layerOrdinal==1);CHECK(source.fontFaces[1].layerOrdinal==2);
    source.loadFontFace=[](std::size_t i)->std::optional<std::string>{return i==0?"wide":"narrow";};
    return source;
  },{},{});
  c.attachStyleSheet("media");
  auto& root=c.createElement<Panel>();auto& label=root.createElement<Label>("Media font");
  c.resize({800,600});CHECK(label.style().font.family=="wide");
  c.resize({600,800});CHECK(label.style().font.family=="narrow");
  c.resize({800,600});CHECK(label.style().font.family=="wide");
}

TEST_CASE("SDL density media queries follow logical display scale and system preference is not a forced theme","[css]") {
  using namespace ui;
  Context c;
  c.setTheme(std::make_shared<MaterialTheme>("dark"));
  c.setViewportMetrics({{800,600},{},1});
  auto& root=c.createElement<Panel>();
  auto& target=root.createElement<Panel>();target.setId("preferences");
  c.setStyleSheet(R"CSS(
    @property --dpi {syntax:"<length>";inherits:false;initial-value:11px}
    @media (min-resolution:2dppx){
      @property --dpi {syntax:"<length>";inherits:false;initial-value:22px}
      #preferences {padding:8px;}
    }
    @media (prefers-color-scheme:light){#preferences{color:green}}
    @media (prefers-color-scheme:dark){#preferences{color:red}}
    #preferences {width:var(--dpi);height:30px}
  )CSS");
  CHECK(target.style().width==11.f);
  CHECK(target.style().foreground==graphics::Color{0,128,0});
  c.setViewportMetrics({{800,600},{},2});c.layout();
  CHECK(target.style().width==22.f);
  CHECK(target.style().padding.left==8.f);
  CHECK(target.style().foreground==graphics::Color{0,128,0});
  c.setTheme(std::make_shared<MaterialTheme>("light"));
  CHECK(target.style().foreground==graphics::Color{0,128,0});
  c.setViewportMetrics({{800,600},{},1});c.layout();
  CHECK(target.style().width==11.f);
}

TEST_CASE("SDL host reduced motion recascades ordinary, generated, rich and registered styles","[css]") {
  using namespace ui;
  Context c;
  c.resize({800,600});
  auto& root=c.createElement<Panel>();
  auto& target=root.createElement<Panel>();target.setId("motion");
  auto& rich=root.createElement<P>();rich.setId("motion-rich");
  rich.setRichText(core::RichText::mark(core::InlineTag::Span,core::RichText::text("Motion")));
  c.setStyleSheet(R"CSS(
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
  )CSS");
  auto painted=[&](float size,core::InlineColor color){
    graphics::DisplayList paints;graphics::Canvas canvas(paints);c.paint(canvas);
    return std::ranges::any_of(paints.commands(),[&](const auto& command){
      auto glyph=std::get_if<graphics::DrawGlyphRun>(&command);
      return glyph&&glyph->run.foreground==color&&glyph->run.fontSize==size;
    });
  };
  c.layout();
  // Unknown is neither no-preference nor reduce, even under negation.
  CHECK(target.style().width==13.f);CHECK(target.style().padding.left==0.f);
  CHECK(target.style().foreground==graphics::Color{0,0,255});
  CHECK_FALSE(target.style().generatedText[0].present);
  c.setHostReducedMotion(false);CHECK(c.needsLayout());c.layout();
  CHECK(target.style().width==27.f);CHECK(target.style().padding.left==3.f);
  CHECK(painted(17.f,{0,0,255,255}));
  c.setHostReducedMotion(false);CHECK_FALSE(c.needsLayout());CHECK_FALSE(c.needsRedraw());
  c.setHostReducedMotion(true);CHECK(c.needsLayout());c.layout();
  CHECK(target.style().width==39.f);CHECK(target.style().padding.left==8.f);
  CHECK(target.style().foreground==graphics::Color{255,0,0});
  CHECK(target.style().generatedText[0].width==12.f);
  CHECK(painted(23.f,{255,0,0,255}));
  c.setHostReducedMotion(true);CHECK_FALSE(c.needsLayout());CHECK_FALSE(c.needsRedraw());
  c.setHostReducedMotion(false);c.layout();
  CHECK(target.style().width==27.f);CHECK(target.style().foreground==graphics::Color{0,0,255});
  CHECK_FALSE(target.style().generatedText[0].present);
  c.setHostReducedMotion(std::nullopt);c.layout();
  CHECK(target.style().width==13.f);CHECK(target.style().padding.left==0.f);
}

TEST_CASE("Reduced-motion media conditions activate the correct packaged font aliases","[css]") {
  using namespace ui;
  Context c;
  c.setStyleLoader([](const std::string&) {
    auto parsed=css::parse(R"CSS(
      @media (prefers-reduced-motion:reduce) {@font-face{font-family:Alias;src:url(reduced.ttf)}}
      @media (prefers-reduced-motion:no-preference) {@font-face{font-family:Alias;src:url(normal.ttf)}}
      Label{font-family:Alias}
    )CSS");
    REQUIRE(parsed);
    Context::StyleSource source{std::make_shared<css::Stylesheet>(std::move(*parsed))};
    auto supports=css::compileSupportsSelection(*source.sheet,detail::sdlSupportsEnvironment());
    css::LayerRegistry all;for(const auto& rule:all.appendAllMedia(*source.sheet,supports))
      if(rule.rule->name=="font-face")source.fontFaces.push_back({rule.sourceOrdinal,"Alias",false,false});
    REQUIRE(source.fontFaces.size()==2);
    source.loadFontFace=[](std::size_t i)->std::optional<std::string>{return i==0?"reduced":"normal";};
    return source;
  },{},{});
  c.attachStyleSheet("motion");
  auto& label=c.createElement<Panel>().createElement<Label>("Motion");
  c.setHostReducedMotion(false);CHECK(label.style().font.family=="normal");
  c.setHostReducedMotion(true);CHECK(label.style().font.family=="reduced");
  c.setHostReducedMotion(std::nullopt);
  CHECK(label.style().font.family!="reduced");CHECK(label.style().font.family!="normal");
}

TEST_CASE("Host input media snapshots recascade for mixed pointing devices at the same viewport","[css]") {
  using namespace ui;using P=css::MediaPointer;
  Context c;c.resize({800,600});
  auto& root=c.createElement<Panel>();
  auto& target=root.createElement<Panel>();target.setId("input-media");
  auto& rich=root.createElement<ui::P>();rich.setId("input-rich");
  rich.setRichText(core::RichText::mark(core::InlineTag::Span,core::RichText::text("Pointer")));
  c.setStyleSheet(R"CSS(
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
  )CSS");
  auto painted=[&](float size,core::InlineColor color){
    graphics::DisplayList paints;graphics::Canvas canvas(paints);c.paint(canvas);
    return std::ranges::any_of(paints.commands(),[&](const auto& command){
      auto glyph=std::get_if<graphics::DrawGlyphRun>(&command);
      return glyph&&glyph->run.foreground==color&&glyph->run.fontSize==size;
    });
  };
  c.layout();CHECK(target.style().width==13.f);CHECK(target.style().padding.left==0.f);
  css::MediaInputCapabilities mixed{.primaryPointer=P::Coarse,.primaryHover=false,.anyCoarse=true,.anyFine=true,.anyHover=true};
  c.setHostInputCapabilities(mixed);CHECK(c.needsLayout());c.layout();
  CHECK(target.style().width==27.f);CHECK(target.style().padding.left==8.f);
  CHECK(target.style().foreground==graphics::Color{255,0,0});CHECK(target.style().generatedText[0].width==12.f);
  CHECK(painted(17.f,{0,0,255,255}));
  c.setHostInputCapabilities(mixed);CHECK_FALSE(c.needsLayout());CHECK_FALSE(c.needsRedraw());
  c.setHostInputCapabilities({.primaryPointer=P::Fine,.primaryHover=true,.anyCoarse=false,.anyFine=true,.anyHover=true});c.layout();
  CHECK(target.style().width==39.f);CHECK(target.style().foreground==graphics::Color{0,0,255});
  CHECK_FALSE(target.style().generatedText[0].present);CHECK(painted(23.f,{255,0,0,255}));
  c.setHostInputCapabilities({.anyCoarse=false,.anyFine=false});c.layout();
  CHECK(target.style().width==13.f);CHECK(target.style().padding.left==3.f);
  CHECK(painted(17.f,{0,0,255,255}));
  c.setHostInputCapabilities({});c.layout();
  CHECK(target.style().width==13.f);CHECK(target.style().padding.left==0.f);
}

TEST_CASE("Pointer media snapshots activate the correct packaged font aliases","[css]") {
  using namespace ui;
  Context c;
  c.setStyleLoader([](const std::string&) {
    auto parsed=css::parse(R"CSS(
      @media (pointer:coarse) {@font-face{font-family:Alias;src:url(coarse.ttf)}}
      @media (pointer:fine) {@font-face{font-family:Alias;src:url(fine.ttf)}}
      Label{font-family:Alias}
    )CSS");
    REQUIRE(parsed);
    Context::StyleSource source{std::make_shared<css::Stylesheet>(std::move(*parsed))};
    auto supports=css::compileSupportsSelection(*source.sheet,detail::sdlSupportsEnvironment());
    css::LayerRegistry all;for(const auto& rule:all.appendAllMedia(*source.sheet,supports))
      if(rule.rule->name=="font-face")source.fontFaces.push_back({rule.sourceOrdinal,"Alias",false,false});
    REQUIRE(source.fontFaces.size()==2);
    source.loadFontFace=[](std::size_t i)->std::optional<std::string>{return i==0?"coarse":"fine";};
    return source;
  },{},{});
  c.attachStyleSheet("pointer");
  auto& label=c.createElement<Panel>().createElement<Label>("Pointer");
  c.setHostInputCapabilities({.primaryPointer=css::MediaPointer::Coarse});CHECK(label.style().font.family=="coarse");
  c.setHostInputCapabilities({.primaryPointer=css::MediaPointer::Fine});CHECK(label.style().font.family=="fine");
  c.setHostInputCapabilities({});CHECK(label.style().font.family!="coarse");CHECK(label.style().font.family!="fine");
}

TEST_CASE("Host output capabilities recascade at a fixed viewport without inventing unknown facts","[css]") {
  using namespace ui;using Output=css::MediaOutputCapabilities;
  Context c;c.resize({800,600});
  auto& root=c.createElement<Panel>();
  auto& target=root.createElement<Panel>();target.setId("out");
  auto& rich=root.createElement<P>();rich.setId("out-rich");
  rich.setRichText(core::RichText::mark(core::InlineTag::Span,core::RichText::text("Output")));
  c.setStyleSheet(R"CSS(
    @property --output-size{syntax:"<length>";inherits:false;initial-value:13px}
    #out{width:var(--output-size);height:40px}
    @media (color >= 8) {
      @property --output-size{syntax:"<length>";inherits:false;initial-value:39px}
      @layer high,low;
      Panel#out::before{content:"";width:12px;height:7px;background-color:green}
      #out-rich Span{font-size:23px;color:red}
    }
    @layer low{#out{color:red}} @layer high{#out{color:blue}}
    @media (monochrome > 0) {
      @property --output-size{syntax:"<length>";inherits:false;initial-value:27px}
      #out-rich Span{font-size:17px;color:blue}
    }
    @media (color-index >= 256){#out{padding:9px}}
    @media (color-index:0){#out{padding:3px}}
    @media not (color){#out{margin-top:5px}}
  )CSS");
  auto painted=[&](float size,core::InlineColor color){
    graphics::DisplayList paints;graphics::Canvas canvas(paints);c.paint(canvas);
    return std::ranges::any_of(paints.commands(),[&](const auto& command){
      const auto* glyph=std::get_if<graphics::DrawGlyphRun>(&command);
      return glyph&&glyph->run.foreground==color&&glyph->run.fontSize==size;
    });
  };
  c.layout();CHECK(target.style().width==13.f);CHECK(target.style().padding.left==0.f);
  CHECK_FALSE(target.style().generatedText[0].present);
  CHECK(target.style().foreground==graphics::Color{0,0,255});
  Output normal{8,0,0};c.setHostOutputCapabilities(normal);CHECK(c.needsLayout());c.layout();
  CHECK(target.style().width==39.f);CHECK(target.style().padding.left==3.f);
  CHECK(target.style().foreground==graphics::Color{255,0,0});CHECK(target.style().generatedText[0].width==12.f);
  CHECK(painted(23,{255,0,0,255}));
  c.setHostOutputCapabilities(normal);CHECK_FALSE(c.needsLayout());CHECK_FALSE(c.needsRedraw());
  c.setHostOutputCapabilities({.colorBits=0,.monochromeBits=4,.colorIndexEntries=0});c.layout();
  CHECK(target.style().width==27.f);CHECK(target.style().padding.left==3.f);
  REQUIRE(target.style().margin);CHECK(target.style().margin->top==5.f);
  CHECK(target.style().foreground==graphics::Color{0,0,255});CHECK_FALSE(target.style().generatedText[0].present);
  CHECK(painted(17,{0,0,255,255}));
  c.setHostOutputCapabilities({.colorBits=2,.colorIndexEntries=256});c.layout();
  CHECK(target.style().width==13.f);CHECK(target.style().padding.left==9.f);
  c.setHostOutputCapabilities({});c.layout();
  CHECK(target.style().width==13.f);CHECK(target.style().padding.left==0.f);
  CHECK_FALSE(target.style().generatedText[0].present);
  CHECK(c.viewportMetrics().size==Size{800,600});
}

TEST_CASE("Output media capabilities activate conditional packaged font aliases","[css]") {
  using namespace ui;
  Context c;
  c.setStyleLoader([](const std::string&) {
    auto parsed=css::parse(R"CSS(
      @media (color >= 8) {@font-face{font-family:Alias;src:url(color.ttf)}}
      @media (monochrome) {@font-face{font-family:Alias;src:url(mono.ttf)}}
      Label{font-family:Alias}
    )CSS");
    REQUIRE(parsed);
    Context::StyleSource source{std::make_shared<css::Stylesheet>(std::move(*parsed))};
    auto supports=css::compileSupportsSelection(*source.sheet,detail::sdlSupportsEnvironment());
    css::LayerRegistry all;for(const auto& rule:all.appendAllMedia(*source.sheet,supports))
      if(rule.rule->name=="font-face")source.fontFaces.push_back({rule.sourceOrdinal,"Alias",false,false});
    REQUIRE(source.fontFaces.size()==2);
    source.loadFontFace=[](std::size_t i)->std::optional<std::string>{return i==0?"color":"mono";};
    return source;
  },{},{});
  c.attachStyleSheet("output");
  auto& label=c.createElement<Panel>().createElement<Label>("Output");
  c.setHostOutputCapabilities({8,0,0});CHECK(label.style().font.family=="color");
  c.setHostOutputCapabilities({0,4,0});CHECK(label.style().font.family=="mono");
  c.setHostOutputCapabilities({});CHECK(label.style().font.family!="color");CHECK(label.style().font.family!="mono");
}

TEST_CASE("Host accessibility preferences recascade contrast and transparency at a fixed viewport","[css]") {
  using namespace ui;using Contrast=css::MediaContrast;
  Context c;c.resize({800,600});
  auto& root=c.createElement<Panel>();
  auto& target=root.createElement<Panel>();target.setId("a11y");
  auto& rich=root.createElement<P>();rich.setId("a11y-rich");
  rich.setRichText(core::RichText::mark(core::InlineTag::Span,core::RichText::text("Contrast")));
  c.setStyleSheet(R"CSS(
    @property --a11y-size {syntax:"<length>";inherits:false;initial-value:13px}
    #a11y {width:var(--a11y-size);height:40px}
    @media (forced-colors:none) {#a11y{margin-top:5px}}
    @media (forced-colors:active) {#a11y{margin-top:99px}}
    @media (prefers-contrast:no-preference) {@property --a11y-size{syntax:"<length>";inherits:false;initial-value:27px}}
    @media (prefers-contrast:more) {@property --a11y-size{syntax:"<length>";inherits:false;initial-value:39px}}
    @media (prefers-contrast:less) {@property --a11y-size{syntax:"<length>";inherits:false;initial-value:31px}}
    @media (prefers-contrast:custom) {@property --a11y-size{syntax:"<length>";inherits:false;initial-value:45px}}
    @media (prefers-contrast:more) and (prefers-reduced-transparency:reduce) {
      @layer high,low;
      Panel#a11y::before {content:"";width:12px;height:7px;background-color:green}
    }
    @layer low{#a11y{color:red}} @layer high{#a11y{color:blue}}
    @media (prefers-reduced-transparency:reduce) {#a11y{padding:8px} #a11y-rich Span{font-size:23px;color:red}}
    @media (prefers-reduced-transparency:no-preference) {#a11y-rich Span{font-size:17px;color:blue}}
    @media not (prefers-reduced-transparency) {#a11y{padding:3px}}
  )CSS");
  auto painted=[&](float size,core::InlineColor color){
    graphics::DisplayList paints;graphics::Canvas canvas(paints);c.paint(canvas);
    return std::ranges::any_of(paints.commands(),[&](const auto& command){
      auto glyph=std::get_if<graphics::DrawGlyphRun>(&command);
      return glyph&&glyph->run.foreground==color&&glyph->run.fontSize==size;
    });
  };
  c.layout();CHECK(target.style().width==13.f);CHECK(target.style().padding.left==0.f);
  css::MediaAccessibilityPreferences normal{.contrast=Contrast::NoPreference,.reducedTransparency=false};
  c.setHostAccessibilityPreferences(normal);CHECK(c.needsLayout());c.layout();
  CHECK(target.style().width==27.f);CHECK(target.style().padding.left==3.f);
  CHECK(painted(17.f,{0,0,255,255}));
  c.setHostAccessibilityPreferences(normal);CHECK_FALSE(c.needsLayout());CHECK_FALSE(c.needsRedraw());
  css::MediaAccessibilityPreferences accessible{.contrast=Contrast::More,.reducedTransparency=true};
  c.setHostAccessibilityPreferences(accessible);c.layout();
  CHECK(target.style().width==39.f);CHECK(target.style().padding.left==8.f);
  REQUIRE(target.style().margin.has_value());CHECK(target.style().margin->top==5.f); // high contrast is not a forced palette
  CHECK(target.style().foreground==graphics::Color{255,0,0});CHECK(target.style().generatedText[0].width==12.f);
  CHECK(painted(23.f,{255,0,0,255}));
  c.setHostAccessibilityPreferences(accessible);CHECK_FALSE(c.needsLayout());CHECK_FALSE(c.needsRedraw());
  c.setHostAccessibilityPreferences({.contrast=Contrast::Less,.reducedTransparency=false});c.layout();
  CHECK(target.style().width==31.f);CHECK(target.style().foreground==graphics::Color{0,0,255});
  CHECK_FALSE(target.style().generatedText[0].present);CHECK(target.style().padding.left==3.f);
  c.setHostAccessibilityPreferences({.contrast=Contrast::Custom});c.layout();
  CHECK(target.style().width==45.f);CHECK(target.style().padding.left==0.f);
  c.setHostAccessibilityPreferences({.reducedTransparency=true});c.layout();
  CHECK(target.style().width==13.f);CHECK(target.style().padding.left==8.f);
  c.setHostAccessibilityPreferences({});c.layout();
  CHECK(target.style().width==13.f);CHECK(target.style().padding.left==0.f);
}

TEST_CASE("Accessibility media preferences activate correct packaged font aliases","[css]") {
  using namespace ui;
  Context c;
  c.setStyleLoader([](const std::string&) {
    auto parsed=css::parse(R"CSS(
      @media (prefers-contrast:more) {@font-face{font-family:Alias;src:url(contrast.ttf)}}
      @media (prefers-contrast:less) and (prefers-reduced-transparency:reduce) {@font-face{font-family:Alias;src:url(clear.ttf)}}
      Label{font-family:Alias}
    )CSS");
    REQUIRE(parsed);
    Context::StyleSource source{std::make_shared<css::Stylesheet>(std::move(*parsed))};
    auto supports=css::compileSupportsSelection(*source.sheet,detail::sdlSupportsEnvironment());
    css::LayerRegistry all;for(const auto& rule:all.appendAllMedia(*source.sheet,supports))
      if(rule.rule->name=="font-face")source.fontFaces.push_back({rule.sourceOrdinal,"Alias",false,false});
    REQUIRE(source.fontFaces.size()==2);
    source.loadFontFace=[](std::size_t i)->std::optional<std::string>{return i==0?"contrast":"clear";};
    return source;
  },{},{});
  c.attachStyleSheet("a11y");
  auto& label=c.createElement<Panel>().createElement<Label>("Contrast");
  c.setHostAccessibilityPreferences({.contrast=css::MediaContrast::More});CHECK(label.style().font.family=="contrast");
  c.setHostAccessibilityPreferences({.contrast=css::MediaContrast::Less,.reducedTransparency=true});CHECK(label.style().font.family=="clear");
  c.setHostAccessibilityPreferences({});
  CHECK(label.style().font.family!="contrast");CHECK(label.style().font.family!="clear");
}

TEST_CASE("Resource-free runtime media groups in Head and scoped Style recascade on resize","[css]") {
  using namespace ui;
  Context c;
  const auto head=document::makeHead(document::Style(R"CSS(
    Label {color:black}
    @media (width >= 700px) {
      @property --head-media {syntax:"<length>";inherits:false;initial-value:28px}
    }
    @media (width < 700px) {
      @property --head-media {syntax:"<length>";inherits:false;initial-value:14px}
    }
    #head-child{width:var(--head-media);height:30px}
  )CSS"));
  c.setHead(head);
  c.resize({800,600});
  auto& root=c.createElement<Panel>();
  auto& headChild=root.createElement<Panel>();headChild.setId("head-child");
  auto& scope=root.createElement<Panel>();
  auto& inside=scope.createElement<Label>("inside");
  auto& outside=root.createElement<Label>("outside");
  const auto runtime=R"CSS(
    @media (width >= 700px) { :scope{padding:9px; & > Label {color:red}}}
    @media (width < 700px) { :scope{padding:3px; & > Label {color:blue}}}
  )CSS";
  scope.setStyleScope({declarative::inlineStyleSource(runtime)});
  c.layout();
  CHECK(headChild.style().width==28.f);CHECK(scope.style().padding.left==9.f);
  CHECK(inside.style().foreground==graphics::Color{255,0,0});CHECK(outside.style().foreground==graphics::Color{0,0,0});
  c.resize({600,800});c.layout();
  CHECK(headChild.style().width==14.f);CHECK(scope.style().padding.left==3.f);
  CHECK(inside.style().foreground==graphics::Color{0,0,255});CHECK(outside.style().foreground==graphics::Color{0,0,0});
  c.resize({800,600});c.layout();CHECK(headChild.style().width==28.f);
  CHECK(inside.style().foreground==graphics::Color{255,0,0});
  CHECK_THROWS(document::makeHead(document::Style("@media (width>0px){@import 'bad.css';}")));
  CHECK_THROWS(document::makeHead(document::Style("@media (width>0px){Label{background:u/**/rl(x)}}")));
  CHECK_THROWS(document::makeHead(document::Style("@media-x (width>0px){Label{color:red}}")));
  CHECK_THROWS(declarative::inlineStyleSource("@media (width>0px){@property --x{syntax:\"*\";inherits:false}}"));
  CHECK_THROWS(declarative::inlineStyleSource("@media (width>0px){@layer a{Label{color:red}}}"));
}

TEST_CASE("Runtime supports groups apply safe Head and scoped Style feature conditions","[css]") {
  using namespace ui;
  Context c;
  const auto head=document::makeHead(document::Style(R"CSS(
    Label{color:black}
    @supports (ladybyte-unknown-feature:yes) {
      @layer high;
      @property --head-feature{syntax:"<length>";inherits:false;initial-value:99px}
      #head-child{unknown:bad}
    }
    @layer low{#head-child{color:red}} @layer high{#head-child{color:blue}}
    @supports (forced-color-adjust:preserve-parent-color) and selector(Panel) {
      @media (width >= 700px){@property --head-feature{syntax:"<length>";inherits:false;initial-value:28px}}
      @media (width < 700px){@property --head-feature{syntax:"<length>";inherits:false;initial-value:14px}}
    }
    #head-child{width:var(--head-feature,5px);height:30px}
  )CSS"));
  c.setHead(head);c.resize({800,600});
  auto& root=c.createElement<Panel>();
  auto& child=root.createElement<Panel>();child.setId("head-child");
  auto& scope=root.createElement<Panel>();
  auto& inside=scope.createElement<Label>("inside");auto& outside=root.createElement<Label>("outside");
  scope.setStyleScope({declarative::inlineStyleSource(R"CSS(
    @supports (ladybyte-unknown-feature:yes){:scope{padding:99px;Label{color:green}}}
    @SUPPORTS (forced-color-adjust:auto) {
      @media (width >= 700px){:scope{padding:9px;& > Label{color:red}}}
      @media (width < 700px){:scope{padding:3px;& > Label{color:blue}}}
    }
  )CSS")});
  c.layout();CHECK(child.style().width==28.f);CHECK(child.style().foreground==graphics::Color{0,0,255});
  CHECK(scope.style().padding.left==9.f);CHECK(inside.style().foreground==graphics::Color{255,0,0});
  CHECK(outside.style().foreground==graphics::Color{0,0,0});
  c.resize({600,800});c.layout();CHECK(child.style().width==14.f);CHECK(scope.style().padding.left==3.f);
  CHECK(inside.style().foreground==graphics::Color{0,0,255});CHECK(outside.style().foreground==graphics::Color{0,0,0});
  for(auto invalid:{"@supports (ladybyte-unknown-feature:yes){@import 'bad.css';}",
      "@supports (background-image:url(missing.png)){Label{color:red}}",
      "@supports (ladybyte-unknown-feature:yes){Label{background:u/**/rl(x)}}",
      "@supports-x (color:red){Label{color:red}}"}) {
    INFO(invalid);CHECK_THROWS(document::makeHead(document::Style(invalid)));
  }
  CHECK_THROWS(declarative::inlineStyleSource("@supports (ladybyte-unknown-feature:yes){@property --x{syntax:\"*\";inherits:false}}"));
  CHECK_THROWS(declarative::inlineStyleSource("@supports (ladybyte-unknown-feature:yes){@layer a{Label{color:red}}}"));
  CHECK_THROWS(document::validateRuntimeStyle("@supports (color:red){Label{color:red}}",false));
  c.resize({800,600});c.layout();CHECK(child.style().width==28.f);
}

TEST_CASE("SDL feature query callbacks use specified native value and selector grammar", "[css]") {
  using namespace ui;
  auto env=detail::sdlSupportsEnvironment();
  const std::pair<std::string_view,bool> cases[]={
    {"(color: red)",true},{"(COLOR: oklch(60% .1 40))",true},
    {"(width:calc(100% - 2rem))",true},{"(width:2ch)",true},
    {"(padding-inline:1em 2em)",true},{"(font-weight:bold)",true},
    {"(font-weight:500)",false},{"(font-family:\"Inter\")",true},
    {"(font-family:Open Sans)",true},{"(font-family:123px)",false},
    {"(font-family:Inter, serif)",false},{"(font-family: inherit serif)",false},
    {"(color: var(--missing))",true},{"(color:var())",false},
    {"(width:env(safe-area-inset-left,2px))",true},{"(width:env())",false},
    {"(--Case:)",true},{"(--Case:var(--other))",true},{"(--Case:var())",false},
    {"(--Case\\:suffix: value)",true},{"(unknown:var(--missing))",false},
    {"(color:revert-layer)",true},{"(all:inherit)",true},{"(all:bogus)",false},
    {"(forced-color-adjust:auto)",true},{"(forced-color-adjust:none)",true},
    {"(FORCED-COLOR-ADJUST:PRESERVE-PARENT-COLOR)",true},
    {"(forced-color-adjust:inherit)",true},{"(forced-color-adjust:INITIAL)",true},
    {"(forced-color-adjust:unset)",true},{"(forced-color-adjust:revert)",true},
    {"(forced-color-adjust:revert-layer)",true},{"(forced-color-adjust:auto!important)",true},
    {"(forced-color-adjust:var(--mode))",true},{"(forced-color-adjust:var(--mode, none))",true},
    {"(forced-color-adjust:env(safe-area-inset-left, none))",true},
    {"(forced-color-adjust:)",false},{"(forced-color-adjust:bogus)",false},
    {"(forced-color-adjust:auto none)",false},{"(forced-color-adjust:inherit none)",false},
    {"(forced-color-adjust:42)",false},{"(forced-color-adjust:auto())",false},
    {"(forced-color-adjust:\"none\")",false},{"(forced-color-adjust:var())",false},
    {"(forced-color-adjust:env())",false},{"not (forced-color-adjust:bogus)",true},
    {"(forced-color-adjust:none) and selector(Panel)",true},
    {"(forced-color-adjust:none) and selector(Missing)",false},

    {"(display:grid)",false},{"(color:not-a-color)",false},
    {"(background-image:url(unknown.png))",true},{"(background-image:linear-gradient(red,blue))",false},
    {"(overflow:auto)",true},{"(overflow:visible)",false},
    {"(scrollbar-width:thin)",true},{"(scrollbar-width:20px)",false},
    {"(transition-duration:2s)",true},{"(transition-duration:-2s)",false},
    {"(transition-property:width, height)",false},
    {"selector(Panel > Label.active)",true},{"selector(Panel:has(> Label))",true},
    {"selector(:is(Label,Button))",true},{"selector(:is(Label,:unknown))",false},
    {"selector(:where(Label,:is(Button,:unknown)))",false},
    {"selector(:nth-child(2 of :is(Label,:unknown)))",false},
    {"selector(Label,Button)",false},{"selector(UnknownWidget)",false},
    {"selector(Panel:dir(rtl))",true},{"selector(Panel:dir(other))",false},
    {"selector(TextInput::placeholder)",true},{"selector(Label::placeholder)",false},
    {"selector(Panel::before)",true},{"selector(Strong::before)",false},
    {"not ((display:grid) or selector(:unknown))",true},
  };
  for(auto [query,want]:cases){CAPTURE(query);CHECK(css::matchesSupportsCondition(query,env)==want);}
  // Normal styling retains forgiving selector-list behavior.
  CHECK(detail::parseSelector(":is(Label,:unknown)").arms.size()==1);
  // A real native style with supported values still projects dimensions.
  Context context;
  auto& root=context.createElement<Panel>();
  auto& label=root.createElement<Label>("Feature query");label.setId("feature-query");
  context.setStyleSheet("#feature-query{width:24px;color:red}");
  context.resize({320,200});context.layout();
  CHECK(label.style().foreground==(graphics::Color{255,0,0}));
  CHECK(label.bounds().width==24.f);
}

TEST_CASE("Native supports groups activate actual styles and skip unsupported resources","[css]") {
  using namespace ui;
  Context c;
  auto& root=c.createElement<Panel>();auto& target=root.createElement<Panel>();
  target.setId("target");
  auto& label=root.createElement<P>();label.setId("supports-rich");
  label.setRichText(core::RichText::mark(core::InlineTag::Span,core::RichText::text("Rich")));
  c.setStyleSheet(R"CSS(
    @supports (display:grid) {
      @layer high;
      @layer wrong,also-wrong {UnknownWidget{unknown-prop:garbage}}
      @property --future {syntax:"<transform-list>";inherits:false;initial-value:translateX(0px)}
      #target {background-image:linear-gradient(red,blue);display:grid}
    }
    @layer low{#target{color:red}} @layer high{#target{color:blue}}
    @supports (color:red) and selector(Panel > Label) {
      @media (width >= 700px) {
        @property --supported-size{syntax:"<length>";inherits:false;initial-value:21px}
        #target{padding:9px}
        #target::before {content:"Active";color:orange}
        #supports-rich Span {color:green;font-size:23px}
      }
    }
    @supports selector(:is(Label,:unknown)){#target{unsupported:yes}}
    #supports-rich Span{font-size:17px;}
    @supports (color:red){@media (width >= 700px){#supports-rich Span{font-size:23px;}}}
    @supports not (display:grid) {#target{width:var(--supported-size,15px);height:30px}}
  )CSS");
  auto painted=[&](float size,core::InlineColor color){
    graphics::DisplayList paints;graphics::Canvas canvas(paints);c.paint(canvas);
    return std::ranges::any_of(paints.commands(),[&](const auto& command){
      auto glyph=std::get_if<graphics::DrawGlyphRun>(&command);
      return glyph&&glyph->run.foreground==color&&glyph->run.fontSize==size;
    });
  };
  c.resize({800,600});c.layout();
  CHECK(target.style().foreground==graphics::Color{0,0,255});
  CHECK(target.style().width==21.f);CHECK(target.style().padding.left==9.f);
  CHECK(target.style().generatedText[0].text=="Active");
  CHECK(painted(23.f,{0,128,0,255}));
  c.resize({600,800});c.layout();
  CHECK(target.style().foreground==graphics::Color{0,0,255});
  CHECK(target.style().width==15.f);CHECK(target.style().padding.left!=9.f);
  CHECK_FALSE(target.style().generatedText[0].present);
  CHECK_FALSE(painted(23.f,{0,128,0,255}));
  c.resize({800,600});c.layout();CHECK(target.style().width==21.f);
  // A true query must not bypass normal declaration validation.
  CHECK_THROWS(c.setStyleSheet("@supports (color:red){Panel{unknown-prop:garbage}}"));
  CHECK(target.style().width==21.f);
}

TEST_CASE("Renderer and output color capabilities independently recascade at a fixed viewport","[css]") {
  using namespace ui;using A=css::MediaColorCapabilities;using O=css::MediaOutputCapabilities;
  Context c;c.resize({800,600});
  auto& root=c.createElement<Panel>();auto& p=root.createElement<Panel>();p.setId("gamut");
  auto& rich=root.createElement<P>();rich.setId("range-rich");
  rich.setRichText(core::RichText::mark(core::InlineTag::Span,core::RichText::text("Range")));
  c.setStyleSheet(R"CSS(
    @property --gsize{syntax:"<length>";inherits:false;initial-value:13px}
    #gamut{width:var(--gsize);height:17px}
    @media (color-gamut:srgb){@property --gsize{syntax:"<length>";inherits:false;initial-value:27px}}
    @media (color-gamut:p3){@property --gsize{syntax:"<length>";inherits:false;initial-value:39px}}
    @media (color-gamut:rec2020){@property --gsize{syntax:"<length>";inherits:false;initial-value:51px}}
    @media (dynamic-range:standard){#gamut{padding:3px}}
    @media (dynamic-range:high){
      #gamut{padding:9px} Panel#gamut::before{content:"";width:12px;height:7px;background-color:green}
      #range-rich Span{font-size:23px;color:red}
    }
    @media not (dynamic-range:high){#range-rich Span{font-size:17px;color:blue}}
  )CSS");
  auto painted=[&](float size,core::InlineColor color){
    graphics::DisplayList list;graphics::Canvas canvas(list);c.paint(canvas);
    return std::ranges::any_of(list.commands(),[&](const auto& command){
      auto* run=std::get_if<graphics::DrawGlyphRun>(&command);
      return run&&run->run.foreground==color&&run->run.fontSize==size;
    });
  };
  O wide{.visual={.rec2020=true,.highRange=true}};
  A sdr{.srgb=true,.p3=false,.standardRange=true,.highRange=false};
  A hdr{.rec2020=true,.highRange=true};
  c.layout();CHECK(p.style().width==13.f);CHECK(p.style().padding.left==0.f);
  c.setHostOutputCapabilities(wide);c.layout();CHECK(p.style().width==13.f);
  c.setRendererColorCapabilities(sdr);c.layout();
  CHECK(p.style().width==27.f);CHECK(p.style().padding.left==3.f);
  CHECK_FALSE(p.style().generatedText[0].present);CHECK(painted(17,{0,0,255,255}));
  c.setRendererColorCapabilities(sdr);CHECK_FALSE(c.needsLayout());CHECK_FALSE(c.needsRedraw());
  c.setRendererColorCapabilities(hdr);CHECK(c.needsLayout());c.layout();
  CHECK(p.style().width==51.f);CHECK(p.style().padding.left==9.f);
  CHECK(p.style().generatedText[0].present);CHECK(painted(23,{255,0,0,255}));
  c.setHostOutputCapabilities({.visual={.p3=true,.rec2020=false,.standardRange=true,.highRange=false}});c.layout();
  CHECK(p.style().width==39.f);CHECK(p.style().padding.left==3.f);CHECK_FALSE(p.style().generatedText[0].present);CHECK(painted(17,{0,0,255,255}));
  c.setHostOutputCapabilities({});c.layout();
  CHECK(p.style().width==13.f);CHECK(p.style().padding.left==0.f);
  CHECK(c.viewportMetrics().size==Size{800,600});
}

TEST_CASE("Video media changes recascade independently of graphics at fixed viewport","[css]") {
  using namespace ui;using V=css::MediaVideoPlane;using A=css::MediaColorCapabilities;
  Context c;c.resize({800,600});
  auto& p=c.createElement<Panel>();p.setId("video");
  c.setStyleSheet(R"CSS(
    @property --vsize{syntax:"<length>";inherits:false;initial-value:13px}
    #video{width:var(--vsize);height:17px}
    @media (video-color-gamut:srgb){@property --vsize{syntax:"<length>";inherits:false;initial-value:27px}}
    @media (video-color-gamut:p3){@property --vsize{syntax:"<length>";inherits:false;initial-value:39px}}
    @media (video-dynamic-range:standard){#video{padding:3px}}
    @media (video-dynamic-range:high){#video{padding:9px} Panel#video::before{content:"";width:12px;height:7px;background-color:green}}
    @media (dynamic-range:high){#video{height:91px}}
  )CSS");
  const A sdr{.srgb=true,.p3=false,.standardRange=true,.highRange=false};
  const A hdr{.rec2020=true,.highRange=true};
  c.setRendererColorCapabilities(sdr);c.setHostOutputCapabilities({.visual=hdr});
  c.layout();CHECK(p.style().width==13.f);CHECK(p.style().padding.left==0.f);
  c.setVideoColorCapabilities({V::Independent,hdr,hdr});c.layout();
  CHECK(p.style().width==39.f);CHECK(p.style().padding.left==9.f);
  CHECK(p.style().generatedText[0].present);CHECK(p.style().height==17.f);
  graphics::DisplayList list;graphics::Canvas canvas(list);c.paint(canvas);
  c.setVideoColorCapabilities({V::Independent,hdr,hdr});CHECK_FALSE(c.needsLayout());CHECK_FALSE(c.needsRedraw());
  c.setVideoColorCapabilities({V::Shared});CHECK(c.needsLayout());c.layout();
  CHECK(p.style().width==27.f);CHECK(p.style().padding.left==3.f);CHECK_FALSE(p.style().generatedText[0].present);
  c.setVideoColorCapabilities({});c.layout();CHECK(p.style().width==13.f);CHECK(p.style().padding.left==0.f);
  CHECK(c.viewportMetrics().size==Size{800,600});
}

TEST_CASE("Applied display mode recascades at a fixed viewport","[css]") {
  using namespace ui;using D=css::MediaDisplayMode;
  Context c;c.resize({800,600});
  auto& p=c.createElement<Panel>();p.setId("mode");
  c.setStyleSheet(R"CSS(
    @property --size{syntax:"<length>";inherits:false;initial-value:13px}
    #mode{width:var(--size);height:17px}
    @media (display-mode:standalone){@property --size{syntax:"<length>";inherits:false;initial-value:27px}}
    @media (display-mode:fullscreen){@property --size{syntax:"<length>";inherits:false;initial-value:39px}
      #mode{padding:9px} Panel#mode::before{content:"";width:12px;height:7px;background-color:green}}
    @media (display-mode:browser){#mode{height:91px}}
  )CSS");
  c.layout();CHECK(p.style().width==13.f);CHECK(p.style().padding.left==0.f);
  c.setHostDisplayMode(D::Standalone);c.layout();CHECK(p.style().width==27.f);
  c.setHostDisplayMode(D::Fullscreen);c.layout();CHECK(p.style().width==39.f);
  CHECK(p.style().padding.left==9.f);CHECK(p.style().generatedText[0].present);
  graphics::DisplayList list;graphics::Canvas canvas(list);c.paint(canvas);
  c.setHostDisplayMode(D::Fullscreen);CHECK_FALSE(c.needsLayout());CHECK_FALSE(c.needsRedraw());
  c.setHostDisplayMode(D::Browser);CHECK(c.needsLayout());c.layout();
  CHECK(p.style().width==13.f);CHECK(p.style().height==91.f);CHECK_FALSE(p.style().generatedText[0].present);
  c.setHostDisplayMode({});c.layout();CHECK(p.style().height==17.f);CHECK(p.style().width==13.f);
  CHECK(c.viewportMetrics().size==Size{800,600});
}

TEST_CASE("Update capability recascades independently of motion and viewport","[css]") {
  using namespace ui;using U=css::MediaUpdate;
  Context c;c.resize({800,600});
  auto& p=c.createElement<Panel>();p.setId("update-probe");
  c.setStyleSheet(R"CSS(
    @property --size{syntax:"<length>";inherits:false;initial-value:13px}
    #update-probe{width:var(--size);height:17px}
    @media (update:slow){@property --size{syntax:"<length>";inherits:false;initial-value:27px}}
    @media (update:fast){@property --size{syntax:"<length>";inherits:false;initial-value:39px}
      #update-probe{padding:9px} Panel#update-probe::before{content:"";width:12px;height:7px;background-color:green}}
    @media not (update){#update-probe{height:91px}}
  )CSS");
  c.layout();CHECK(p.style().width==13.f);CHECK(p.style().height==17.f);
  c.setHostUpdateCapability(U::Slow);c.layout();CHECK(p.style().width==27.f);
  c.setHostUpdateCapability(U::Fast);c.layout();CHECK(p.style().width==39.f);
  CHECK(p.style().padding.left==9.f);CHECK(p.style().generatedText[0].present);
  graphics::DisplayList list;graphics::Canvas canvas(list);c.paint(canvas);
  c.setHostUpdateCapability(U::Fast);CHECK_FALSE(c.needsLayout());CHECK_FALSE(c.needsRedraw());
  c.setHostReducedMotion(true);c.layout();CHECK(p.style().width==39.f);
  c.setHostUpdateCapability(U::None);CHECK(c.needsLayout());c.layout();
  CHECK(p.style().width==13.f);CHECK(p.style().height==91.f);CHECK_FALSE(p.style().generatedText[0].present);
  c.setHostUpdateCapability({});c.layout();CHECK(p.style().height==17.f);CHECK(p.style().width==13.f);
  CHECK(c.viewportMetrics().size==Size{800,600});
}

TEST_CASE("Host overflow media changes recascade without authored overflow feedback","[css]") {
  using namespace ui;using B=css::MediaOverflowBlock;using I=css::MediaOverflowInline;
  Context c;c.resize({800,600});
  auto& p=c.createElement<Panel>();p.setId("overflow-probe");
  c.setStyleSheet(R"CSS(
    @property --size{syntax:"<length>";inherits:false;initial-value:13px}
    #overflow-probe{width:var(--size);height:17px}
    @media (overflow-block:scroll){@property --size{syntax:"<length>";inherits:false;initial-value:27px}
      :root{overflow:hidden} Panel#overflow-probe::before{content:"";width:12px;height:7px;background-color:green}}
    @media (overflow-block:paged){@property --size{syntax:"<length>";inherits:false;initial-value:39px}}
    @media (overflow-inline:scroll){#overflow-probe{height:91px}}
    @media not (overflow-inline){#overflow-probe{height:29px}}
  )CSS");
  c.layout();CHECK(p.style().width==13.f);CHECK(p.style().height==17.f);
  c.setHostOverflowCapabilities({B::Scroll,{}});c.layout();
  CHECK(p.style().width==27.f);CHECK(p.style().height==17.f);CHECK(p.style().generatedText[0].present);
  c.setHostOverflowCapabilities({B::Scroll,I::Scroll});c.layout();
  CHECK(p.style().width==27.f);CHECK(p.style().height==91.f);
  graphics::DisplayList list;graphics::Canvas canvas(list);c.paint(canvas);
  c.setHostOverflowCapabilities({B::Scroll,I::Scroll});CHECK_FALSE(c.needsLayout());CHECK_FALSE(c.needsRedraw());
  c.setHostOverflowCapabilities({B::Paged,I::None});c.layout();
  CHECK(p.style().width==39.f);CHECK(p.style().height==29.f);CHECK_FALSE(p.style().generatedText[0].present);
  c.setHostOverflowCapabilities({});c.layout();CHECK(p.style().height==17.f);CHECK(p.style().width==13.f);
  CHECK(c.viewportMetrics().size==Size{800,600});
}

TEST_CASE("Host inverted colors recascades registered and generated styles at fixed viewport","[css]") {
  using namespace ui;
  Context c;c.resize({800,600});
  auto& p=c.createElement<Panel>();p.setId("inversion-probe");
  c.setStyleSheet(R"CSS(
    @property --size{syntax:"<length>";inherits:false;initial-value:13px}
    #inversion-probe{width:var(--size);height:17px}
    @media (inverted-colors:inverted){@property --size{syntax:"<length>";inherits:false;initial-value:27px}
      Panel#inversion-probe::before{content:"";width:12px;height:7px;background-color:green}}
    @media not (inverted-colors){#inversion-probe{height:29px}}
  )CSS");
  c.layout();CHECK(p.style().width==13.f);CHECK(p.style().height==17.f);
  c.setHostInvertedColors(true);c.layout();
  CHECK(p.style().width==27.f);CHECK(p.style().height==17.f);CHECK(p.style().generatedText[0].present);
  graphics::DisplayList list;graphics::Canvas canvas(list);c.paint(canvas);
  c.setHostInvertedColors(true);CHECK_FALSE(c.needsLayout());CHECK_FALSE(c.needsRedraw());
  c.setHostInvertedColors(false);c.layout();
  CHECK(p.style().width==13.f);CHECK(p.style().height==29.f);CHECK_FALSE(p.style().generatedText[0].present);
  c.setHostInvertedColors({});c.layout();CHECK(p.style().height==17.f);CHECK(p.style().width==13.f);
  CHECK(c.viewportMetrics().size==Size{800,600});
}

TEST_CASE("Host environment blending recascades registered and generated styles at fixed viewport","[css]") {
  using namespace ui;using B=css::MediaEnvironmentBlending;
  Context c;c.resize({800,600});
  auto& p=c.createElement<Panel>();p.setId("blend-probe");
  c.setStyleSheet(R"CSS(
    @property --size{syntax:"<length>";inherits:false;initial-value:13px}
    #blend-probe{width:var(--size);height:17px;background-color:transparent}
    @media (environment-blending){#blend-probe{height:29px}}
    @media (environment-blending:opaque){@property --size{syntax:"<length>";inherits:false;initial-value:21px}}
    @media (environment-blending:additive){@property --size{syntax:"<length>";inherits:false;initial-value:27px}
      Panel#blend-probe::before{content:"";width:12px;height:7px;background-color:green}}
    @media (environment-blending:subtractive){@property --size{syntax:"<length>";inherits:false;initial-value:39px}}
  )CSS");
  c.layout();CHECK(p.style().width==13.f);CHECK(p.style().height==17.f);
  c.setHostEnvironmentBlending(B::Opaque);c.layout();CHECK(p.style().width==21.f);CHECK(p.style().height==29.f);
  c.setHostEnvironmentBlending(B::Additive);c.layout();
  CHECK(p.style().width==27.f);CHECK(p.style().height==29.f);CHECK(p.style().generatedText[0].present);
  graphics::DisplayList list;graphics::Canvas canvas(list);c.paint(canvas);
  c.setHostEnvironmentBlending(B::Additive);CHECK_FALSE(c.needsLayout());CHECK_FALSE(c.needsRedraw());
  c.setHostEnvironmentBlending(B::Subtractive);c.layout();
  CHECK(p.style().width==39.f);CHECK(p.style().height==29.f);CHECK_FALSE(p.style().generatedText[0].present);
  c.setHostEnvironmentBlending({});c.layout();CHECK(p.style().height==17.f);CHECK(p.style().width==13.f);
  CHECK(c.viewportMetrics().size==Size{800,600});
}

TEST_CASE("Host nav controls recascade registered and generated styles at fixed viewport","[css]") {
  using namespace ui;using N=css::MediaNavControls;
  Context c;c.resize({800,600});
  auto& p=c.createElement<Panel>();p.setId("nav-probe");
  c.setStyleSheet(R"CSS(
    @property --size{syntax:"<length>";inherits:false;initial-value:13px}
    #nav-probe{width:var(--size);height:17px}
    @media (nav-controls){#nav-probe{height:29px}}
    @media not (nav-controls){#nav-probe{height:19px}}
    @media (nav-controls:none){@property --size{syntax:"<length>";inherits:false;initial-value:21px}}
    @media (nav-controls:back){@property --size{syntax:"<length>";inherits:false;initial-value:27px}
      Panel#nav-probe::before{content:"";width:12px;height:7px;background-color:green}}
  )CSS");
  c.layout();CHECK(p.style().width==13.f);CHECK(p.style().height==17.f);
  c.setHostNavControls(N::None);c.layout();CHECK(p.style().width==21.f);CHECK(p.style().height==19.f);
  c.setHostNavControls(N::Back);c.layout();CHECK(p.style().width==27.f);CHECK(p.style().height==29.f);CHECK(p.style().generatedText[0].present);
  graphics::DisplayList list;graphics::Canvas canvas(list);c.paint(canvas);
  c.setHostNavControls(N::Back);CHECK_FALSE(c.needsLayout());CHECK_FALSE(c.needsRedraw());
  c.setHostNavControls(N::None);c.layout();CHECK(p.style().width==21.f);CHECK_FALSE(p.style().generatedText[0].present);
  c.setHostNavControls({});c.layout();CHECK(p.style().width==13.f);CHECK(p.style().height==17.f);
  CHECK(c.viewportMetrics().size==Size{800,600});
}

TEST_CASE("Host scripting recascades registered and generated styles at fixed viewport","[css]") {
  using namespace ui;using S=css::MediaScripting;
  Context c;c.resize({800,600});
  auto& p=c.createElement<Panel>();p.setId("script-probe");
  c.setStyleSheet(R"CSS(
    @property --size{syntax:"<length>";inherits:false;initial-value:13px}
    #script-probe{width:var(--size);height:17px}
    @media (scripting){#script-probe{height:29px}}
    @media not (scripting){#script-probe{height:19px}}
    @media (scripting:none){@property --size{syntax:"<length>";inherits:false;initial-value:21px}}
    @media (scripting:initial-only){@property --size{syntax:"<length>";inherits:false;initial-value:27px}}
    @media (scripting:enabled){@property --size{syntax:"<length>";inherits:false;initial-value:39px}
      Panel#script-probe::before{content:"";width:12px;height:7px;background-color:green}}
  )CSS");
  c.layout();CHECK(p.style().width==13.f);CHECK(p.style().height==17.f);
  c.setHostScripting(S::None);c.layout();CHECK(p.style().width==21.f);CHECK(p.style().height==19.f);
  c.setHostScripting(S::InitialOnly);c.layout();CHECK(p.style().width==27.f);CHECK(p.style().height==29.f);
  CHECK_FALSE(p.style().generatedText[0].present);
  c.setHostScripting(S::Enabled);c.layout();CHECK(p.style().width==39.f);CHECK(p.style().height==29.f);CHECK(p.style().generatedText[0].present);
  graphics::DisplayList list;graphics::Canvas canvas(list);c.paint(canvas);
  c.setHostScripting(S::Enabled);CHECK_FALSE(c.needsLayout());CHECK_FALSE(c.needsRedraw());
  c.setHostScripting(S::None);c.layout();CHECK(p.style().width==21.f);CHECK_FALSE(p.style().generatedText[0].present);
  c.setHostScripting({});c.layout();CHECK(p.style().width==13.f);CHECK(p.style().height==17.f);
  CHECK(c.viewportMetrics().size==Size{800,600});
}

TEST_CASE("Viewport segment host snapshots recascade at fixed viewport without inferring fold geometry","[css]") {
  using namespace ui;
  Context c;c.resize({800,600});
  auto& p=c.createElement<Panel>();p.setId("segment-probe");
  c.setStyleSheet(R"CSS(
    @property --size{syntax:"<length>";inherits:false;initial-value:13px}
    #segment-probe{width:var(--size);height:17px}
    @media (horizontal-viewport-segments:1){@property --size{syntax:"<length>";inherits:false;initial-value:21px}}
    @media (horizontal-viewport-segments >= 2){@property --size{syntax:"<length>";inherits:false;initial-value:39px}
      Panel#segment-probe::before{content:"";width:12px;height:7px;background-color:green}}
    @media (vertical-viewport-segments:1){#segment-probe{height:19px}}
    @media (vertical-viewport-segments >= 2){#segment-probe{height:29px}}
  )CSS");
  auto verify=[&](float w,float h,bool before){c.layout();CHECK(p.style().width==w);CHECK(p.style().height==h);CHECK(p.style().generatedText[0].present==before);};
  verify(13,17,false);
  c.setHostViewportSegments({1,1});verify(21,19,false);
  c.setHostViewportSegments({2,1});verify(39,19,true);
  c.setHostViewportSegments({1,2});verify(21,29,false);
  graphics::DisplayList list;graphics::Canvas canvas(list);c.paint(canvas);
  c.setHostViewportSegments({1,2});CHECK_FALSE(c.needsLayout());CHECK_FALSE(c.needsRedraw());
  c.setHostViewportSegments({2,{}});verify(39,17,true);
  c.setHostViewportSegments({0,2});verify(13,29,false);
  c.setHostViewportSegments({{},2});CHECK_FALSE(c.needsLayout());
  c.setHostViewportSegments({});verify(13,17,false);
  CHECK(c.viewportMetrics().size==Size{800,600});
}

TEST_CASE("Verified grid and scan characteristics recascade independently at fixed viewport","[css]") {
  using namespace ui;using S=css::MediaScan;
  Context c;c.resize({800,600});
  auto& p=c.createElement<Panel>();p.setId("scan-probe");
  c.setStyleSheet(R"CSS(
    @property --size{syntax:"<length>";inherits:false;initial-value:13px}
    #scan-probe{width:var(--size);height:17px}
    @media (grid:0){@property --size{syntax:"<length>";inherits:false;initial-value:21px}}
    @media (grid){@property --size{syntax:"<length>";inherits:false;initial-value:39px}
      Panel#scan-probe::before{content:"";width:12px;height:7px;background-color:green}}
    @media (scan:progressive){#scan-probe{height:19px}}
    @media (scan:interlace){#scan-probe{height:29px}}
    @media not (scan){#scan-probe{height:43px}}
  )CSS");
  auto verify=[&](float w,float h,bool before){c.layout();CHECK(p.style().width==w);CHECK(p.style().height==h);CHECK(p.style().generatedText[0].present==before);};
  verify(13,17,false);
  c.setHostDisplayCharacteristics({false,S::Progressive});verify(21,19,false);
  c.setHostDisplayCharacteristics({true,S::Interlace});verify(39,29,true);
  c.setHostDisplayCharacteristics({true,S::NotApplicable});verify(39,43,true);
  graphics::DisplayList list;graphics::Canvas canvas(list);c.paint(canvas);
  c.setHostDisplayCharacteristics({true,S::NotApplicable});CHECK_FALSE(c.needsLayout());CHECK_FALSE(c.needsRedraw());
  c.setHostDisplayCharacteristics({{},S::Interlace});verify(13,29,false);
  c.setHostDisplayCharacteristics({false,{}});verify(21,17,false);
  c.setHostDisplayCharacteristics({});verify(13,17,false);
  CHECK(c.viewportMetrics().size==Size{800,600});
}

TEST_CASE("Reduced data refreshes registered and generated native styles at fixed viewport","[css]") {
  using namespace ui;
  Context c;c.resize({800,600});
  auto& p=c.createElement<Panel>();p.setId("data-probe");
  c.setStyleSheet(R"CSS(
    @property --size{syntax:"<length>";inherits:false;initial-value:13px}
    #data-probe{width:var(--size);height:17px}
    @media (prefers-reduced-data:no-preference){@property --size{syntax:"<length>";inherits:false;initial-value:21px}}
    @media (prefers-reduced-data){@property --size{syntax:"<length>";inherits:false;initial-value:39px}
      Panel#data-probe::before{content:"";width:12px;height:7px;background-color:green}}
    @media (prefers-reduced-data:reduce){#data-probe{height:29px}}
    @media not (prefers-reduced-data){#data-probe{height:43px}}
  )CSS");
  auto verify=[&](float w,float h,bool before){c.layout();CHECK(p.style().width==w);CHECK(p.style().height==h);CHECK(p.style().generatedText[0].present==before);};
  verify(13,17,false);
  c.setHostReducedData(false);verify(21,43,false);
  c.setHostReducedData(true);verify(39,29,true);
  graphics::DisplayList list;graphics::Canvas canvas(list);c.paint(canvas);
  c.setHostReducedData(true);CHECK_FALSE(c.needsLayout());CHECK_FALSE(c.needsRedraw());
  c.setHostReducedData({});verify(13,17,false);
  c.setHostReducedData(false);verify(21,43,false);
  CHECK(c.viewportMetrics().size==Size{800,600});
}
