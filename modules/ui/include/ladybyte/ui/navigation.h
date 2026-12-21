#pragma once
#include <ladybyte/ui/declarative.h>

#include <map>
#include <variant>

namespace ladybyte::ui {
  /// Explicit, copyable application data. No widget handles or implicit persistence.
  using NavigationValues = std::map<std::string, std::variant<bool, int, double, std::string>>;

  /// Decoded path and query values are kept separate from caller parameters.
  struct RouteMatch {
      std::string pattern;
      std::map<std::string, std::string> path, query;
  };

  /// Local route table. Invalid or indistinguishable registrations throw invalid_argument.
  class LB_UI_API Router {
    public:
      /// Register a pattern or throw for invalid or equivalent segments.
      void add(std::string pattern);
      /// Null for unknown paths. Malformed escapes throw invalid_argument.
      std::optional<RouteMatch> match(std::string path) const;

    private:
      std::map<std::string, std::vector<std::string>> patterns_;
  };

  /// One visit, identified independently of the registered screen.
  struct NavigationEntry {
      std::uint64_t id{};
      std::string destination;
      NavigationValues parameters, state;
      RouteMatch route;
      std::string focus;
      std::map<std::string, Vec2> scroll;
  };

  /// Copyable in-memory snapshot, with cursor pointing at the active entry.
  struct LB_UI_API NavigationHistory {
      std::vector<NavigationEntry> entries;
      size_t cursor{};
      /// Nullable borrow at the cursor. Mutations can invalidate all borrows.
      const NavigationEntry* current() const;
      /// Borrow the preceding visit or null at the root.
      const NavigationEntry* previous() const;
      /// Borrow the following visit or null at the tip.
      const NavigationEntry* next() const;
      /// Discard any forward branch and trim the oldest visits.
      void push(NavigationEntry, size_t limit);
      /// Replace the current visit without truncating forward history.
      bool replace(NavigationEntry);
      /// Remove a visit by ID. Prefer the predecessor when removing the current entry.
      bool remove(std::uint64_t id);
      /// Move the cursor back if possible.
      bool back();
      /// Advance the cursor if possible.
      bool forward();
      /// Drop the current visit and its successors when a predecessor exists.
      bool pop();
      /// Truncate to the nearest earlier matching visit.
      bool popTo(std::string_view);
  };
  /// Requested history edit. Back and Forward retain both branches.
  enum class NavigationOperation {
    Push,
    Replace,
    Reset,
    Pop,
    Back,
    Forward,
    PopTo,
    Root,
    Restore,
    Clear
  };
  /// Optional synchronous presentation hint. Built-in navigation commits immediately.
  enum class NavigationTransition {
    None,
    Fade,
    Crossfade,
    SlideLeft,
    SlideRight,
    SlideUp,
    SlideDown,
    Scale,
    Custom
  };

  /// Per-request settings. Unset values inherit the controller policy.
  struct NavigationOptions {
      std::optional<NavigationTransition> transition;
      std::optional<bool> restoreFocus;
      std::chrono::milliseconds duration{};
  };

  /// Explicit request payload, independent of mounted UI and its lifetime.
  struct NavigationDestination {
      std::string name;
      NavigationValues parameters, state;
  };

  /// Ordered controller notifications. Activation refers to the logical destination.

  enum class NavigationPhase {
    Requested,
    Started,
    Deactivated,
    HistoryChanged,
    Changed,
    Activated,
    TransitionStarted,
    TransitionCompleted,
    Completed,
    Cancelled,
    Failed
  };
  /// KeepAlive retains widgets subject to the inactive limit. PreserveState stores explicit data.
  enum class NavigationRetention {
    Recreate,
    KeepAlive,
    PreserveState
  };
  /// Policy for consecutive pushes with equal addresses and parameters.
  enum class NavigationDuplicate {
    Allow,
    Reject,
    Replace
  };

  /// Result of a synchronous navigation attempt. Busy requests are not admitted.
  struct NavigationResult {
      NavigationPhase phase;
      std::string reason;

      explicit operator bool() const {
        return phase == NavigationPhase::Completed;
      }
  };

  /// Delivered synchronously by the owning controller. Only Requested can veto.
  struct NavigationEvent final : core::Event {
      std::uint64_t request{};
      NavigationOperation operation{};
      NavigationOptions options;
      NavigationPhase phase{};
      std::string from, to, reason;
      NavigationValues parameters;
      mutable bool cancelled{};

      void cancel() const {
        if (phase == NavigationPhase::Requested) {
          cancelled = true;
        }
      }
  };

  /// Empty fields allow the request. A reason rejects it, a destination redirects it.
  struct NavigationDecision {
      std::string reason, redirect;
  };

  /// UI-thread scope. Keep alive through callbacks and use one instance per independent outlet.
  class LB_UI_API NavigationController : public std::enable_shared_from_this<NavigationController> {
    public:
      using Factory = std::function<declarative::Description(const NavigationEntry&)>;
      using Guard =
        std::function<NavigationDecision(const NavigationEntry*, const NavigationEntry&)>;

      /// One lazy factory and its synchronous entry and exit policies.
      struct Destination {
          Factory create;
          Guard enter, leave;
          NavigationRetention retention{NavigationRetention::Recreate};
          /// Optional secondary views. Empty name is reserved for create.
          std::map<std::string, Factory> outlets;
      };

      core::EventDispatcher events;
      Guard guard;
      NavigationTransition forwardTransition{}, backwardTransition{};
      /// Optional synchronous wrapper for a newly prepared page. Throw to reject the request.
      std::function<declarative::Description(declarative::Description, const NavigationOptions&)>
        present;
      NavigationDuplicate duplicates{NavigationDuplicate::Allow};
      size_t historyLimit{64}, retentionLimit{8};
      bool replaceByDefault{}, restoreFocus{true}, restoreScroll{true}, enabled{true};
      /// Optional shortcut or mnemonic handler. True consumes the key.
      std::function<bool(const Input&)> shortcut;
      /// Replace the default Escape and Alt arrow mappings.
      std::function<std::optional<NavigationOperation>(const Input&)> keyMapping;
      /// Register a component factory under an identifier or slash-prefixed pattern.
      void add(std::string, Destination);
      /// Resolve an exact alias before matching a destination.
      void redirect(std::string from, std::string to);
      /// Set the destination for unknown paths. Empty disables the fallback.
      void fallback(std::string id);
      /// Borrow until the next successful mutation. Reads participate in declarative tracking.
      const NavigationHistory& history() const;

      const NavigationEntry* current() const {
        return history().current();
      }

      const NavigationEntry* previous() const {
        return history().previous();
      }

      bool canGoBack() const {
        return previous() != nullptr;
      }

      bool canGoForward() const {
        return history().next() != nullptr;
      }

      /// Select push or replacement using replaceByDefault.
      NavigationResult
      navigate(std::string to, NavigationValues params = {}, NavigationValues state = {});
      /// Navigate with explicit state, parameters and per-request settings.
      NavigationResult open(NavigationDestination, NavigationOptions = {}, bool replace = false);
      /// Append a new visit and discard the forward branch.
      NavigationResult
      push(std::string to, NavigationValues params = {}, NavigationValues state = {});
      /// Replace the current visit, preserving the forward branch.
      NavigationResult
      replace(std::string to, NavigationValues params = {}, NavigationValues state = {});
      /// Establish a new root, discarding all previous visits.
      NavigationResult
      reset(std::string to, NavigationValues params = {}, NavigationValues state = {});
      /// Move to the previous visit without deleting entries.
      NavigationResult back();
      /// Advance to the next retained visit.
      NavigationResult forward();
      /// Delete the current visit and its forward branch.
      NavigationResult pop();
      /// Remove visits through the nearest earlier matching destination.
      NavigationResult popTo(std::string);
      /// Keep only the first entry.
      NavigationResult popToRoot();
      /// Preserve only the current visit, including its identity.
      NavigationResult clearHistory();
      /// Copy the current history and live scroll offsets. Contains caller-provided data.
      NavigationHistory snapshot() const;
      /// Restore a trusted in-memory snapshot with fresh visit IDs.
      NavigationResult restore(NavigationHistory);
      /// Store explicit state for the current visit.
      bool save(NavigationValues);

    private:
      friend struct NavigationOutletView;
      friend struct PreparedPage;
      declarative::ElementRef<FocusScope> activePage_;
      std::uint64_t mountedId_{};
      bool focusOnEntry_{true};

      struct Prepared {
          std::uint64_t generation;
          std::map<std::string, std::shared_ptr<std::optional<declarative::Description>>> recipes;
      };

      bool edit(NavigationHistory&, NavigationOperation, NavigationDestination, NavigationHistory);
      NavigationResult resolve(NavigationEntry&);
      NavigationResult run(NavigationOperation,
        std::string = {},
        NavigationValues = {},
        NavigationValues = {},
        NavigationHistory = {},
        NavigationOptions = {});
      NavigationHistory history_;
      Router router_;
      std::map<std::string, Destination> destinations_;
      std::map<std::string, std::string> redirects_;
      std::string fallback_;
      declarative::State<std::uint64_t> revision_{0};
      declarative::State<std::string> failure_{""};
      std::map<std::string, std::weak_ptr<int>> mountedOutlets_;
      std::uint64_t request_{}, identity_{};
      bool busy_{};
      std::vector<std::uint64_t> retained_;
      std::map<std::uint64_t, Prepared> prepared_;
  };

  /// A logical ancestor for input delegation and local controller lookup.
  class LB_UI_API NavigationRegion : public Panel {
    public:
      void setController(std::shared_ptr<NavigationController> value);
      /// Find a matching ancestor, including the starting element.
      static std::shared_ptr<NavigationController> resolve(Element&, std::string_view name = {});
      bool onEvent(const Input&) override;

    protected:
      bool shortcut(const Input& e) override {
        return !parent() && context_ && !context_->focusManager().focused() && onEvent(e);
      }

    private:
      std::shared_ptr<NavigationController> controller_;
      core::EventConnection connection_;
  };

  /// Reactive branch owned by the declarative reconciler.
  struct LB_UI_API NavigationOutletView {
      std::weak_ptr<NavigationController> controller;
      std::string empty, name, error;
      std::shared_ptr<int> lifetime{std::make_shared<int>()};
      declarative::Description render();
  };
}  // namespace ladybyte::ui

namespace ladybyte::ui::declarative {
  /// Explicit controller binding allows links outside the outlet subtree.
  struct NavigationScopeProps {
      std::shared_ptr<NavigationController> controller;
      std::string id;
  };

  /// Own the supplied controller in a panel and forward navigation events.
  inline auto NavigationScope(NavigationScopeProps props, auto&&... children) {
    if (!props.controller) {
      throw std::invalid_argument("NavigationScope requires a controller");
    }
    return Element<NavigationRegion>(std::forward<decltype(children)>(children)...)
      .id(props.id)
      .template property<&NavigationRegion::setController>(props.controller,
        std::shared_ptr<NavigationController>{});
  }

  /// Bind to one controller and optionally display text before selection.
  struct NavigationOutletProps {
      std::shared_ptr<NavigationController> controller;
      std::string empty, name, error;
  };

  /// Mount one keyed, reactive outlet per controller.
  inline auto NavigationOutlet(NavigationOutletProps props) {
    if (!props.controller) {
      throw std::invalid_argument("NavigationOutlet requires a controller");
    }
    return Component<NavigationOutletView>(std::weak_ptr(props.controller),
      props.empty,
      props.name,
      props.error);
  }

  /// Link target, activation policy, appearance and per-request settings.
  struct NavigationLinkProps {
      std::shared_ptr<NavigationController> controller;
      std::string to;
      NavigationValues parameters;
      bool replace{}, prefix{}, disabled{};
      std::string classes, id;
      NavigationOptions options;
  };

  /// An ordinary Button with controller-derived styling and native activation.
  inline auto NavigationLink(NavigationLinkProps props, std::string_view text) {
    if (!props.controller || props.to.empty()) {
      throw std::invalid_argument("NavigationLink requires controller and to");
    }
    std::weak_ptr weak = props.controller;
    props.controller.reset();
    return Button(text)
      .id(props.id)
      .enabled(!props.disabled)
      .bind<&ui::Element::setClasses>(
        [weak, to = props.to, prefix = props.prefix, extra = props.classes] {
          std::vector<std::string> classes{"navigation-link"};
          if (!extra.empty()) {
            classes.push_back(extra);
          }
          if (auto c = weak.lock()) {
            if (auto* entry = c->current()) {
              auto path = entry->destination.substr(0, entry->destination.find('?'));
              if (entry->destination == to
                || (prefix && (path == to || path.starts_with(to == "/" ? "/" : to + "/")))) {
                classes.push_back("active-route");
              }
            }
          }
          return classes;
        },
        std::vector<std::string>{})
      .onClick([weak, props = std::move(props)] {
        if (auto c = weak.lock()) {
          c->open({props.to, props.parameters, {}},
            props.options,
            props.replace || c->replaceByDefault);
        }
      });
  }

  /// Use in a component initializer, outside tracked render functions.
  struct RouteProps {
      std::string path;
      NavigationController::Factory component;
      NavigationController::Guard enter, leave;
      NavigationRetention retention{NavigationRetention::Recreate};
      std::map<std::string, NavigationController::Factory> outlets;
  };

  inline RouteProps Route(RouteProps props) {
    return props;
  }

  /// Construct a local table of lazy destinations.
  inline auto Routes(std::same_as<RouteProps> auto... declarations) {
    auto owner = std::make_shared<NavigationController>();
    auto add = [&](RouteProps& route) {
      owner->add(route.path,
        {route.component, route.enter, route.leave, route.retention, route.outlets});
    };
    (add(declarations), ...);
    return owner;
  }
}  // namespace ladybyte::ui::declarative
