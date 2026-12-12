#include <ladybyte/core.h>
#include "ladybyte_version.h"

namespace ladybyte::core {

const char* version() noexcept {
    return LADYBYTE_BUILD_VERSION;
}

} // namespace ladybyte::core
