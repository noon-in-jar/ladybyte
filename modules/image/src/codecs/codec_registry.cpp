#include "../../stb/stb_codec.h"

namespace ladybyte::image::detail {
	const Codec& codec() noexcept {
		static const StbCodec stb;
		return stb;
	}
}  // namespace ladybyte::image::detail
