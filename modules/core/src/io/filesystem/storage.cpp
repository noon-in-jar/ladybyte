#include <ladybyte/core/io/filesystem/storage.h>

#include <cstdint>
#include <system_error>

namespace ladybyte::core::io::filesystem {
	std::optional<std::filesystem::space_info> storageInfo(const std::filesystem::path& path) {
#if defined(__EMSCRIPTEN__)
		(void)path;
		return std::nullopt;
#else
		std::error_code error;
		auto space = std::filesystem::space(path, error);
		constexpr auto unknown = std::uintmax_t(-1);
		if (error || space.capacity == unknown || space.free == unknown ||
		    space.available == unknown) {
			return std::nullopt;
		}
		return space;
#endif
	}

}  // namespace ladybyte::core::io::filesystem
