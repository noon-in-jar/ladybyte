#include <ladybyte/ui/navigation.h>

#include <set>

#include "control_keys.h"

namespace ladybyte::ui {
  const NavigationEntry* NavigationHistory::current() const {
    return cursor < entries.size() ? &entries[cursor] : nullptr;
  }

  const NavigationEntry* NavigationHistory::previous() const {
    return current() && cursor ? &entries[cursor - 1] : nullptr;
  }

  const NavigationEntry* NavigationHistory::next() const {
    return current() && cursor + 1 < entries.size() ? &entries[cursor + 1] : nullptr;
  }

  void NavigationHistory::push(NavigationEntry entry, size_t limit) {
    if (!limit) {
      throw std::invalid_argument("History limit must be positive");
    }
    if (current()) {
      entries.resize(cursor + 1);
    }
    entries.push_back(std::move(entry));
    if (entries.size() > limit) {
      entries.erase(entries.begin(), entries.end() - limit);
    }
    cursor = entries.size() - 1;
  }

  bool NavigationHistory::replace(NavigationEntry entry) {
    if (!current()) {
      return false;
    }
    entries[cursor] = std::move(entry);
    return true;
  }

  bool NavigationHistory::remove(std::uint64_t id) {
    auto it = std::ranges::find(entries, id, &NavigationEntry::id);
    if (it == entries.end()) {
      return false;
    }
    if (cursor && static_cast<size_t>(it - entries.begin()) <= cursor) {
      --cursor;
    }
    entries.erase(it);
    return true;
  }

  bool NavigationHistory::back() {
    if (!previous()) {
      return false;
    }
    --cursor;
    return true;
  }

  bool NavigationHistory::forward() {
    if (!next()) {
      return false;
    }
    ++cursor;
    return true;
  }

  bool NavigationHistory::pop() {
    if (!back()) {
      return false;
    }
    entries.resize(cursor + 1);
    return true;
  }

  bool NavigationHistory::popTo(std::string_view name) {
    for (size_t i = cursor; current() && i > 0; --i) {
      if (entries[i - 1].destination == name) {
        entries.resize(i);
        cursor = i - 1;
        return true;
      }
    }
    return false;
  }

  void NavigationController::add(std::string name, Destination d) {
    if (name.empty() || !d.create || destinations_.contains(name) || redirects_.contains(name)) {
      throw std::invalid_argument("Invalid or duplicate destination: " + name);
    }
    for (auto& [outlet, factory] : d.outlets) {
      if (outlet.empty() || !factory) {
        throw std::invalid_argument("Invalid named outlet for " + name);
      }
    }
    if (name.starts_with('/')) {
      router_.add(name);
    }
    destinations_.emplace(name, std::move(d));
  }

  void NavigationController::redirect(std::string from, std::string to) {
    if (from.empty() || to.empty() || destinations_.contains(from) || redirects_.contains(from)) {
      throw std::invalid_argument("Invalid redirect: " + from);
    }
    redirects_.emplace(from, to);
  }

  void NavigationController::fallback(std::string id) {
    fallback_ = std::move(id);
  }

  const NavigationHistory& NavigationController::history() const {
    revision_.get();
    return history_;
  }

  bool NavigationController::save(NavigationValues state) {
    if (busy_ || !history_.current()) {
      return false;
    }
    history_.entries[history_.cursor].state = std::move(state);
    return true;
  }

  NavigationResult
  NavigationController::navigate(std::string to, NavigationValues p, NavigationValues s) {
    return run(replaceByDefault ? NavigationOperation::Replace : NavigationOperation::Push,
      std::move(to),
      std::move(p),
      std::move(s));
  }

  NavigationResult
  NavigationController::push(std::string to, NavigationValues p, NavigationValues s) {
    return run(NavigationOperation::Push, std::move(to), std::move(p), std::move(s));
  }

  NavigationResult
  NavigationController::replace(std::string to, NavigationValues p, NavigationValues s) {
    return run(NavigationOperation::Replace, std::move(to), std::move(p), std::move(s));
  }

  NavigationResult
  NavigationController::reset(std::string to, NavigationValues p, NavigationValues s) {
    return run(NavigationOperation::Reset, std::move(to), std::move(p), std::move(s));
  }

  NavigationResult NavigationController::back() {
    return run(NavigationOperation::Back);
  }

  NavigationResult NavigationController::forward() {
    return run(NavigationOperation::Forward);
  }

  NavigationResult NavigationController::pop() {
    return run(NavigationOperation::Pop);
  }

  NavigationResult NavigationController::popTo(std::string to) {
    return run(NavigationOperation::PopTo, std::move(to));
  }

  NavigationResult NavigationController::popToRoot() {
    return run(NavigationOperation::Root);
  }

  NavigationResult NavigationController::open(NavigationDestination target,
    NavigationOptions options,
    bool replace) {
    return run(replace ? NavigationOperation::Replace : NavigationOperation::Push,
      std::move(target.name),
      std::move(target.parameters),
      std::move(target.state),
      {},
      options);
  }

  NavigationResult NavigationController::clearHistory() {
    return run(NavigationOperation::Clear);
  }

  NavigationHistory NavigationController::snapshot() const {
    auto copy = history_;
    if (restoreScroll && copy.current() && mountedId_ == copy.current()->id) {
      if (auto* scope = activePage_.get()) {
        copy.entries[copy.cursor].scroll = scope->scrollPositions();
      }
    }
    return copy;
  }

  NavigationResult NavigationController::restore(NavigationHistory snapshot) {
    return run(NavigationOperation::Restore, {}, {}, {}, std::move(snapshot));
  }

  namespace {
    const std::string& registration(const NavigationEntry& entry) {
      return entry.route.pattern.empty() ? entry.destination : entry.route.pattern;
    }
  }  // namespace

  // This edit only touches a snapshot. Failure leaves the live cursor and pages unchanged.
  bool NavigationController::edit(NavigationHistory& candidate,
    NavigationOperation op,
    NavigationDestination target,
    NavigationHistory snapshot) {
    using Op = NavigationOperation;
    auto* old = history_.current();
    bool valid = true;
    switch (op) {
      case Op::Clear:
        valid = old != nullptr;
        if (valid) {
          candidate = {{*candidate.current()}, 0};
        }
        break;
      case Op::Back:
        valid = candidate.back();
        break;
      case Op::Forward:
        valid = candidate.forward();
        break;
      case Op::Pop:
        valid = candidate.pop();
        break;
      case Op::PopTo:
        valid = candidate.popTo(target.name);
        break;
      case Op::Root:
        valid = old != nullptr;
        if (valid) {
          candidate.entries.resize(1);
          candidate.cursor = 0;
        }
        break;
      case Op::Restore:
        candidate = std::move(snapshot);
        valid = candidate.current() && candidate.entries.size() <= historyLimit;
        if (valid) {
          for (auto& entry : candidate.entries) {
            entry.id = ++identity_;
            entry.route = {};
          }
        }
        break;
      default:
        if (op == Op::Reset) {
          candidate = {};
        }
        if (op == Op::Push && old && target.name == old->destination
          && target.parameters == old->parameters) {
          if (duplicates == NavigationDuplicate::Reject) {
            valid = false;
          }
          if (duplicates == NavigationDuplicate::Replace) {
            op = Op::Replace;
          }
        }
        if (valid && historyLimit) {
          NavigationEntry entry{++identity_,
            std::move(target.name),
            std::move(target.parameters),
            std::move(target.state)};
          if (op == Op::Replace && old) {
            candidate.replace(std::move(entry));
          } else {
            candidate.push(std::move(entry), historyLimit);
          }
        }
    }
    return valid;
  }

  NavigationResult NavigationController::resolve(NavigationEntry& entry) {
    using enum NavigationPhase;
    auto* old = history_.current();
    std::set<std::string> visited;
    while (visited.insert(entry.destination).second && visited.size() <= 16) {
      std::string redirect;
      if (auto alias = redirects_.find(entry.destination); alias != redirects_.end()) {
        redirect = alias->second;
      } else if (entry.destination.starts_with('/')) {
        try {
          auto match = router_.match(entry.destination);
          if (match) {
            entry.route = std::move(*match);
          } else if (!fallback_.empty()) {
            redirect = fallback_;
          } else {
            return {Failed, "Unknown route: " + entry.destination};
          }
        } catch (const std::invalid_argument& error) {
          return {Failed, error.what()};
        }
      }
      if (redirect.empty()) {
        auto it = destinations_.find(registration(entry));
        if (it == destinations_.end()) {
          return {Failed, "Unknown destination: " + entry.destination};
        }
        Guard* leave = old ? &destinations_.at(registration(*old)).leave : nullptr;
        for (auto* check : {leave, &guard, &it->second.enter}) {
          if (!check || !*check) {
            continue;
          }
          try {
            auto decision = (*check)(old, entry);
            if (!decision.reason.empty()) {
              return {Cancelled, decision.reason};
            }
            if (!decision.redirect.empty()) {
              redirect = std::move(decision.redirect);
              break;
            }
          } catch (const std::exception& error) {
            return {Failed, error.what()};
          }
        }
      }
      if (redirect.empty()) {
        return {Completed, {}};
      }
      entry = {++identity_, std::move(redirect), std::move(entry.parameters), {}};
    }
    return {Failed, "Redirect cycle or depth exceeded"};
  }

  NavigationResult NavigationController::run(NavigationOperation op,
    std::string to,
    NavigationValues params,
    NavigationValues state,
    NavigationHistory snapshot,
    NavigationOptions options) {
    using enum NavigationPhase;
    using Op = NavigationOperation;
    if (busy_) {
      return {Failed, "Reentrant navigation"};
    }
    // A listener can release the last external owner during event delivery.
    auto lifetime = weak_from_this().lock();
    busy_ = true;

    struct Release {
        bool& flag;

        ~Release() {
          flag = false;
        }
    } release{busy_};

    NavigationEvent event;
    event.request = ++request_;
    event.operation = op;
    auto* old = history_.current();
    if (old) {
      event.from = old->destination;
    }
    auto emit = [&](NavigationPhase phase, std::string reason = "") {
      event.phase = phase;
      event.reason = std::move(reason);
      if (phase == Failed) {
        failure_.set(event.reason);
      }
      if (phase == Completed) {
        failure_.set("");
      }
      events.publish(event);
      return NavigationResult{phase, event.reason};
    };
    bool reverse = op == Op::Back || op == Op::Pop || op == Op::Root || op == Op::PopTo;
    if (!options.transition) {
      options.transition = reverse ? backwardTransition : forwardTransition;
    }
    event.options = options;
    auto candidate = this->snapshot();
    bool valid =
      edit(candidate, op, {to, std::move(params), std::move(state)}, std::move(snapshot));
    event.to = valid && candidate.current() ? candidate.current()->destination : to;
    if (candidate.current()) {
      event.parameters = candidate.current()->parameters;
    }
    emit(Requested);
    if (event.cancelled || !enabled) {
      return emit(Cancelled, "Navigation cancelled or disabled");
    }
    if (!valid || !historyLimit) {
      return emit(Failed, "Invalid history operation or duplicate destination");
    }
    if (options.duration.count() < 0) {
      return emit(Failed, "Negative transition duration");
    }
    if (op == Op::Clear) {
      emit(Started);
      history_ = std::move(candidate);
      retained_ = {history_.current()->id};
      std::erase_if(prepared_, [&](const auto& pair) {
        return pair.first != retained_.front();
      });
      revision_.set(request_);
      emit(HistoryChanged);
      return emit(Completed);
    }
    auto& entry = candidate.entries[candidate.cursor];
    auto resolution = resolve(entry);
    event.to = entry.destination;
    if (!resolution) {
      return emit(resolution.phase, resolution.reason);
    }
    emit(Started);
    auto retained = retained_;
    std::erase(retained, entry.id);
    if (old) {
      std::erase(retained, old->id);
    }
    if (old && old->id != entry.id
      && destinations_.at(registration(*old)).retention == NavigationRetention::KeepAlive) {
      retained.push_back(old->id);
    }
    std::erase_if(retained, [&](auto id) {
      return std::ranges::find(candidate.entries, id, &NavigationEntry::id)
        == candidate.entries.end();
    });
    if (retained.size() > retentionLimit) {
      retained.erase(retained.begin(), retained.end() - retentionLimit);
    }
    retained.push_back(entry.id);
    std::optional<Prepared> pending;
    if (!prepared_.contains(entry.id)) {
      try {
        auto& destination = destinations_.at(registration(entry));
        pending.emplace();
        pending->generation = request_;
        auto prepare = [&](const std::string& name, const Factory& create) {
          auto recipe = create(entry);
          if (present && options.transition != NavigationTransition::None) {
            recipe = present(std::move(recipe), options);
          }
          pending->recipes.emplace(name,
            std::make_shared<std::optional<declarative::Description>>(std::move(recipe)));
        };
        prepare("", destination.create);
        for (auto& [name, create] : destination.outlets) {
          prepare(name, create);
        }
      } catch (const std::exception& e) {
        return emit(Failed, e.what());
      }
    }
    bool transition = options.transition != NavigationTransition::None;
    if (transition) {
      emit(TransitionStarted);
    }
    if (old) {
      emit(Deactivated);
    }
    if (pending) {
      prepared_.emplace(entry.id, std::move(*pending));
    }
    focusOnEntry_ = options.restoreFocus.value_or(restoreFocus);
    history_ = std::move(candidate);
    retained_ = std::move(retained);
    std::erase_if(prepared_, [&](const auto& pair) {
      return std::ranges::find(retained_, pair.first) == retained_.end();
    });

    revision_.set(request_);
    emit(HistoryChanged);
    emit(Changed);
    emit(Activated);
    if (transition) {
      emit(TransitionCompleted);
    }
    return emit(Completed);
  }

  void NavigationRegion::setController(std::shared_ptr<NavigationController> value) {
    connection_ = {};
    controller_ = std::move(value);
    if (controller_) {
      connection_ = controller_->events.subscribe<NavigationEvent>([this](auto& event) {
        events.publish(event);
      });
    }
  }

  std::shared_ptr<NavigationController> NavigationRegion::resolve(Element& from,
    std::string_view name) {
    for (auto* p = &from; p; p = p->parent()) {
      if (auto* region = dynamic_cast<NavigationRegion*>(p);
        region && (name.empty() || name == region->id())) {
        return region->controller_;
      }
    }
    return {};
  }

  bool NavigationRegion::onEvent(const Input& e) {
    if (!controller_ || !controller_->enabled || e.action != Action::KeyDown || e.repeat) {
      return false;
    }
    auto owner = controller_;
    if (owner->shortcut && owner->shortcut(e)) {
      return true;
    }
    if (owner->keyMapping) {
      auto op = owner->keyMapping(e);
      if (op == NavigationOperation::Back && owner->canGoBack()) {
        owner->back();
        return true;
      }
      if (op == NavigationOperation::Forward && owner->canGoForward()) {
        owner->forward();
        return true;
      }
      return false;
    }
    if (e.modifiers.ctrl || e.modifiers.meta || e.modifiers.shift) {
      return false;
    }
    if (((e.key == 27 && !e.modifiers.alt) || (e.modifiers.alt && e.key == detail::left))
      && controller_->canGoBack()) {
      controller_->back();
      return true;
    }
    if (e.modifiers.alt && e.key == detail::right && controller_->canGoForward()) {
      controller_->forward();
      return true;
    }
    return false;
  }

  struct PreparedPage {
      std::weak_ptr<NavigationController> owner;
      std::uint64_t id;
      std::string name;
      std::shared_ptr<std::optional<declarative::Description>> recipe;

      declarative::Description render() {
        if (!*recipe) {
          // A controller can outlive an outlet. Remount with a fresh description.
          auto c = owner.lock();
          if (!c) {
            throw std::logic_error("Expired navigation controller");
          }
          auto it = std::ranges::find(c->history_.entries, id, &NavigationEntry::id);
          if (it == c->history_.entries.end()) {
            throw std::logic_error("Expired navigation entry");
          }
          auto& key = it->route.pattern.empty() ? it->destination : it->route.pattern;
          auto& destination = c->destinations_.at(key);
          return name.empty() ? destination.create(*it) : destination.outlets.at(name)(*it);
        }
        auto output = std::move(**recipe);
        recipe->reset();
        return output;
      }
  };

  declarative::Description NavigationOutletView::render() {
    namespace d = declarative;
    auto c = controller.lock();
    if (!c) {
      return d::Panel(d::Label("Expired navigation controller"));
    }
    auto& mounted = c->mountedOutlets_[name];
    if (auto existing = mounted.lock(); existing && existing != lifetime) {
      throw std::invalid_argument("Duplicate navigation outlet: " + name);
    }
    mounted = lifetime;
    if (!c->current()) {
      if (!error.empty() && !c->failure_.get().empty()) {
        return d::Panel(d::Label(error).addClass("error"));
      }
      return d::Panel(d::Label(empty));
    }
    std::vector<d::Description> children;
    for (auto id : c->retained_) {
      auto& prepared = c->prepared_.at(id);
      bool active = id == c->current()->id;
      auto recipe = prepared.recipes.find(name);
      if (recipe == prepared.recipes.end()) {
        if (active) {
          children.push_back(d::Label(empty));
        }
        continue;
      }
      if (!name.empty()) {
        children.push_back(
          d::Panel(d::Component<PreparedPage>(controller, id, name, recipe->second))
            .key(prepared.generation)
            .expand()
            .visible(active));
        continue;
      }
      auto focus = active ? c->current()->focus : "";
      auto page = d::FocusScope(d::Component<PreparedPage>(controller, id, name, recipe->second))
                    .key(prepared.generation)
                    .expand()
                    .visible(active)
                    .on<FocusIn>([weak = controller, id](const FocusIn& event) {
                      if (auto owner = weak.lock(); owner && event.next && owner->history_.current()
                        && owner->history_.current()->id == id) {
                        owner->history_.entries[owner->history_.cursor].focus = event.next->id();
                      }
                    })
                    .afterChildren([weak = controller, active, id, focus](ui::FocusScope& scope) {
                      if (auto owner = weak.lock(); owner && active && owner->history_.current()
                        && owner->history_.current()->id == id) {
                        owner->mountedId_ = id;
                        if (owner->restoreScroll) {
                          scope.restoreScroll(owner->history_.current()->scroll);
                        }
                        if (owner->focusOnEntry_) {
                          scope.enter(focus);
                        }
                      }
                    });
      if (active) {
        std::move(page).ref(c->activePage_);
      }
      children.push_back(std::move(page));
    }
    return d::Panel(std::move(children)).expand().addClass("navigation-outlet");
  }
}  // namespace ladybyte::ui
