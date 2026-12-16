#include <ladybyte/core/assert.h>
#include <ladybyte/core/io/logging/log_id.h>
#include <ladybyte/core/types.h>

#include <array>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <mutex>
#include <string_view>

#include <detail/event_runtime.h>
#include <detail/identity_allocator.h>
#include <detail/linux/connection.h>

namespace ladybyte::platform {

#if defined(LADYBYTE_WAYLAND) && defined(LADYBYTE_X11)
	namespace {
		std::string_view displayEnvironment(const char* name) {
			const auto* value = std::getenv(name);
			return value ? std::string_view(value) : std::string_view{};
		}

		bool preferX11() {
			const auto session = displayEnvironment("XDG_SESSION_TYPE");
			if (session == "x11" || session == "wayland") {
				return session == "x11";
			}
			return displayEnvironment("WAYLAND_DISPLAY").empty() &&
			       displayEnvironment("WAYLAND_SOCKET").empty() &&
			       !displayEnvironment("DISPLAY").empty();
		}
	}  // namespace
#endif

	void detail::Surface::notifyRedraw() noexcept {
		try {
			if (context) {
				emit(WindowRedrawRequested{});
			} else {
				requestRedraw();
			}
		} catch (...) {
			using namespace core::io::logging;
			getLogger("Ladybyte").log(LogLevel::Error, "Native redraw callback failed");
		}
	}

	Window::Window(Context& context)
	    : context_(context) {}

	PlatformCapabilities Window::features() const {
		return context_.is_main_thread() && surface_ ? surface_->features()
		                                             : PlatformCapabilities{};
	}

	bool Window::onRedraw(std::weak_ptr<std::function<void()>> callback) {
		if (!context_.is_main_thread() || !surface_ || !surface_->redraw.expired()) {
			return false;
		}
		surface_->redraw = std::move(callback);
		return true;
	}

	bool Window::keyboardVisible(bool visible) {
		return context_.is_main_thread() && surface_ && surface_->keyboardVisible(visible);
	}

	void Window::resolveCloseRequest(bool accept) {
		if (!context_.is_main_thread() || !surface_) {
			return;
		}
		if (accept) {
			close();
		} else {
			surface_->closeRequested = false;
			state_.closeRequested = false;
		}
	}

	struct EventWaiter::Bridge final : WakeTarget {
		std::mutex mutex;
		std::shared_ptr<detail::Waiter> native;

		explicit Bridge(std::shared_ptr<detail::Waiter> waiter)
		    : native(std::move(waiter)) {}

		void wake() noexcept override {
			std::lock_guard lock(mutex);
			if (native) {
				native->wake();
			}
		}

		void detach() {
			std::lock_guard lock(mutex);
			native.reset();
		}
	};

	EventWaiter::EventWaiter(Context& context, EventQueue& queue)
	    : context_(context),
	      queue_(queue) {
		if (!context.is_initialized() || !context.is_main_thread()) {
			return;
		}
		if (auto native = detail::createWaiter()) {
			waiter_ = std::make_shared<Bridge>(std::move(native));
			queue_.setWakeTarget(waiter_);
			++context_.resources;
		}
	}

	EventWaiter::~EventWaiter() {
		if (waiter_) {
			if (!context_.is_main_thread()) {
				core::diagnostics::panic("EventWaiter destroyed off the platform main thread");
			}
			queue_.setWakeTarget({});
			waiter_->detach();
			--context_.resources;
		}
	}

	bool EventWaiter::wait(Nanoseconds timeout, std::span<Window* const> windows) {
		if (!waiter_ || !context_.is_main_thread()) {
			return false;
		}
		std::array<detail::LinuxConnection*, 2> connections{};
		core::Size count{};
		for (auto* window : windows) {
			if (!window || &window->context_ != &context_ || !window->surface_ ||
			    window->surface_->sink != &queue_) {
				return false;
			}
			auto* connection = window->surface_->connection();
			const auto known = std::span(connections).first(count);
			if (connection && std::find(known.begin(), known.end(), connection) == known.end()) {
				connections[count++] = connection;
			}
		}
		return !queue_.empty() || queue_.closed() ||
		       waiter_->native->wait(timeout, std::span(connections).first(count)) !=
		           EventLoopResult::Failed;
	}

	struct FrameDriver::Registration final : FrameDriver {
		Context& context;
		detail::ContextBorrower borrower{context};
		std::unique_ptr<FrameDriver> native;

		Registration(Context& context, std::unique_ptr<FrameDriver> driver)
		    : context(context),
		      native(std::move(driver)) {
			++context.resources;
		}

		~Registration() override {
			if (!context.is_main_thread()) {
				core::diagnostics::panic("FrameDriver destroyed off the platform main thread");
			}
			native.reset();
			--context.resources;
		}
	};

	std::unique_ptr<FrameDriver> scheduleFrames(Context& context, std::function<bool()> callback) {
		if (!callback || !context.is_initialized() || !context.is_main_thread()) {
			return {};
		}
		auto driver = detail::schedule(std::move(callback));
		return driver ? std::make_unique<FrameDriver::Registration>(context, std::move(driver))
		              : nullptr;
	}

	bool Window::perform(WindowAction action) {
		return context_.is_main_thread() && surface_ && surface_->perform(action);
	}

	void Window::requestRedraw() {
		if (context_.is_main_thread() && surface_) {
			surface_->requestRedraw();
		}
	}

	PixelBuffer Window::framebuffer() const {
		return context_.is_main_thread() && surface_ ? surface_->framebuffer() : PixelBuffer{};
	}

	Presentation Window::present(PixelBuffer p) {
		if (!p.valid()) {
			return Presentation::invalid;
		}
		if (!context_.is_main_thread() || !surface_ || !surface_->presentation ||
		    !surface_->available()) {
			return Presentation::unavailable;
		}
		p.bytes = p.bytes.first(core::Size(p.stride) * p.height);
		try {
			if (p.format == PixelFormat::argb32Premultiplied && p.stride == 4 * p.width) {
				return surface_->present(p);
			}
			std::vector<core::u32> packed(p.width * p.height);
			const auto pixels = p.pixel_buffer();
			for (int y = 0; y < p.height; y++) {
				auto row = reinterpret_cast<const unsigned char*>(pixels.row(y).data());
				auto out = packed.data() + y * p.width;
				if (p.format == PixelFormat::argb32Premultiplied) {
					std::memcpy(out, row, p.width * 4);
				} else {
					for (int x = 0; x < p.width; x++, row += 4) {
						out[x] = graphics::premultiply_argb32(row[0], row[1], row[2], row[3]);
					}
				}
			}
			return surface_->present(
			    {p.width, p.height, p.width * 4, std::as_bytes(std::span(packed))});
		} catch (const std::bad_alloc&) {
			return Presentation::failed;
		}
	}

	Window::~Window() {
		close();
	}

	bool Window::open(const WindowConfig& config, EventQueue& sink) {
		if (!openSurface(config)) {
			core::io::logging::getLogger("Ladybyte")
			    .log(core::io::logging::LogLevel::Error, "Window backend initialization failed");
			return false;
		}
		auto& s = *surface_;
		s.sink = &sink;
		s.id = registration_;
		s.emit(WindowCreated{config.width, config.height});
		if (s.available()) {
			s.emit(SurfaceCreated{});
		}
		s.attached();
		core::io::logging::logId(
		    core::io::logging::LogLevel::Info, "Opened backend ", static_cast<unsigned>(s.backend));
		return true;
	}

	bool Window::open(const WindowConfig& config) {
		if (!openSurface(config)) {
			return false;
		}
		auto& s = *surface_;
		s.context = &context_;
		s.sink = &context_.events_->queue;
		s.id = registration_;
		s.emit(WindowCreated{config.width, config.height});
		if (s.backend == WindowBackend::Headless) {
			s.emit(FramebufferResized{config.width, config.height});
		}
		if (s.available()) {
			s.emit(SurfaceCreated{});
		}
		s.attached();
		return true;
	}

	bool Window::openSurface(const WindowConfig& config) {
		if (!context_.is_initialized() || !context_.is_main_thread() || !create(config)) {
			return false;
		}
		auto& runtime = *context_.events_;
		const auto id = detail::allocateIdentity<WindowId>();
		if (!id) {
			surface_.reset();
			return false;
		}
		try {
			runtime.windows.emplace(id, this);
		} catch (const std::bad_alloc&) {
			surface_.reset();
			return false;
		}
		surface_->owner = &context_;
		registration_ = runtime.lastRegistration = id;
		state_ = {};
		++context_.resources;
		return true;
	}

	bool Window::create(const WindowConfig& config) {
		// Keep four-byte strides and buffer sizes representable by native
		// signed APIs.
		if (surface_ || config.width <= 0 || config.height <= 0 ||
		    config.width > std::numeric_limits<int>::max() / 4 / config.height ||
		    config.width > 32767 || config.height > 32767 || config.title.contains('\0')) {
			return false;
		}
#ifndef LADYBYTE_WINDOWS
		if (config.rawMouse) {
			return false;
		}
#endif
#ifndef LADYBYTE_WEB
		if (config.fullscreenOnPress || config.lockPointerOnPress) {
			return false;
		}
#endif
		if (config.backend == WindowBackend::Headless) {
			if (config.rawMouse || config.fullscreenOnPress || config.lockPointerOnPress) {
				return false;
			}
			surface_ = std::make_unique<detail::Headless>();
			return true;
		}
#if defined(LADYBYTE_HEADLESS_ONLY)
		return false;
#elif defined(LADYBYTE_WAYLAND) || defined(LADYBYTE_X11)
		const bool automatic = config.backend == WindowBackend::Auto;
#ifdef LADYBYTE_WAYLAND
		const auto openWayland = [&] {
			context_.connect_wayland();
			return context_.wayland ? detail::createWayland(*context_.wayland, config)
			                        : detail::Owned{};
		};
#endif
#ifdef LADYBYTE_X11
		const auto openX11 = [&] {
			context_.connect_x11();
			return context_.x11 ? detail::createX11(*context_.x11, config) : detail::Owned{};
		};
#endif
#if defined(LADYBYTE_WAYLAND) && defined(LADYBYTE_X11)
		if (automatic) {
			const bool x11First = preferX11();
			surface_ = x11First ? openX11() : openWayland();
			if (!surface_) {
				surface_ = x11First ? openWayland() : openX11();
			}
			return surface_ != nullptr;
		}
#endif
#ifdef LADYBYTE_WAYLAND
		if (automatic || config.backend == WindowBackend::Wayland) {
			surface_ = openWayland();
		}
#endif
#ifdef LADYBYTE_X11
		if (!surface_ && (automatic || config.backend == WindowBackend::X11)) {
			surface_ = openX11();
		}
#endif
#else
#ifdef LADYBYTE_WINDOWS
		surface_ = detail::createNative(config, context_.rawInputUsers);
#else
#ifdef LADYBYTE_WEB
		context_.refresh_capabilities();
#endif
		surface_ = detail::createNative(config);
#endif
#endif
		return surface_ != nullptr;
	}

	bool Window::poll() {
		if (!context_.is_main_thread()) {
			return false;
		}
		if (!surface_) {
			return false;
		}
		(void)context_.pollEvents();
		if (surface_ && surface_->context && surface_->closeRequested) {
			close();
		}
		return surface_ != nullptr;
	}

	void Window::close() noexcept {
		if (!surface_) {
			return;
		}
		if (!context_.is_main_thread()) {
			core::diagnostics::panic("Window closed off the platform main thread");
		}
		context_.events_->windows.erase(registration_);
		registration_ = {};
		state_.surface = false;
		state_.surfaceIdentity = {};
		if (surface_->sink) {
			if (surface_->presentation) {
				surface_->emit(SurfaceDestroyed{});
			}
			surface_->emit(WindowDestroyed{});
			surface_->sink = nullptr;
			core::io::logging::logId(
			    core::io::logging::LogLevel::Info, "Closed window ", surface_->id.value);
		}
		surface_.reset();
		--context_.resources;
	}

	WindowBackend Window::backend() const noexcept {
		return context_.is_main_thread() && surface_ ? surface_->backend : WindowBackend::Auto;
	}

}  // namespace ladybyte::platform

namespace ladybyte::platform {
	PlatformCapabilities capabilities(WindowBackend type) {
		switch (type) {
			case WindowBackend::Headless:
				return {.blockingWait = true, .closeCancellation = true};
#ifdef LADYBYTE_WINDOWS
			case WindowBackend::Win32:
				return {.native = true,
				        .blockingWait = true,
				        .closeCancellation = true,
				        .keyboard = true,
				        .pointer = true,
				        .text = true,
				        .composition = true,
				        .scale = true,
				        .rawMouse = true};
#elif defined(LADYBYTE_MACOS)
			case WindowBackend::Cocoa:
				return {.native = true,
				        .blockingWait = true,
				        .closeCancellation = true,
				        .keyboard = true,
				        .pointer = true,
				        .text = true,
				        .composition = true,
				        .scale = true};
#elif defined(LADYBYTE_WEB)
			case WindowBackend::Web:
				return {.native = true,
				        .hostControlled = true,
				        .keyboard = true,
				        .pointer = true,
				        .touch = true,
				        .text = true,
				        .composition = true,
				        .scale = true,
				        .gestureActions = true};
#elif defined(LADYBYTE_IOS)
			case WindowBackend::UIKit:
				return {.native = true,
				        .hostControlled = true,
				        .keyboard = true,
				        .touch = true,
				        .text = true,
				        .scale = true};
#elif defined(LADYBYTE_ANDROID)
			case WindowBackend::Android:
				return {.native = true,
				        .hostControlled = true,
				        .keyboard = true,
				        .touch = true,
				        .scale = true};
#endif
#ifdef LADYBYTE_X11
			case WindowBackend::X11:
				return {.native = true,
				        .blockingWait = true,
				        .closeCancellation = true,
				        .keyboard = true,
				        .pointer = true,
#ifdef LADYBYTE_XINPUT2
				        .touch = true,
#endif
				        .text = true};
#endif
#ifdef LADYBYTE_WAYLAND
			case WindowBackend::Wayland:
				return {.native = true,
				        .blockingWait = true,
				        .closeCancellation = true,
				        .keyboard = true,
				        .pointer = true,
				        .touch = true,
				        .text = true,
#ifdef LADYBYTE_TEXT_INPUT_V3
				        .composition = true,
#endif
				        .scale = true};
#endif
			default:
				return {};
		}
	}
#if !defined(LADYBYTE_HOSTED) || defined(LADYBYTE_HEADLESS_ONLY)
	std::unique_ptr<FrameDriver> detail::schedule(std::function<bool()>) {
		return {};
	}
#endif
#if defined(LADYBYTE_HEADLESS_ONLY) || defined(LADYBYTE_HOSTED)
	std::shared_ptr<detail::Waiter> detail::createWaiter() {
		return {};
	}
#endif
}  // namespace ladybyte::platform
