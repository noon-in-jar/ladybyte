#include <ladybyte/ui/navigation.h>

#include <catch2/catch_test_macros.hpp>
using namespace ladybyte::ui;
namespace d = ladybyte::ui::declarative;

namespace {
  auto label = [](const NavigationEntry& entry) {
    return d::Label(entry.destination);
  };
}  // namespace

TEST_CASE("Navigation history distinguishes destructive pops from cursor movement") {
  NavigationController n;
  for (auto id : {"a", "b", "c"}) {
    n.add(id, {label});
  }
  REQUIRE(n.push("a"));
  auto root = n.current()->id;
  REQUIRE(n.push("a"));
  CHECK(n.current()->id != root);
  REQUIRE(n.push("b"));
  REQUIRE(n.back());
  REQUIRE(n.forward());
  REQUIRE(n.back());
  REQUIRE(n.push("c"));
  CHECK_FALSE(n.canGoForward());
  REQUIRE(n.popTo("a"));
  CHECK(n.history().entries.size() == 2);
  REQUIRE(n.pop());
  CHECK(n.current()->id == root);
  CHECK_FALSE(n.pop());
  n.duplicates = NavigationDuplicate::Reject;
  CHECK_FALSE(n.push("a"));
  n.historyLimit = 2;
  REQUIRE(n.push("b"));
  REQUIRE(n.push("c"));
  CHECK(n.previous()->destination == "b");
  REQUIRE(n.popToRoot());
  CHECK_FALSE(n.canGoForward());
  REQUIRE(n.replace("a"));
  REQUIRE(n.reset("c"));
  CHECK_FALSE(n.canGoBack());
}

TEST_CASE("Navigation fails atomically and emits one terminal notification") {
  NavigationController n;
  n.add("a", {label});
  n.add("b", {label});
  n.add("bad", {[](auto&) -> d::Description {
    throw std::runtime_error("factory failed");
  }});
  REQUIRE(n.push("a"));
  auto id = n.current()->id;
  int terminal = 0, changed = 0;
  auto connection = n.events.subscribe<NavigationEvent>([&](auto& e) {
    using enum NavigationPhase;
    if (e.phase == Requested) {
      CHECK_FALSE(n.pop());
    }
    if (e.phase == Changed) {
      ++changed;
    }
    if (e.phase == Completed || e.phase == Cancelled || e.phase == Failed) {
      ++terminal;
    }
  });
  CHECK_FALSE(n.push("bad"));
  CHECK_FALSE(n.push("unknown"));
  n.guard = [](auto, auto&) {
    return NavigationDecision{"unsaved"};
  };
  CHECK(n.push("b").phase == NavigationPhase::Cancelled);
  n.guard = [](auto, auto& e) {
    return NavigationDecision{"", e.destination == "a" ? "b" : "a"};
  };
  CHECK_FALSE(n.push("b"));
  CHECK(n.current()->id == id);
  CHECK(terminal == 4);
  CHECK(changed == 0);
  n.guard = [](auto, auto& e) {
    return NavigationDecision{"", e.destination == "b" ? "a" : ""};
  };
  REQUIRE(n.push("b"));
  CHECK(n.current()->destination == "a");
  CHECK(terminal == 5);
  CHECK(changed == 1);
}

TEST_CASE("Router orders static, required, optional and wildcard segments") {
  Router r;
  for (auto path :
    {"/", "/files/*path", "/files/:id?", "/files/:id", "/files/new", "/p/:project/a/:asset"}) {
    r.add(path);
  }
  CHECK(r.match("/")->pattern == "/");
  CHECK(r.match("/files/new/")->pattern == "/files/new");
  CHECK(r.match("/files")->pattern == "/files/:id?");
  CHECK(r.match("/files/a/b")->path.at("path") == "a/b");
  CHECK(r.match("/files/a")->pattern == "/files/:id");
  auto m = r.match("/p/a/a/4%202?mode=pre%76iew");
  REQUIRE(m);
  CHECK(m->path.at("asset") == "4 2");
  CHECK(m->query.at("mode") == "preview");
  CHECK_FALSE(r.match("/p/a/a"));
  CHECK_THROWS_AS(r.add("/files/:other"), std::invalid_argument);
  CHECK_THROWS_AS(r.add("/x/*rest/y"), std::invalid_argument);
  CHECK_THROWS_AS(r.match("/files/%gg"), std::invalid_argument);
}

TEST_CASE("Reactive outlets restore focus and retain only eligible keyed pages") {
  Context context;
  auto n = std::make_shared<NavigationController>();
  d::ElementRef<Button> a, b;
  int created = 0;
  n->add("home",
    {[&](auto&) {
       ++created;
       return d::Panel(d::Button("A").ref(a).id("a").focusNext("b"), d::Button("B").ref(b).id("b"));
     },
      {},
      {},
      NavigationRetention::KeepAlive});
  n->add("other", {[](auto&) {
    return d::Button("Other");
  }});
  REQUIRE(n->push("home"));
  d::setContent(context, d::NavigationScope({n, "main"}, d::NavigationOutlet({n})));
  REQUIRE(a.get());
  CHECK(a.get()->isFocused());
  CHECK(NavigationRegion::resolve(*a.get(), "main") == n);
  REQUIRE(context.focusManager().focusNext());
  REQUIRE(b.get()->isFocused());
  REQUIRE(n->push("other"));
  context.update();
  REQUIRE(b.get());
  CHECK_FALSE(context.focusManager().canFocus(*b.get()));
  REQUIRE(context.dispatchEvent(Input{Action::KeyDown, {}, 27}));
  context.update();
  CHECK(created == 1);
  CHECK(b.get()->isFocused());
  REQUIRE(n->reset("other"));
  context.update();
  CHECK_FALSE(a.get());
}

TEST_CASE("Explicit directional targets resolve again after replacement") {
  Context context;
  auto& root = context.createElement<FocusScope>();
  root.setContain(true);
  auto& a = root.createElement<Button>("a");
  auto& b = root.createElement<Button>("b");
  auto& c = root.createElement<Button>("c");
  c.setId("target");
  a.setFocusNeighbor<FocusDirection::Down>("target");
  REQUIRE(a.requestFocus());
  REQUIRE(context.focusManager().move(FocusDirection::Down));
  CHECK(c.isFocused());
  root.remove(c);
  b.setId("target");
  REQUIRE(a.requestFocus());
  REQUIRE(context.focusManager().move(FocusDirection::Down));
  CHECK(b.isFocused());
  REQUIRE(context.focusManager().move(FocusDirection::Next));
  CHECK(a.isFocused());
}

TEST_CASE("Navigation snapshots revalidate destinations and preserve explicit state") {
  NavigationController n;
  n.add("root", {label});
  n.add("/documents/:id", {label, {}, {}, NavigationRetention::PreserveState});
  n.redirect("/documents", "/documents/42");
  n.fallback("root");
  REQUIRE(n.push("root"));
  REQUIRE(n.push("/documents"));
  CHECK(n.current()->route.path.at("id") == "42");
  REQUIRE(n.save({{"line", 13}}));
  auto snapshot = n.snapshot();
  REQUIRE(n.back());
  REQUIRE(n.forward());
  CHECK(std::get<int>(n.current()->state.at("line")) == 13);
  REQUIRE(n.push("/missing"));
  CHECK(n.current()->destination == "root");
  REQUIRE(n.restore(snapshot));
  REQUIRE(n.current()->id != snapshot.current()->id);
  CHECK(n.current()->route.path.at("id") == "42");
  REQUIRE(n.clearHistory());
  CHECK_FALSE(n.canGoBack());
  snapshot.cursor = 999;
  CHECK_FALSE(n.restore(snapshot));
  snapshot.cursor = 0;
  snapshot.entries[0].destination = "gone";
  CHECK_FALSE(n.restore(snapshot));
  CHECK(n.current()->destination == "/documents/42");
}

TEST_CASE("Controller transitions are synchronous, ordered and cancellable at request") {
  NavigationController n;
  n.add("home", {label});
  using enum NavigationPhase;
  std::vector<NavigationPhase> phases;
  auto connection = n.events.subscribe<NavigationEvent>([&](auto& event) {
    phases.push_back(event.phase);
    if (event.to == "veto") {
      event.cancel();
    }
  });
  n.forwardTransition = NavigationTransition::Fade;
  REQUIRE(n.push("home"));
  CHECK(phases
    == std::vector{Requested,
      Started,
      TransitionStarted,
      HistoryChanged,
      Changed,
      Activated,
      TransitionCompleted,
      Completed});
  phases.clear();
  CHECK_FALSE(n.push("veto"));
  CHECK(phases == std::vector{Requested, Cancelled});
}

TEST_CASE("Type ahead cycles eligible group items and respects disabled controls") {
  Context context;
  auto& group = context.createElement<FocusScope>();
  group.setTypeAhead(true);
  auto& first = group.createElement<Button>("Pear");
  group.createElement<Button>("Peach").setEnabled(false);
  auto& last = group.createElement<Button>("Plum");
  REQUIRE(first.requestFocus());
  REQUIRE(context.dispatchEvent(Input{Action::KeyDown, {}, 'p'}));
  REQUIRE(last.isFocused());
  REQUIRE(context.dispatchEvent(Input{Action::KeyDown, {}, 'P'}));
  CHECK(first.isFocused());
}

TEST_CASE("Restoring a recreated scroll panel waits for its new extent") {
  Context context;
  context.resize({180, 40});
  auto n = std::make_shared<NavigationController>();
  n->restoreFocus = false;
  d::ElementRef<Panel> scroll;
  n->add("rows", {[&](auto&) {
    return d::Panel(d::Button("1"), d::Button("2"), d::Button("3"), d::Button("4"))
      .expand()
      .scrollable(true)
      .id("list")
      .ref(scroll);
  }});
  n->add("other", {label});
  REQUIRE(n->push("rows"));
  d::setContent(context, d::NavigationOutlet({n}));
  context.layout();
  REQUIRE(scroll.get());
  REQUIRE(scroll.get()->scrollTo({0, 20}));
  auto offset = scroll.get()->scrollOffset().y;
  REQUIRE(n->push("other"));
  context.update();
  REQUIRE_FALSE(scroll.get());
  REQUIRE(n->back());
  context.update();
  context.layout();
  REQUIRE(scroll.get());
  CHECK(scroll.get()->scrollOffset().y == offset);
}

TEST_CASE("Retained pages are evicted in visit order and released on unmount") {
  Context context;
  auto n = std::make_shared<NavigationController>();
  n->retentionLimit = 1;
  d::ElementRef<Button> a, b;
  n->add("a",
    {[&](auto&) {
       return d::Button("a").ref(a);
     },
      {},
      {},
      NavigationRetention::KeepAlive});
  n->add("b",
    {[&](auto&) {
       return d::Button("b").ref(b);
     },
      {},
      {},
      NavigationRetention::KeepAlive});
  n->add("c", {label});
  REQUIRE(n->push("a"));
  d::setContent(context, d::NavigationScope({n}, d::NavigationOutlet({n})));
  REQUIRE(n->push("b"));
  context.update();
  REQUIRE(a.get());
  REQUIRE(b.get());
  REQUIRE(n->push("c"));
  context.update();
  CHECK_FALSE(a.get());
  REQUIRE(b.get());
  REQUIRE(n->back());
  context.update();
  CHECK(b.get()->isFocused());
  std::weak_ptr lifetime = n;
  n.reset();
  d::unmount(context);
  CHECK(lifetime.expired());
  CHECK_FALSE(b.get());
}

TEST_CASE("Spatial focus prefers aligned rectangles and uses stable order for equal costs") {
  Context c;
  c.resize({400, 300});
  auto& panel = c.createElement<Panel>();
  auto& origin = panel.createElement<Button>("origin");
  auto& aligned = panel.createElement<Button>("aligned");
  auto& diagonal = panel.createElement<Button>("diagonal");
  REQUIRE(origin.requestFocus());
  c.layout();
  origin.arrange({0, 0, 50, 40});
  aligned.arrange({120, 0, 50, 40});
  diagonal.arrange({65, 80, 50, 40});
  REQUIRE(c.focusManager().move(FocusDirection::Right));
  CHECK(aligned.isFocused());
  REQUIRE(origin.requestFocus());
  diagonal.arrange(aligned.bounds());
  REQUIRE(c.focusManager().move(FocusDirection::Right));
  CHECK(aligned.isFocused());
}

TEST_CASE("Named outlets prepare atomically and build distinct widget subtrees") {
  Context context;
  auto n = std::make_shared<NavigationController>();
  d::ElementRef<Button> primary, secondary;
  NavigationController::Destination page{[&](auto&) {
    return d::Button("Page").ref(primary);
  }};
  page.outlets["aside"] = [&](auto&) {
    return d::Button("Aside").ref(secondary);
  };
  n->add("ok", page);
  page.outlets["aside"] = [](auto&) -> d::Description {
    throw std::runtime_error("Missing details");
  };
  n->add("bad", page);
  REQUIRE(n->push("ok"));
  d::setContent(context, d::Panel(d::NavigationOutlet({n}), d::NavigationOutlet({n, "", "aside"})));
  REQUIRE(primary.get());
  REQUIRE(secondary.get());
  CHECK(primary.get()->parent() != secondary.get()->parent());
  CHECK_FALSE(n->push("bad"));
  context.update();
  REQUIRE(n->current()->destination == "ok");
  CHECK(primary.get()->isFocused());
  CHECK(secondary.get());
}

TEST_CASE("Navigation rejects malformed declarations and safely releases the final owner") {
  auto n = std::make_shared<NavigationController>();
  CHECK_THROWS_AS(d::NavigationLink({n}, "Bad"), std::invalid_argument);
  CHECK_THROWS_AS(d::NavigationOutlet({}), std::invalid_argument);
  n->add("a", {label});
  std::weak_ptr lifetime = n;
  auto connection = n->events.subscribe<NavigationEvent>([&](auto& e) {
    if (e.phase == NavigationPhase::Started) {
      n.reset();
    }
  });
  CHECK(n->push("a"));
  CHECK(lifetime.expired());
  CHECK_FALSE(connection.isConnected());
}

TEST_CASE("Independent history removal preserves the active visit and forward cursor") {
  NavigationHistory history;
  CHECK_FALSE(history.replace({1, "missing"}));
  history.push({1, "first"}, 3);
  history.push({2, "second"}, 3);
  history.push({3, "third"}, 3);
  REQUIRE(history.back());
  REQUIRE(history.remove(1));
  CHECK(history.current()->id == 2);
  CHECK(history.next()->id == 3);
  REQUIRE(history.replace({4, "replacement"}));
  REQUIRE(history.forward());
  CHECK(history.previous()->id == 4);
  REQUIRE(history.remove(3));
  CHECK(history.current()->id == 4);
  CHECK_FALSE(history.remove(3));
  REQUIRE(history.remove(4));
  CHECK_FALSE(history.current());
}
