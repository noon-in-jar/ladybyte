#pragma once
#include <ladybyte/app/window.h>

namespace ladybyte::app::detail {

	struct Surface {
		explicit Surface(WindowBackend type) : backend(type) {
		}
		virtual ~Surface()		   = default;
		virtual bool		poll() = 0;
		const WindowBackend backend;
	};

	using Owned = std::unique_ptr<Surface>;
	Owned createNative(const WindowConfig &);
	Owned createWayland(const WindowConfig &);
	Owned createX11(const WindowConfig &);

} // namespace ladybyte::app::detail
