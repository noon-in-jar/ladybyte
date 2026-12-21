#include <ladybyte/graphics/png.h>

#include <cairo.h>
#include <cstring>
#include <fstream>

namespace ladybyte::graphics {
  namespace {
    core::Result<ImageResource, std::string>
    decode(cairo_read_func_t read, void* data, float density) {
      if (!std::isfinite(density) || density <= 0) {
        return std::unexpected("Invalid image density");
      }
      std::unique_ptr<cairo_surface_t, decltype(&cairo_surface_destroy)> surface(
        cairo_image_surface_create_from_png_stream(read, data),
        cairo_surface_destroy);
      auto* image = surface.get();
      auto status = cairo_surface_status(image);
      if (status != CAIRO_STATUS_SUCCESS) {
        return std::unexpected(cairo_status_to_string(status));
      }
      auto format = cairo_image_surface_get_format(image);
      if (format != CAIRO_FORMAT_ARGB32 && format != CAIRO_FORMAT_RGB24) {
        return std::unexpected("Unsupported PNG pixel format");
      }
      core::Size<int> size{cairo_image_surface_get_width(image),
        cairo_image_surface_get_height(image)};
      cairo_surface_flush(image);
      auto* bytes = cairo_image_surface_get_data(image);
      auto stride = cairo_image_surface_get_stride(image);
      std::vector<std::uint32_t> pixels(static_cast<std::size_t>(size.width) * size.height);
      for (int y = 0; y < size.height; ++y) {
        auto row = static_cast<std::size_t>(y);
        std::memcpy(pixels.data() + row * size.width,
          bytes + row * stride,
          size.width * sizeof(std::uint32_t));
      }
      if (format == CAIRO_FORMAT_RGB24) {
        for (auto& pixel : pixels) {
          pixel |= 0xff000000u;
        }
      }
      return std::make_shared<const ImageData>(size, std::move(pixels), density);
    }
  }  // namespace

  core::Result<ImageResource, std::string> decodePng(std::span<const std::byte> bytes,
    float density) {
    return decode(
      [](void* data, unsigned char* out, unsigned int count) {
        auto& remaining = *static_cast<std::span<const std::byte>*>(data);
        if (count > remaining.size()) {
          return CAIRO_STATUS_READ_ERROR;
        }
        std::memcpy(out, remaining.data(), count);
        remaining = remaining.subspan(count);
        return CAIRO_STATUS_SUCCESS;
      },
      &bytes,
      density);
  }

  core::Result<ImageResource, std::string> loadPng(const std::filesystem::path& path,
    float density) {
    std::ifstream file(path, std::ios::binary);
    if (!file) {
      return std::unexpected("Unable to open PNG");
    }
    return decode(
      [](void* data, unsigned char* out, unsigned int count) {
        auto& stream = *static_cast<std::ifstream*>(data);
        return stream.read(reinterpret_cast<char*>(out), count) ? CAIRO_STATUS_SUCCESS
                                                                : CAIRO_STATUS_READ_ERROR;
      },
      &file,
      density);
  }
}  // namespace ladybyte::graphics
