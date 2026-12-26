#pragma once
#include <concepts>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>

namespace ladybyte::ui {
  /// Use intrinsic units, distort to fill, fit entirely, or crop to fill.
  enum class ImageFit { Natural, Stretch, Contain, Cover };

  namespace detail {
    /// Portable image resources are canonical public bundle URIs, never
    /// filesystem paths, remote URLs, CSS url() expressions or data URLs.
    inline void validateImageUri(std::string_view uri) {
      if (uri.empty()) return;
      auto path = uri;
      if (path.starts_with("app://")) path.remove_prefix(6);
      else if (path.starts_with("builtin://")) path.remove_prefix(10);
      else throw std::invalid_argument("Expected app:// or builtin:// image resource URI");
      constexpr std::string_view initial = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_~-";
      constexpr std::string_view rest = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_.~-";
      if (path.size() > 4096) throw std::invalid_argument("Image resource URI too long");
      for (;;) {
        const auto end = path.find('/');
        const auto part = path.substr(0, end);
        if (part.empty() || part.size() > 255 || initial.find(part.front()) == initial.npos
          || part.find_first_not_of(rest) != rest.npos || part.back() == '.')
          throw std::invalid_argument("Invalid image resource URI");
        if (end == path.npos) break;
        path.remove_prefix(end + 1);
      }
    }

    /// The common URI, semantic alternative text and scaling policy.
    /// Decoding, lookup, drawing and intrinsic sizing belong to renderers.
    class ImageModel {
      public:
        virtual ~ImageModel() = default;

        const std::string& sourceUri() const { return uri_; }
        const std::string& alt() const { return alt_; }
        ImageFit fit() const { return fit_; }

        // A constrained convenience overload leaves native setSource({}) and
        // setSource(nullptr) unambiguously on the decoded-resource overload.
        template <std::convertible_to<std::string_view> S>
        void setSource(S&& value) {
          if constexpr (std::is_pointer_v<std::remove_reference_t<S>>) {
            if (!value) throw std::invalid_argument("Null image URI");
          }
          setSourceUri(std::string(std::string_view(std::forward<S>(value))));
        }

        void setSourceUri(std::string value) {
          validateImageUri(value);
          uriChanging(value);
          uri_ = std::move(value);
        }

        void setAlt(std::string value) {
          if (value.contains('\0')) throw std::invalid_argument("Invalid image alternative text");
          altChanging(value);
          alt_ = std::move(value);
        }

        void setFit(ImageFit value) {
          switch (value) {
            case ImageFit::Natural: case ImageFit::Stretch:
            case ImageFit::Contain: case ImageFit::Cover: break;
            default: throw std::invalid_argument("Invalid image fit");
          }
          fitChanging(value);
          fit_ = value;
        }

      protected:
        void forgetUri() { uri_.clear(); }

      private:
        virtual void uriChanging(const std::string&) = 0;
        virtual void altChanging(const std::string&) {}
        virtual void fitChanging(ImageFit) = 0;
        std::string uri_, alt_;
        ImageFit fit_ = ImageFit::Contain;
    };
  }
}
