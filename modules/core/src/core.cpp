#include "ladybyte_version.h"
#include <ladybyte/core.h>

namespace ladybyte::core {

	const char *version() noexcept {
		return LADYBYTE_BUILD_VERSION;
	}

} // namespace ladybyte::core
