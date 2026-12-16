#pragma once

#include <ladybyte/image/formats.h>
#include <ladybyte/image/image_decoder.h>
#include <ladybyte/image/image_encoder.h>

namespace ladybyte::image::detail {
	class Codec {
	public:
		virtual ~Codec() = default;
		virtual std::span<const FormatCapabilities> capabilities() const noexcept = 0;
		virtual ImageFormat detect(std::span<const std::byte>) const noexcept = 0;
		virtual core::Result<ImageFileInfo, ImageError> probe(std::span<const std::byte>,
		                                                      const DecodeLimits&) const = 0;
		virtual core::Result<Image, ImageError> decode(std::span<const std::byte>,
		                                               const DecodeOptions&) const = 0;
		virtual core::Result<core::memory::Buffer, ImageError>
		encode(ImageView, const EncodeOptions&) const = 0;
	};

	const Codec& codec() noexcept;
	ImageFormat detect_signature(std::span<const std::byte>) noexcept;
}  // namespace ladybyte::image::detail
