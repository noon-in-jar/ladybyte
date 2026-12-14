#pragma once

#include <ladybyte/image/image_info.h>

namespace ladybyte::image::detail {
	ImageError	 validate(const ImageInfo &info) noexcept;
	ChannelModel model_for(PixelFormat format, bool grayscale = false) noexcept;
} // namespace ladybyte::image::detail
