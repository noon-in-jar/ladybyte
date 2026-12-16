#include <ladybyte/image/image_operations.h>

namespace ladybyte::image {
	core::Result<Image, ImageError> crop(ImageView source, const ImageRegion& region) {
		return source.subview(region.x, region.y, region.width, region.height)
		    .and_then([](ImageView view) {
			    return Image::copy_from(view);
		    });
	}
}  // namespace ladybyte::image
