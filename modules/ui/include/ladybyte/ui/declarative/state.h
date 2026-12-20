#pragma once

#include <algorithm>
#include <concepts>
#include <memory>
#include <utility>
#include <vector>

namespace ladybyte::ui::declarative {
  namespace detail {
    // Nodes stay at stable addresses when a parent reorders its children.
    // Mark only paths to changed readers, stopping at an already marked path.
    struct Branch {
        Branch* parent{};
        bool dirty{};

        void mark() {
          for (auto* node = this; node && !node->dirty; node = node->parent) {
            node->dirty = true;
          }
        }
    };

    struct Dependency {
        Branch& pending;
        bool dirty{};
    };

    // One token per evaluation. Replacing it drops even conditional reads.
    inline thread_local std::shared_ptr<Dependency> collecting;

    struct Evaluation {
        std::shared_ptr<Dependency> outer;

        Evaluation(std::shared_ptr<Dependency>& token, Branch& pending)
          : outer(std::move(collecting)) {
          token = collecting = std::make_shared<Dependency>(pending);
        }

        ~Evaluation() {
          collecting = std::move(outer);
        }
    };
  }  // namespace detail

  /// Shared main-thread value. Copies observe the same storage.
  template <class T>
  class State {
      struct Storage {
          T value;
          std::vector<std::weak_ptr<detail::Dependency>> readers;

          explicit Storage(T value)
            : value(std::move(value)) {
          }
      };

      std::shared_ptr<Storage> data_;

    public:
      /// Own the initial value.
      explicit State(T value)
        : data_(std::make_shared<Storage>(std::move(value))) {
      }

      /// Borrow the value and track the current render or binding.
      const T& get() const {
        if (auto& token = detail::collecting) {
          auto& readers = data_->readers;
          std::erase_if(readers, [](auto& reader) {
            return reader.expired();
          });
          if (std::ranges::none_of(readers, [&](auto& reader) {
                return reader.lock() == token;
              })) {
            readers.push_back(token);
          }
        }
        return data_->value;
      }

      /// Schedule dependent evaluations once, skipping comparable equal values.
      void set(T value) const {
        if constexpr (std::equality_comparable<T>) {
          if (data_->value == value) {
            return;
          }
        }
        data_->value = std::move(value);
        for (auto& reader : data_->readers) {
          if (auto token = reader.lock()) {
            token->dirty = true;
            token->pending.mark();
          }
        }
      }
  };
}  // namespace ladybyte::ui::declarative
