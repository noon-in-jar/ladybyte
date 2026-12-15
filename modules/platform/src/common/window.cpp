#include <ladybyte/core/types.h>
#include <cstring>
#include <ladybyte/app/detail/surface.h>
#include <ladybyte/core/io/logging/log_id.h>
#include <limits>

namespace ladybyte::app {

	Window::Window() = default;
	bool Window::perform(WindowAction action) {
		return surface_ && surface_->perform(action);
	}
	void Window::requestRedraw() {
		if (surface_)
			surface_->requestRedraw();
	}
	PixelBuffer Window::framebuffer() const {
		return surface_ ? surface_->framebuffer() : PixelBuffer{};
	}
	Presentation Window::present(PixelBuffer p) {
		if (!p.valid())
			return Presentation::invalid;
		if (!surface_ || !surface_->available())
			return Presentation::unavailable;
		p.bytes = p.bytes.first(core::Size(p.stride) * p.height);
		try {
			if (p.format == PixelFormat::argb32Premultiplied &&
				p.stride == 4 * p.width)
				return surface_->present(p);
			std::vector<core::u32> packed(p.width * p.height);
			const auto pixels = p.pixel_buffer();
			for (int y = 0; y < p.height; y++) {
				auto row = reinterpret_cast<const unsigned char *>(
					pixels.row(y).data());
				auto out = packed.data() + y * p.width;
				if (p.format == PixelFormat::argb32Premultiplied)
					std::memcpy(out, row, p.width * 4);
				else
					for (int x = 0; x < p.width; x++, row += 4)
						out[x] = graphics::premultiply_argb32(
							row[0], row[1], row[2], row[3]);
			}
			return surface_->present({p.width, p.height, p.width * 4,
									  std::as_bytes(std::span(packed))});
		} catch (const std::bad_alloc &) {
			return Presentation::failed;
		}
	}
	Window::~Window() {
		close();
	}
	bool Window::attach(const WindowConfig &config, EventQueue &sink,
						WindowId id) {
		if (!open(config)) {
			core::io::logging::getLogger("Ladybyte")
				.log(core::io::logging::LogLevel::Error,
					 "Window backend initialization failed");
			return false;
		}
		auto &s = *surface_;
		s.sink	= &sink;
		s.id	= id;
		s.emit(WindowCreated{config.width, config.height});
		if (s.available())
			s.emit(SurfaceCreated{});
		s.attached();
		core::io::logging::logId(core::io::logging::LogLevel::Info, "Opened backend ",
							static_cast<unsigned>(s.backend));
		return true;
	}

	bool Window::open(const WindowConfig &config) {
		// Keep four-byte strides and buffer sizes representable by native
		// signed APIs.
		if (surface_ || config.width <= 0 || config.height <= 0 ||
			config.width >
				std::numeric_limits<int>::max() / 4 / config.height ||
			config.width > 32767 || config.height > 32767 ||
			config.title.contains('\0')) {
			return false;
		}
#ifndef LADYBYTE_WINDOWS
		if (config.rawMouse)
			return false;
#endif
#ifndef LADYBYTE_WEB
		if (config.fullscreenOnPress || config.lockPointerOnPress)
			return false;
#endif
		if (config.backend == WindowBackend::Headless) {
			if (config.rawMouse || config.fullscreenOnPress ||
				config.lockPointerOnPress)
				return false;
			surface_ = std::make_unique<detail::Headless>();
			return true;
		}
#if defined(LADYBYTE_HEADLESS_ONLY)
		return false;
#elif defined(LADYBYTE_WAYLAND) || defined(LADYBYTE_X11)
		const bool automatic = config.backend == WindowBackend::Automatic;
#ifdef LADYBYTE_WAYLAND
		if (automatic || config.backend == WindowBackend::Wayland)
			surface_ = detail::createWayland(config);
#endif
#ifdef LADYBYTE_X11
		if (!surface_ && (automatic || config.backend == WindowBackend::X11))
			surface_ = detail::createX11(config);
#endif
#else
		surface_ = detail::createNative(config);
#endif
		return surface_ != nullptr;
	}

	bool Window::poll() {
		if (surface_ && !surface_->poll())
			close();
		return surface_ != nullptr;
	}

	void Window::close() noexcept {
		if (surface_ && surface_->sink) {
			if (surface_->available())
				surface_->emit(SurfaceDestroyed{});
			surface_->emit(WindowDestroyed{});
			surface_->sink = nullptr;
			core::io::logging::logId(core::io::logging::LogLevel::Info, "Closed window ",
								surface_->id);
		}
		surface_.reset();
	}

	WindowBackend Window::backend() const noexcept {
		return surface_ ? surface_->backend : WindowBackend::Automatic;
	}

} // namespace ladybyte::app

namespace ladybyte::app {
	PlatformCapabilities capabilities(WindowBackend type) {
		switch (type) {
			case WindowBackend::Headless:
				return {.blockingWait = true, .closeCancellation = true};
#ifdef LADYBYTE_WINDOWS
			case WindowBackend::Win32:
				return {.native			   = true,
						.blockingWait	   = true,
						.closeCancellation = true,
						.keyboard		   = true,
						.pointer		   = true,
						.text			   = true,
						.composition	   = true,
						.scale			   = true,
						.rawMouse		   = true};
#elif defined(LADYBYTE_MACOS)
			case WindowBackend::Cocoa:
				return {.native			   = true,
						.blockingWait	   = true,
						.closeCancellation = true,
						.keyboard		   = true,
						.pointer		   = true,
						.text			   = true,
						.composition	   = true,
						.scale			   = true};
#elif defined(LADYBYTE_WEB)
			case WindowBackend::Web:
				return {.native			= true,
						.hostControlled = true,
						.keyboard		= true,
						.pointer		= true,
						.touch			= true,
						.text			= true,
						.composition	= true,
						.scale			= true,
						.gestureActions = true};
#elif defined(LADYBYTE_IOS)
			case WindowBackend::UIKit:
				return {.native			= true,
						.hostControlled = true,
						.keyboard		= true,
						.touch			= true,
						.text			= true,
						.scale			= true};
#elif defined(LADYBYTE_ANDROID)
			case WindowBackend::Android:
				return {.native			= true,
						.hostControlled = true,
						.keyboard		= true,
						.touch			= true,
						.scale			= true};
#endif
#ifdef LADYBYTE_X11
			case WindowBackend::X11:
				return {.native			   = true,
						.blockingWait	   = true,
						.closeCancellation = true,
						.keyboard		   = true,
						.pointer		   = true,
#ifdef LADYBYTE_XINPUT2
						.touch = true,
#endif
						.text = true};
#endif
#ifdef LADYBYTE_WAYLAND
			case WindowBackend::Wayland:
				return {.native			   = true,
						.blockingWait	   = true,
						.closeCancellation = true,
						.keyboard		   = true,
						.pointer		   = true,
						.touch			   = true,
						.text			   = true,
#ifdef LADYBYTE_TEXT_INPUT_V3
						.composition = true,
#endif
						.scale = true};
#endif
			default:
				return {};
		}
	}
#ifndef LADYBYTE_HOSTED
	std::unique_ptr<detail::FrameDriver>
	detail::schedule(std::function<bool()>) {
		return {};
	}
#else
	std::shared_ptr<detail::Waiter> detail::createWaiter() {
		return {};
	}
#endif
#if defined(LADYBYTE_HEADLESS_ONLY)
	std::shared_ptr<detail::Waiter> detail::createWaiter() {
		return {};
	}
#endif
} // namespace ladybyte::app
