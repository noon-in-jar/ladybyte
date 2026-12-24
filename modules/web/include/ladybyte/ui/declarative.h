#pragma once
#include <ladybyte/ui/declarative/state.h>

#include <cmath>
#include <functional>
#include <limits>
#include <optional>
#include <source_location>
#include <stdexcept>
#include <string>
#include <typeindex>

namespace ladybyte::ui {
  struct Clicked {};

  struct ValueChanged {
      double value;
  };

  struct Range {
      double minimum = 0, maximum = 100, step = 1;
      bool operator==(const Range&) const = default;
  };

  struct Size {
      float width{}, height{};
      bool operator==(const Size&) const = default;
  };

  struct Insets {
      float left{}, top{}, right{}, bottom{};
      bool operator==(const Insets&) const = default;
  };

  constexpr float unbounded = std::numeric_limits<float>::infinity();

  struct Constraints {
      Size min{}, max{unbounded, unbounded};
      bool operator==(const Constraints&) const = default;
  };
  enum class Align {
    Start,
    Center,
    End,
    Stretch
  };

  struct Box {
      Constraints limits;
      Insets margin{};
      bool expand{};
      Align align = Align::Stretch;
      bool operator==(const Box&) const = default;
  };

  namespace declarative {
    enum class Kind {
      panel,
      toolbar,
      label,
      button,
      image,
      slider,
      progress,
      component
    };

    struct Description {
        using Render = std::function<Description()>;
        using Sheets = std::vector<std::string>;
        Kind kind;
        std::type_index type;
        std::source_location location;
        std::optional<std::string> identity;
        std::function<Render()> instantiate;
        std::vector<Description> children;
        Sheets globals;
        std::optional<Sheets> scoped;
        std::string publicId, accessible, classesValue, declarations, uri, alternative;
        Box layout;
        Range bounds;
        std::function<std::string()> readText;
        std::function<bool()> readVisible, readEnabled;
        std::function<double()> readValue;
        std::function<void()> click;
        std::function<void(const ValueChanged&)> change, input;

        Description(Kind kind, std::type_index type)
          : kind(kind),
            type(type) {
        }

        void styles(const Sheets& global, const Sheets& local) {
          globals.insert(globals.end(), global.begin(), global.end());
          if (!scoped) {
            scoped = local;
          }
        }
    };

    template <Kind K>
    struct Builder : Description {
        static constexpr bool numeric = K == Kind::slider || K == Kind::progress;
        static constexpr bool textual = K == Kind::label || K == Kind::button;

        Builder()
          : Description(K, typeid(Builder)) {
        }

        Builder&& key(std::string value,
          std::source_location source = std::source_location::current()) && {
          location = source;
          identity = std::move(value);
          return std::move(*this);
        }

        Builder&& key(std::integral auto value,
          std::source_location source = std::source_location::current()) && {
          return std::move(*this).key(std::to_string(value), source);
        }

        Builder&& accessibleName(std::string value) && {
          accessible = std::move(value);
          return std::move(*this);
        }

        Builder&& id(std::string value) && {
          publicId = std::move(value);
          return std::move(*this);
        }

        Builder&& classes(std::string_view value) && {
          classesValue = value;
          return std::move(*this);
        }

        Builder&& addClass(std::string_view value) && {
          if (!classesValue.empty()) {
            classesValue += ' ';
          }
          classesValue += value;
          return std::move(*this);
        }

        Builder&& css(std::string_view value) && {
          declarations = value;
          return std::move(*this);
        }

        Builder&& box(Box value) && {
          layout = value;
          return std::move(*this);
        }

        Builder&& expand() && {
          layout.expand = true;
          return std::move(*this);
        }

        Builder&& visible(bool value) && {
          readVisible = [value] {
            return value;
          };
          return std::move(*this);
        }

        Builder&& enabled(bool value) && {
          readEnabled = [value] {
            return value;
          };
          return std::move(*this);
        }

        Builder&& bindVisible(State<bool> value) && {
          readVisible = [value] {
            return value.get();
          };
          return std::move(*this);
        }

        Builder&& bindEnabled(State<bool> value) && {
          readEnabled = [value] {
            return value.get();
          };
          return std::move(*this);
        }

        Builder&& text(std::string_view value) &&
          requires textual
        {
          readText = [s = std::string(value)] {
            return s;
          };
          return std::move(*this);
        }

        template <std::invocable F>
        Builder&& bindText(F read) &&
          requires textual
        {
          readText = [read] {
            return std::string(read());
          };
          return std::move(*this);
        }

        template <class T>
        Builder&& bindText(State<T> value, auto format) &&
          requires textual
        {
          return std::move(*this).bindText([value, format] {
            return format(value.get());
          });
        }

        template <class T>
        Builder&& bindText(State<T> value) &&
          requires textual
        {
          return std::move(*this).bindText(value, [](const T& v) {
            if constexpr (std::constructible_from<std::string, const T&>) {
              return std::string(v);
            } else {
              return std::to_string(v);
            }
          });
        }

        Builder&& range(Range value) &&
          requires numeric
        {
          bounds = value;
          return std::move(*this);
        }

        Builder&& value(double value) &&
          requires numeric
        {
          readValue = [value] {
            return value;
          };
          return std::move(*this);
        }

        template <class T>
        Builder&& bindValue(State<T> value) &&
          requires numeric
        {
          readValue = [value] {
            return double(value.get());
          };
          return std::move(*this);
        }

        Builder&& source(std::string value) &&
          requires(K == Kind::image)
        {
          uri = std::move(value);
          return std::move(*this);
        }

        Builder&& alt(std::string value) &&
          requires(K == Kind::image)
        {
          alternative = std::move(value);
          return std::move(*this);
        }

        Builder&& onClick(auto callback) &&
          requires(K == Kind::button)
        {
          if constexpr (std::invocable<decltype(callback)&, const Clicked&>) {
            click = [fn = std::move(callback)]() mutable {
              fn(Clicked{});
            };
          } else {
            click = std::move(callback);
          }
          return std::move(*this);
        }

        Builder&& onChange(auto callback) &&
          requires(K == Kind::slider)
        {
          change = std::move(callback);
          return std::move(*this);
        }

        Builder&& onInput(auto callback) &&
          requires(K == Kind::slider)
        {
          input = std::move(callback);
          return std::move(*this);
        }

        template <class Event>
        Builder&& on(auto callback) && {
          if constexpr (std::same_as<Event, Clicked>) {
            return std::move(*this).onClick(std::move(callback));
          } else {
            static_assert(std::same_as<Event, ValueChanged>, "Use Clicked or ValueChanged on web");
            return std::move(*this).onChange(std::move(callback));
          }
        }
    };

    template <class C>
    struct Component : Description {
        explicit Component(auto... args)
          : Description(Kind::component, typeid(C)) {
          instantiate = [... args = std::move(args)] {
            return [instance = std::make_shared<C>(args...)]() -> Description {
              return instance->render();
            };
          };
        }

        Component&& key(std::string value,
          std::source_location source = std::source_location::current()) && {
          location = source;
          identity = std::move(value);
          return std::move(*this);
        }

        Component&& key(std::integral auto value,
          std::source_location source = std::source_location::current()) && {
          return std::move(*this).key(std::to_string(value), source);
        }
    };

    /// Annotate a single description or each root of a fragment.
    template <class T>
    T withStyles(T value,
      const std::vector<std::string>& globals,
      const std::vector<std::string>& scoped) {
      if constexpr (std::same_as<T, std::vector<Description>>) {
        for (auto& item : value) {
          item.styles(globals, scoped);
        }
      } else {
        value.styles(globals, scoped);
      }
      return value;
    }

    namespace detail {
      inline void collect(std::vector<Description>& out, Description child) {
        out.push_back(std::move(child));
      }

      inline void collect(std::vector<Description>& out, std::vector<Description> children) {
        for (auto& child : children) {
          out.push_back(std::move(child));
        }
      }
    }  // namespace detail

    /// Flatten descriptions into an ordered sibling group without creating a widget.
    inline std::vector<Description> Fragment(auto&&... children) {
      std::vector<Description> result;
      (detail::collect(result, std::forward<decltype(children)>(children)), ...);
      return result;
    }

    /// Evaluate the child factory only if selected.
    inline std::vector<Description> If(bool condition, auto&& make) {
      if (condition) {
        return Fragment(make());
      }
      return {};
    }

    /// Evaluate exactly one factory. Either can return a fragment.
    inline std::vector<Description> IfElse(bool condition, auto&& yes, auto&& no) {
      return condition ? Fragment(yes()) : Fragment(no());
    }

    /// Materialize children in iteration order.
    inline std::vector<Description> ForEach(auto&& items, auto&& make) {
      std::vector<Description> result;
      if constexpr (std::ranges::sized_range<decltype(items)>) {
        result.reserve(std::ranges::size(items));
      }
      for (auto&& item : items) {
        detail::collect(result, make(item));
      }
      return result;
    }

    inline auto Panel(auto&&... children) {
      Builder<Kind::panel> result;
      result.children = Fragment(std::forward<decltype(children)>(children)...);
      return result;
    }

    inline auto Toolbar(auto&&... children) {
      Builder<Kind::toolbar> result;
      result.children = Fragment(std::forward<decltype(children)>(children)...);
      return result;
    }

    inline auto Label(std::string_view text = {}) {
      return Builder<Kind::label>().text(text);
    }

    inline auto Button(std::string_view text = {}) {
      return Builder<Kind::button>().text(text);
    }

    inline auto Slider() {
      return Builder<Kind::slider>();
    }

    inline auto ProgressBar() {
      return Builder<Kind::progress>();
    }

    inline auto Image() {
      return Builder<Kind::image>();
    }

    void setContent(Description root);
    void unmount();
    void update();

    template <class C>
    void mount(auto&&... args) {
      setContent(Component<C>(std::forward<decltype(args)>(args)...));
    }
  }  // namespace declarative
}  // namespace ladybyte::ui
