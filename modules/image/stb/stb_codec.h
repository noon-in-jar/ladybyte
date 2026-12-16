#pragma once

#include <ladybyte/image/detail/codec.h>

namespace ladybyte::image::detail {
	class StbCodec final : public Codec {
	public:
		std::span<const FormatCapabilities> capabilities() const noexcept override;
		ImageFormat detect(std::span<const std::byte> data) const noexcept override;
		core::Result<ImageFileInfo, ImageError> probe(std::span<const std::byte> data,
		                                              const DecodeLimits& limits) const override;
		core::Result<Image, ImageError> decode(std::span<const std::byte> data,
		                                       const DecodeOptions& options) const override;
		core::Result<core::memory::Buffer, ImageError>
		encode(ImageView image, const EncodeOptions& options) const override;
	};
}  // namespace ladybyte::image::detail
