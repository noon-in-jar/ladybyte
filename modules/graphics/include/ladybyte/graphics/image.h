#pragma once
#include <ladybyte/core/geometry.h>

#include <cmath>
#include <cstdint>
#include <memory>
#include <span>
#include <stdexcept>
#include <vector>

namespace ladybyte::graphics {
  /// Immutable, tightly packed premultiplied 0xAARRGGBB pixels in native word order.
  class ImageData final {
    public:
      /// Take ownership of exactly width * height pixels at the given pixels per logical unit.
      ImageData(core::Size<int> size, std::vector<std::uint32_t> pixels, float density = 1)
        : size_(size),
          pixels_(std::move(pixels)),
          density_(density) {
        if (size.width <= 0 || size.height <= 0 || !std::isfinite(density) || density <= 0
          || pixels_.size() / size.width != static_cast<std::size_t>(size.height)
          || pixels_.size() % size.width != 0) {
          throw std::invalid_argument("Invalid image dimensions or density");
        }
      }

      /// Physical dimensions.
      core::Size<int> size() const {
        return size_;
      }

      /// Pixels per logical unit.
      float density() const {
        return density_;
      }

      /// Borrow until resource destruction.
      std::span<const std::uint32_t> pixels() const {
        return pixels_;
      }

    private:
      core::Size<int> size_;
      std::vector<std::uint32_t> pixels_;
      float density_;
  };

  /// Shared by elements and recorded frames.
  using ImageResource = std::shared_ptr<const ImageData>;

  /// Sampling during image scaling.
  enum class Filter {
    Nearest,
    Bilinear
  };

  /// Sample a pixel rectangle into a logical destination.
  struct DrawImage {
      ImageResource image;
      core::Rect<int> source;
      core::Rect<float> destination;
      float opacity = 1;
      Filter filter = Filter::Bilinear;
  };
}  // namespace ladybyte::graphics
