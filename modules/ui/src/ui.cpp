#include <ladybyte/core/memory/allocator.h>
#include <ladybyte/image/image_decoder.h>
#include <ladybyte/ui.h>

#include <fstream>

namespace ladybyte::ui {
	namespace {
		image::ImageInfo imageInfo(graphics::PixelLayout layout) {
			return {layout.width,
			        layout.height,
			        layout.format,
			        image::ChannelModel::RGBA,
			        layout.color_space,
			        layout.alpha_mode,
			        layout.origin};
		}

		image::DecodeOptions decodeOptions() {
			image::DecodeOptions options;
			options.pixel_format = image::PixelFormat::RGBA8;
			options.limits.max_input_bytes = 64 << 20;
			options.limits.max_width = options.limits.max_height = 32767;
			return options;
		}

		core::Result<Image, image::ImageError>
		toSurface(core::Result<image::Image, image::ImageError> decoded) {
			if (!decoded) {
				return std::unexpected(decoded.error());
			}
			return Image::fromImage(decoded->const_view());
		}

		Image orEmpty(core::Result<Image, image::ImageError> result) {
			return result ? std::move(*result) : Image{};
		}

		Image decodeSurface(core::ByteView bytes) {
			return orEmpty(ImageLoader::decodeImage(bytes));
		}

	}  // namespace

	ImageData Image::pixels() const {
		const auto buffer = canvas::Surface::pixels();
		return {static_cast<int>(buffer.layout.width),
		        static_cast<int>(buffer.layout.height),
		        static_cast<int>(buffer.layout.stride),
		        buffer.bytes};
	}

	core::Result<Image, image::ImageError> Image::fromImage(image::ImageView source) {
		auto surface = canvas::Surface::fromImage(source);
		if (!surface) {
			return std::unexpected(surface.error());
		}
		return Image(std::move(*surface));
	}

	Image ImageLoader::raw(ImageData pixels) {
		if (!pixels.valid()) {
			return {};
		}
		const auto buffer = pixels.pixel_buffer();
		auto view =
		    image::ImageView::create(buffer.bytes, imageInfo(buffer.layout), buffer.layout.stride);
		return view ? orEmpty(Image::fromImage(*view)) : Image{};
	}

	Image ImageLoader::png(core::ByteView bytes) {
		auto options = decodeOptions();
		options.format_hint = image::ImageFormat::Png;
		return orEmpty(toSurface(image::ImageDecoder::decode(bytes, options)));
	}

	core::Result<Image, image::ImageError> ImageLoader::decodeImage(core::ByteView bytes) {
		return toSurface(image::ImageDecoder::decode(bytes, decodeOptions()));
	}

	core::Result<Image, image::ImageError>
	ImageLoader::loadImage(const std::filesystem::path& path) {
		return toSurface(image::ImageDecoder::load(path, decodeOptions()));
	}

	ImageLoader::ImageLoader()
	    : decode(decodeSurface) {}

	Image ImageLoader::file(const std::filesystem::path& path) const {
		// The default decoder can use the Image module's bounded file reader.
		if (const auto target = decode.target<decltype(&decodeSurface)>();
		    target && *target == decodeSurface) {
			return orEmpty(loadImage(path));
		}
		std::ifstream in(path, std::ios::binary | std::ios::ate);
		auto n = in.tellg();
		if (!decode || n <= 0 || n > 64 << 20) {
			return {};
		}
		core::memory::System memory;
		std::pmr::vector<core::Byte> bytes(core::Size(n), &memory);
		if (!in.seekg(0).read(reinterpret_cast<char*>(bytes.data()), n)) {
			return {};
		}
		return decode(bytes);
	}

	Image ImageCache::load(const std::filesystem::path& path) {
		if (auto it = entries.find(path); it != entries.end()) {
			return it->second;
		}
		auto image = orEmpty(ImageLoader::loadImage(path));
		auto n = image.pixels().bytes.size();
		if (n && n <= budget) {
			while (used > budget - n || entries.size() >= 256) {
				used -= entries.begin()->second.pixels().bytes.size();
				entries.erase(entries.begin());
			}
			entries.emplace(path, image);
			used += n;
		}
		return image;
	}
}  // namespace ladybyte::ui
