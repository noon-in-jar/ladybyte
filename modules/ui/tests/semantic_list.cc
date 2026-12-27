#include <ladybyte/ui.h>
#include <ladybyte/ui/detail/list_marker.h>
#include <catch2/catch_test_macros.hpp>
#include "semantic_list_form.h"
using namespace ladybyte;

TEST_CASE("Semantic native list marker geometry mirrors RTL and updates visible order") {
  using namespace ui;
  Context c;
  auto& root = c.createElement<Ol>();
  auto& a = root.createElement<Li>();
  auto& al = a.createElement<Label>("Alpha");
  auto& b = root.createElement<Li>();
  auto& bl = b.createElement<Label>("Beta");
  CHECK_THROWS_AS(root.createElement<Label>("bad"), std::invalid_argument);
  CHECK_THROWS_AS(a.createElement<Li>(), std::invalid_argument);
  CHECK_THROWS_AS(Context{}.createElement<Li>(), std::invalid_argument);
  c.setStyleSheet("ol { color: red; list-style-type: decimal; }");
  c.resize({320,240});
  c.layout();
  CHECK(a.style().listStyleType == ListStyle::Decimal);
  CHECK_FALSE(a.focusable());
  CHECK(al.bounds().x > a.bounds().x);

  const auto glyph = [&](Li& row) {
    graphics::DisplayList paints;
    graphics::Canvas canvas(paints);
    row.paint(canvas);
    for (auto& command : paints.commands())
      if (auto* run = std::get_if<graphics::DrawGlyphRun>(&command))
        return run->run.glyphs.front().id;
    return std::uint32_t{};
  };
  auto first = glyph(a), second = glyph(b);
  CHECK(first != 0);
  CHECK(second != first);
  root.moveChild(b, 0);
  c.layout();
  CHECK(glyph(b) == first);
  CHECK(glyph(a) == second);
  b.setVisible(false);
  c.layout();
  CHECK(glyph(a) == first);

  c.setDirection(Direction::RightToLeft);
  c.layout();
  CHECK(al.bounds().x + al.bounds().width < a.bounds().x + a.bounds().width);
  a.setCss("list-style-type:none");
  c.layout();
  CHECK(al.bounds().width == a.bounds().width);
  CHECK(bl.parent() == &b);
}

TEST_CASE("Semantic description lists and reusable visible-window payloads") {
  using namespace ui;
  Context c;
  auto& root = c.createElement<Dl>();
  auto& dt = root.createElement<Dt>();
  dt.createElement<Label>("Term");
  auto& dd = root.createElement<Dd>();
  auto& description = dd.createElement<Label>("Definition");
  CHECK_THROWS_AS(root.createElement<Li>(), std::invalid_argument);
  c.resize({320,180});
  c.layout();
  CHECK(description.bounds().x > dd.bounds().x);

  using detail::listMarker;
  CHECK(listMarker(Type::Ol, {}, 27) == "27.");
  CHECK(listMarker(Type::Ol, ListStyle::LowerAlpha, 27) == "aa.");
  CHECK(listMarker(Type::Ol, ListStyle::UpperRoman, 49) == "XLIX.");
  CHECK(listMarker(Type::Ul, ListStyle::None, 1).empty());

  VirtualListWindow<std::string> list;
  list.fixed(100000, 20);
  list.viewport(100);
  int builds = 0;
  auto factory = [&](auto i) { ++builds; return std::to_string(i); };
  auto r = list.visible();
  REQUIRE(r.size() == 5);
  for (auto i = r.first; i < r.end; ++i) CHECK(list.row(i, factory) == std::to_string(i));
  CHECK(builds == 5);
  list.scrollTo(20);
  r = list.visible();
  for (auto i = r.first; i < r.end; ++i) CHECK(list.row(i, factory) == std::to_string(i));
  CHECK(builds == 6);
  CHECK(list.slots() == 5);
  CHECK_THROWS_AS(list.row(1000, factory), std::out_of_range);
  list.variable({20, 10, 70, 5});
  list.scrollTo(0);
  CHECK(list.visible().size() == 3);
  CHECK_THROWS_AS(list.fixed(1, 0), std::invalid_argument);
}

TEST_CASE("Generated LBX semantic list retains keyed rows during reorder") {
  using namespace ui;
  Context c;
  SemanticListForm form;
  declarative::mount<SemanticListForm>(c, form);
  c.resize({320,480});
  c.layout();
  form.reverse.set(true);
  c.update();
  c.layout();
  declarative::unmount(c);
}

TEST_CASE("Nested LBX lists preserve marker gutters, styled ruby layout and link activation") {
  using namespace ui;
  Context context;
  NestedInlineListForm form;
  declarative::mount<NestedInlineListForm>(context, form);
  context.resize({360,240});
  context.layout();
  auto* paragraph = form.paragraph.get();
  REQUIRE(paragraph);
  auto* inner = dynamic_cast<Li*>(paragraph->parent());
  REQUIRE(inner);
  auto* nested = dynamic_cast<Ul*>(inner->parent());
  REQUIRE(nested);
  auto* outer = dynamic_cast<Li*>(nested->parent());
  REQUIRE(outer);
  CHECK(inner->style().listStyleType == ListStyle::Square);
  CHECK(outer->style().listStyleType == ListStyle::Decimal);
  CHECK(paragraph->bounds().x > inner->bounds().x);
  CHECK(nested->bounds().x > outer->bounds().x);
  CHECK_FALSE(inner->focusable());
  CHECK_FALSE(outer->focusable());

  graphics::DisplayList drawing;
  graphics::Canvas canvas(drawing);
  context.paint(canvas);
  std::optional<ui::Vec2> readingPoint;
  std::optional<float> baseY, readingY, outerMarkerX, nestedMarkerX;
  for (auto& command : drawing.commands()) if (auto* glyph = std::get_if<graphics::DrawGlyphRun>(&command)) {
    const auto& b = glyph->run.logicalBounds;
    if (glyph->run.foreground == core::InlineColor{0,128,0,255}) {
      CHECK(glyph->run.fontSize == 28.f);
      baseY = glyph->position.y + b.y;
    }
    if (glyph->run.foreground == core::InlineColor{0x12,0x34,0x56,255}) {
      CHECK(glyph->run.fontSize == 12.f);
      readingY = glyph->position.y + b.y;
      readingPoint = ui::Vec2{glyph->position.x + b.x + b.width/2, glyph->position.y + b.y + b.height/2};
    }
    if (!glyph->run.foreground && glyph->color == graphics::Color{176,0,0}) outerMarkerX = glyph->position.x + b.x;
    if (!glyph->run.foreground && glyph->color == graphics::Color{0,64,128}) nestedMarkerX = glyph->position.x + b.x;
  }
  REQUIRE(baseY);
  REQUIRE(readingY);
  REQUIRE(outerMarkerX);
  REQUIRE(nestedMarkerX);
  CHECK(*readingY < *baseY);
  CHECK(*outerMarkerX < *nestedMarkerX);
  CHECK(*nestedMarkerX < paragraph->bounds().x);
  REQUIRE(readingPoint);
  context.dispatchEvent(Input{Action::Down,*readingPoint});
  context.dispatchEvent(Input{Action::Up,*readingPoint});
  CHECK(form.chosen.get() == "/lesson");
  REQUIRE(paragraph->isFocused());
  form.target.set("/next");
  context.update();
  REQUIRE(form.paragraph.get() == paragraph);
  CHECK(paragraph->isFocused());
  CHECK(context.dispatchEvent(Input{Action::KeyDown,{},13}));
  CHECK(context.dispatchEvent(Input{Action::KeyUp,{},13}));
  CHECK(form.chosen.get() == "/next");

  context.setDirection(Direction::RightToLeft);
  context.update();
  context.layout();
  const auto right = [](auto* widget) { const auto b = widget->bounds(); return b.x + b.width; };
  CHECK(right(paragraph) < right(inner));
  CHECK(right(nested) < right(outer));
}

TEST_CASE("Form reuses controls, associated label focus, shared submission and reset") {
  using namespace ui;
  Context context;
  auto& form = context.createElement<Form>();
  auto& group = form.createElement<Fieldset>();
  group.createElement<Legend>("Details");
  auto& label = group.createElement<Label>("Name");
  label.setLabelFor("name");
  auto& input = group.createElement<TextInput>();
  input.setId("name");
  input.setFormName("username");
  input.setValue("Caspian");
  auto& toggle = form.createElement<CheckBox>("Remember", true);
  toggle.setFormName("remember");
  auto& excluded = form.createElement<Fieldset>();
  excluded.setEnabled(false);
  auto& secret = excluded.createElement<TextInput>();
  secret.setFormName("ignored");
  secret.setValue("not included");
  auto& output = form.createElement<Output>("status");
  output.setFormName("output");
  auto& meter = form.createElement<Meter>();
  meter.setValue(.4);
  CHECK(meter.value() == .4);
  CHECK_FALSE(meter.focusable());
  auto& level = form.createElement<Slider>();
  level.setRange(0,1,0.125);level.setValue(0.125);level.setFormName("level");
  auto& count = form.createElement<SpinBox>();
  count.setRange(0,10000,1);count.setValue(1000);count.setFormName("count");
  auto& submit = form.createElement<Button>("Submit");
  submit.setRole(ButtonRole::Submit);
  int submitted = 0, reset = 0;
  auto registered = form.events.subscribe<FormSubmitted>([&](const FormSubmitted& event) {
    CHECK((event.fields == std::vector<std::pair<std::string,std::string>>{{"username","Caspian"},{"remember","on"},{"level","0.125"},{"count","1000"}}));
    ++submitted;
  });
  auto resets = form.events.subscribe<FormReset>([&](const FormReset&) { ++reset; input.setValue("initial"); });
  context.resize({320,480});
  context.layout();
  CHECK(label.activateAssociation());
  CHECK(input.isFocused());
  input.onEvent(Input(Action::KeyDown, {}, 13));
  CHECK(submitted == 1);
  submit.activateButton();
  CHECK(submitted == 2);
  form.reset();
  CHECK(reset == 1);
  CHECK(input.value() == "initial");
  CHECK_THROWS_AS(group.createElement<Form>(),std::invalid_argument);
  CHECK_THROWS_AS(group.createElement<Legend>("second"),std::invalid_argument);
  CHECK_THROWS_AS(form.createElement<Legend>("outside"),std::invalid_argument);
  group.setEnabled(false);
  CHECK_FALSE(label.activateAssociation());
}

TEST_CASE("Generated LBX form composition mounts with shared controls") {
  ui::Context context;
  FormParityProbe probe;
  ui::declarative::mount<FormParityProbe>(context,probe);
  context.resize({320,480});
  context.layout();
  ui::declarative::unmount(context);
}

TEST_CASE("Unified forms validate typed fields and submit option values and picker values") {
  using namespace ui;
  Context context;
  auto& form = context.createElement<Form>();
  auto& email = form.createElement<TextInput>();
  email.setFormName("email");
  email.setInputKind(InputKind::Email);
  email.setRequired(true);
  auto& choice = form.createElement<Select>();
  choice.setFormName("language");
  choice.setOptions(Choices{Optgroup({Option("German").value("de"), Option("Persian").value("fa").disabled()}).label("Languages"), Option("English").value("en")});
  choice.setSelectedIndex(1);
  auto& date = form.createElement<DatePicker>();
  date.setFormName("day");
  date.setValue(std::chrono::year{2028}/2/29);
  auto& color = form.createElement<ColorPicker>();
  color.setFormName("accent");
  color.setValue(graphics::Color{0x81,1,0});
  std::vector<std::pair<std::string,std::string>> fields;
  unsigned submitted=0, invalid=0;
  auto validConnection = form.events.subscribe<FormSubmitted>([&](const FormSubmitted& e){fields=e.fields; ++submitted;});
  auto invalidConnection = form.events.subscribe<FormInvalid>([&](const FormInvalid&){++invalid;});
  CHECK_FALSE(form.submit());
  CHECK(invalid==1);
  email.setValue("not an email");
  CHECK_FALSE(form.submit());
  CHECK(invalid==2);
  email.setValue("student@example.com");
  CHECK(form.submit());
  CHECK(submitted==1);
  CHECK((fields==std::vector<std::pair<std::string,std::string>>{{"email","student@example.com"},{"day","2028-02-29"},{"accent","#810100"}}));
  choice.setSelectedIndex(0);
  CHECK(form.submit());
  CHECK((fields==std::vector<std::pair<std::string,std::string>>{{"email","student@example.com"},{"language","de"},{"day","2028-02-29"},{"accent","#810100"}}));
}

TEST_CASE("Semantic tables share aligned fixed tracks, spans, RTL and structural validation") {
  using namespace ui;
  Context c;
  auto& table=c.createElement<Table>();
  auto& caption=table.createElement<Caption>(); caption.createElement<Label>("Words");
  auto& columns=table.createElement<Colgroup>();
  auto& col=columns.createElement<Col>(); col.setColumnSpan(3);
  auto& head=table.createElement<Thead>();
  auto& hr=head.createElement<Tr>();
  auto& h1=hr.createElement<Th>(); h1.setColumnSpan(2); h1.setHeaderScope("colgroup"); h1.createElement<Label>("Word");
  auto& h2=hr.createElement<Th>();h2.createElement<Label>("Meaning");
  auto& body=table.createElement<Tbody>();
  auto& row=body.createElement<Tr>();
  auto& a=row.createElement<Td>();a.createElement<Label>("A");
  auto& b=row.createElement<Td>();b.createElement<Label>("Longer German label");
  auto& d=row.createElement<Td>();auto& editor=d.createElement<TextInput>(); editor.setValue("Answer");
  auto& foot=table.createElement<Tfoot>();
  auto& fr=foot.createElement<Tr>();auto& total=fr.createElement<Td>();total.setColumnSpan(3);total.createElement<Label>("Total");
  CHECK_THROWS_AS(table.createElement<Caption>(),std::invalid_argument);
  CHECK_THROWS_AS(table.createElement<Tr>(),std::invalid_argument);
  CHECK_THROWS_AS(row.createElement<Label>("invalid"),std::invalid_argument);
  CHECK_THROWS_AS(col.createElement<Label>("invalid"),std::invalid_argument);
  CHECK_THROWS_AS(h1.setColumnSpan(0),std::invalid_argument);
  CHECK_THROWS_AS(h1.setHeaderScope("bad"),std::invalid_argument);
  CHECK_THROWS_AS(table.moveChild(foot,0),std::invalid_argument);
  CHECK_THROWS_AS(Context{}.createElement<Td>(),std::invalid_argument);
  c.resize({360,360});c.layout();
  CHECK(a.bounds().width==120);
  CHECK(b.bounds().x==120); CHECK(d.bounds().x==240);
  CHECK(h1.bounds().width==240); CHECK(h2.bounds().x==d.bounds().x);
  CHECK(total.bounds().width==360);
  CHECK(columns.bounds().height==0); CHECK(col.bounds().height==0);
  CHECK(editor.bounds().width<=d.bounds().width);
  c.setDirection(Direction::RightToLeft);c.layout();
  CHECK(a.bounds().x==240);CHECK(b.bounds().x==120);CHECK(d.bounds().x==0);
  CHECK(h1.bounds().x==120);CHECK(h2.bounds().x==0);
  c.resize({300,300});c.layout();
  CHECK(a.bounds().width==100); CHECK(h1.bounds().width==200);
}

TEST_CASE("Semantic table LBX keyed reorder and virtual window remain bounded") {
  using namespace ui;
  Context c;
  TableParityProbe probe;
  declarative::mount<TableParityProbe>(c,probe);
  c.resize({480,360});c.layout();
  probe.reverse.set(true);c.update();c.layout();
  declarative::unmount(c);
  VirtualTableWindow<std::string> rows;
  rows.fixed(10000,24);rows.viewport(120);
  int builds=0;
  auto factory=[&](std::size_t n){++builds;return std::to_string(n);};
  auto r=rows.visible();
  REQUIRE(r.size()==5);
  for(auto i=r.first;i<r.end;++i) rows.row(i,factory);
  rows.scrollTo(24);
  r=rows.visible();
  for(auto i=r.first;i<r.end;++i) rows.row(i,factory);
  CHECK(builds==6);CHECK(rows.slots()==5);
  CHECK(rows.total()==240000);
  const auto left=detail::tableTrack(360,3,0,2,false);
  const auto right=detail::tableTrack(360,3,0,2,true);
  CHECK(left.x==0);CHECK(left.width==240);CHECK(right.x==120);
}

TEST_CASE("Details collapses retained children and Summary toggles once") {
  using namespace ui;
  Context c;
  auto& root=c.createElement<Panel>();
  auto& details=root.createElement<Details>();
  auto& summary=details.createElement<Summary>("Show");
  auto& body=details.createElement<Panel>();
  auto& input=body.createElement<TextInput>();input.setValue("Retained");
  auto& hidden=body.createElement<Button>("Hidden");hidden.setVisible(false);
  int changes=0;auto connection=details.events.subscribe<DisclosureChanged>([&](const auto&){++changes;});
  CHECK_THROWS_AS(details.createElement<Summary>("Duplicate"),std::invalid_argument);
  CHECK_THROWS_AS(details.moveChild(body,0),std::invalid_argument);
  c.resize({360,320});c.layout();
  CHECK((!details.isOpen() && !input.effectivelyVisible()));
  CHECK(input.ownVisible());CHECK(!input.requestFocus());
  const auto closedHeight=details.desired().height;
  summary.activateButton();c.layout();
  CHECK((details.isOpen() && changes==1));
  CHECK(details.desired().height>closedHeight);CHECK(input.requestFocus());
  details.setOpen(false);c.layout();
  CHECK((changes==1 && !input.effectivelyVisible()));
  CHECK(c.focusManager().focused()==&summary);
  CHECK((input.value()=="Retained" && input.ownVisible() && !hidden.ownVisible()));
  summary.activateButton();CHECK((changes==2 && details.isOpen()));
  CHECK((input.effectivelyVisible() && !hidden.effectivelyVisible()));
}

TEST_CASE("LBX Details bound state and user toggles share retained model") {
  using namespace ui;
  Context c;DisclosureProbe probe;
  declarative::mount<DisclosureProbe>(c,probe);
  c.resize({320,320});c.layout();
  auto* root=probe.root.get();
  REQUIRE(root);
  auto* summary=dynamic_cast<Summary*>(root->childElements()[0]);
  auto* body=root->childElements()[1];
  REQUIRE(summary);
  summary->activateButton();c.update();
  CHECK((probe.open.get() && probe.toggles.get()==1));
  CHECK((root->childElements()[1]==body && body->effectivelyVisible()));
  probe.open.set(false);c.update();
  CHECK((probe.toggles.get()==1 && !body->effectivelyVisible()));
  declarative::unmount(c);
}

TEST_CASE("Popup and Popover reuse the same native overlay contract") {
  using namespace ui;
  Context c;OverlayParityProbe probe;
  declarative::mount<OverlayParityProbe>(c,probe);
  c.resize({480,360});c.layout();
  probe.popupOpen.set(true);c.update();c.layout();
  CHECK(probe.anchor.get()!=nullptr);
  probe.popupOpen.set(false);c.update();
  CHECK(probe.closed.get()==1);
  probe.dialogOpen.set(true);c.update();c.layout();
  probe.dialogOpen.set(false);c.update();
  declarative::unmount(c);
}

TEST_CASE("Collapsing Details dismisses its direct retained popup") {
  using namespace ui;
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
  CHECK_FALSE(popup.isOpen());
  CHECK(reason==DismissReason::ParentClosed);
  details.setOpen(true);
  CHECK_FALSE(popup.isOpen());
}

TEST_CASE("LBX FileInput preserves read-only grants across cancellation and ignores stale chooser results") {
  using namespace ui;
  Context c;
  FileInputProbe probe;
  FileSelectionCompletion pending;
  c.chooseFiles=[&](FileSelectionOptions options,FileSelectionCompletion callback){
    CHECK(options.multiple);
    CHECK(options.accept==".txt,text/plain");
    pending=std::move(callback);
  };
  declarative::mount<FileInputProbe>(c,probe);
  c.resize({320,320});c.layout();
  auto* input=probe.input.get();
  REQUIRE(input);
  const SelectedFile grant({"نمونه.txt","text/plain",3},
    [](std::uint64_t offset,std::size_t count,SelectedFile::Completion done){
      const std::string text="abc";
      SelectedFile::Bytes bytes;
      for(auto i=offset;i<text.size()&&bytes.size()<count;++i)bytes.push_back(std::byte(text[i]));
      done(std::move(bytes));
    });
  input->activateButton();
  REQUIRE(input->choosing());
  auto reply=std::exchange(pending,{});
  reply(std::optional<SelectedFiles>{{grant}});
  c.update();
  CHECK(probe.changed.get()==1);
  CHECK(probe.name.get()=="نمونه.txt");
  REQUIRE(input->files().size()==1);
  auto retained=input->files().front();
  input->activateButton();
  reply=std::exchange(pending,{});
  reply(std::optional<SelectedFiles>{});
  c.update();
  CHECK(probe.cancelled.get()==1);
  CHECK(input->files().size()==1);
  input->activateButton();
  reply=std::exchange(pending,{});
  input->clear();
  reply(std::optional<SelectedFiles>{{grant}});
  c.update();
  CHECK(input->files().empty());
  CHECK(probe.changed.get()==1);
  retained.read(1,2,[](auto result){
    REQUIRE(result);
    CHECK((*result==SelectedFile::Bytes{std::byte{'b'},std::byte{'c'}}));
  });
  retained.read(0,SelectedFile::maxReadSize+1,[](auto result){CHECK_FALSE(result);});
  input->activateButton();
  reply=std::exchange(pending,{});
  reply(std::unexpected("permission denied"));
  c.update();
  CHECK(probe.failed.get()==1);
  input->setEnabled(false);
  input->activateButton();
  CHECK_FALSE(pending);
  declarative::unmount(c);
}
