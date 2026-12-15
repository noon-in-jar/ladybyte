#include <cstdlib>
#include <ladybyte/core/types.h>
#include <ladybyte/app/application.h>
#include <ladybyte/core/io/logging/logger.h>
namespace ladybyte::app {
	using namespace core::io::logging;
	Application::Application(platform::Context &context, bool coalesce) :
		context(context),
		queue(std::make_shared<EventQueue>(
			0, std::pmr::get_default_resource(),
			coalesce ? EventQueue::Coalescer(coalesceEvents) : EventQueue::Coalescer{})) {
	}
	Presentation Application::present(WindowId id, PixelBuffer p) {
		if (!onOwner() || phase != Lifecycle::running || !windows.contains(id))
			return Presentation::unavailable;
		auto s = window(id);
		if (!s || !s->is_surface_available() || !s->is_visible())
			return Presentation::unavailable;
		return windows.at(id).present(p);
	}
	PixelBuffer Application::framebuffer(WindowId id) const {
		return onOwner() && windows.contains(id) ? windows.at(id).framebuffer()
												 : PixelBuffer{};
	}
	bool Application::requestRedraw(WindowId id) {
		if (!onOwner() || !windows.contains(id))
			return false;
		windows.at(id).requestRedraw();
		return true;
	}
	bool Application::onRedraw(WindowId id, std::weak_ptr<Redraw> fn) {
		if (!onOwner() || !windows.contains(id))
			return false;
		return windows.at(id).onRedraw(std::move(fn));
	}
	Application::~Application() {
		shutdown();
	}
	bool Application::onOwner() const {
		if (owner == std::this_thread::get_id() && context.is_main_thread())
			return true;
		getLogger("Ladybyte")
			.log(LogLevel::Error, "Application operation on wrong thread");
		return false;
	}
	bool Application::start() {
		if (!onOwner() || !context.is_initialized() ||
			phase != Lifecycle::uninitialized || queue->closed())
			return false;
		phase = Lifecycle::initializing;
		last  = eventTime();
		return queue->publish({ApplicationStarted{}}) == Publication::Published;
	}
	bool Application::schedule(Nanoseconds			 delay,
							   std::function<void()> callback) {
		if (!onOwner() || !callback || phase >= Lifecycle::stopping)
			return false;
		auto now = eventTime();
		work.emplace(
			now + std::clamp(delay, Nanoseconds{}, Nanoseconds::max() - now),
			std::move(callback));
		return true;
	}
	WindowId Application::open(const WindowConfig &config) {
		if (!onOwner() || phase == Lifecycle::uninitialized ||
			phase >= Lifecycle::stopping)
			return 0;
		auto  id	 = ++next;
		auto &window = windows.try_emplace(id, context).first->second;
		if (!window.open(config, *queue, id)) {
			windows.erase(id);
			return 0;
		}
		auto caps = capabilities(window.backend());
		if (caps.native && caps.blockingWait && !waiter) {
			waiter.emplace(context, *queue);
			if (!*waiter)
				waiter.reset();
		}
		return id;
	}
	bool Application::perform(WindowId id, WindowAction action) {
		if (!onOwner())
			return false;
		auto it = windows.find(id);
		return it != windows.end() && it->second.perform(action);
	}
	bool Application::keyboardVisible(WindowId id, bool visible) {
		return onOwner() && windows.contains(id) &&
			   windows.at(id).keyboardVisible(visible);
	}
	bool Application::close(WindowId id) {
		return onOwner() && windows.erase(id) > 0;
	}
	PlatformCapabilities Application::features(WindowId id) const {
		auto it = windows.find(id);
		if (it == windows.end())
			return {};
		auto result = it->second.features();
		if (result.native && !waiter)
			result.blockingWait = false;
		return result;
	}
	WindowBackend Application::backend(WindowId id) const {
		auto it = windows.find(id);
		return it == windows.end() ? WindowBackend::Automatic
								   : it->second.backend();
	}
	const WindowState *Application::window(WindowId id) const {
		auto it = states.find(id);
		return it == states.end() ? nullptr : &it->second;
	}
	bool Application::synchronize(const Event &e) {
		if (e.get<ApplicationStarted>()) {
			if (phase != Lifecycle::initializing)
				return false;
			phase = Lifecycle::running;
		}
		if (e.get<ApplicationSuspended>()) {
			if (phase != Lifecycle::running)
				return false;
			phase = Lifecycle::suspended;
		}
		if (e.get<ApplicationResumed>()) {
			if (phase != Lifecycle::suspended)
				return false;
			phase = Lifecycle::running;
			last  = eventTime();
		}
		if (e.get<ApplicationQuitRequested>())
			phase = Lifecycle::stopping;
		if (e.get<ApplicationActivated>())
			active_ = true;
		if (e.get<ApplicationDeactivated>())
			active_ = false;
		if (e.is<ApplicationEnteredBackground>() ||
			e.is<ApplicationEnteredForeground>()) {
			visible_ = e.is<ApplicationEnteredForeground>();
			for (auto &entry : states)
				entry.second.foreground = visible_;
		}
		if (auto p = e.get<WindowCreated>()) {
			const auto backend = this->backend(e.metadata.window);
			const bool decorated = backend == WindowBackend::Win32 ||
								   backend == WindowBackend::Cocoa ||
								   backend == WindowBackend::X11;
			states[e.metadata.window] = {
				.width = p->width,
				.height = p->height,
				.pixelWidth = p->width,
				.pixelHeight = p->height,
				.foreground = visible_,
				.resizable = decorated,
				.decorated = decorated,
				.visible = backend != WindowBackend::Android,
			};
		}
		if (e.get<WindowDestroyed>())
			states.erase(e.metadata.window);
		if (auto it = states.find(e.metadata.window); it != states.end()) {
			auto &s = it->second;
			if (auto p = e.get<WindowMoved>()) {
				s.x = p->x;
				s.y = p->y;
			}
			if (auto p = e.get<WindowResized>()) {
				s.width	 = p->width;
				s.height = p->height;
			}
			const auto resizeFramebuffer = [&](int width, int height) {
				s.pixelWidth = width;
				s.pixelHeight = height;
				s.scaleX = s.width > 0 && width > 0 ? core::f64(width) / s.width : s.scale;
				s.scaleY = s.height > 0 && height > 0 ? core::f64(height) / s.height : s.scale;
			};
			if (auto p = e.get<WindowScaleChanged>())
				s.scaleX = s.scaleY = s.scale = p->scale;
			if (auto p = e.get<FramebufferResized>())
				resizeFramebuffer(p->width, p->height);
			if (auto p = e.get<SurfaceResized>())
				resizeFramebuffer(p->width, p->height);
			if (e.is<WindowFocused>())
				s.active = s.focused = true;
			if (e.is<WindowUnfocused>())
				s.active = s.focused = false;
			if (e.is<MouseEntered>())
				s.hovered = true;
			if (e.is<MouseLeft>())
				s.hovered = false;
			if (e.is<WindowCloseRequested>())
				s.closeRequested = true;
			if (e.is<SurfaceCreated>() && !s.surface) {
				s.surface = true;
				++s.surfaceGeneration;
			}
			if (e.is<SurfaceDestroyed>()) {
				s.surface = false;
				s.hovered = false;
			}
			if (auto p = e.get<WindowPropertiesChanged>()) {
				s.visible = p->visible.value_or(s.visible);
				s.fullscreen = p->fullscreen.value_or(s.fullscreen);
				s.resizable = p->resizable.value_or(s.resizable);
				s.decorated = p->decorated.value_or(s.decorated);
				s.occluded = p->occluded.value_or(s.occluded);
				s.alwaysOnTop = p->alwaysOnTop.value_or(s.alwaysOnTop);
				s.active = p->active.value_or(s.active);
				s.modal = p->modal.value_or(s.modal);
				s.transparent = p->transparent.value_or(s.transparent);
				s.displayId = p->displayId.value_or(s.displayId);
				s.safeArea = p->safeArea.value_or(s.safeArea);
			}
			if (e.get<WindowMinimized>() || e.get<WindowMaximized>() ||
				e.get<WindowRestored>()) {
				s.minimized = e.get<WindowMinimized>();
				s.maximized = e.get<WindowMaximized>();
			}
		}
		return true;
	}
	void Application::route(const Event &e) {
		auto start = core::time::now();
		if (!synchronize(e)) {
			getLogger("Ladybyte")
				.log(LogLevel::Warning, "Invalid lifecycle transition");
			return;
		}
		auto recovery = devices.apply(e);
		const auto id = e.metadata.window;
		const bool request = e.is<WindowCloseRequested>() &&
							 capabilities(backend(id)).closeCancellation;
		auto context = dispatcher.dispatch(e, request);
		++stats_.dispatched;
		for (auto &release: recovery) {
			dispatcher.dispatch(release);
			++stats_.dispatched;
		}
		if (e.is<WindowCloseRequested>()) {
			if (auto state = states.find(id); state != states.end())
				state->second.closeRequested = false;
			if (request && context && windows.contains(id)) {
				if (context->prevented())
					windows.at(id).resolveCloseRequest(false);
				else
					close(id);
			}
		}
		stats_.latency =
			std::chrono::duration_cast<Nanoseconds>(start - e.metadata.timestamp);
		stats_.duration =
			std::chrono::duration_cast<Nanoseconds>(core::time::now() - start);
	}
	bool Application::frame(const Update &update, Nanoseconds timeout) {
		if (!onOwner() || busy || phase == Lifecycle::uninitialized ||
			phase >= Lifecycle::stopping)
			return false;
		busy = true;
		struct Guard {
			bool &flag;
			~Guard() {
				flag = false;
			}
		} guard{busy};
		devices.begin();
		auto pump = [&] {
			for (auto it = windows.begin(); it != windows.end();) {
				if (!it->second.poll())
					it = windows.erase(it);
				else
					++it;
			}
		};
		pump();
		if (!work.empty())
			timeout = std::min(timeout, work.begin()->first - eventTime());
		if (timeout.count() > 0 && queue->empty() && !queue->closed()) {
			std::vector<platform::Window *> native;
			for (auto &[id, w]: windows) {
				auto caps = capabilities(w.backend());
				if (caps.hostControlled || (caps.native && !waiter)) {
					getLogger("Ladybyte")
						.log(LogLevel::Warning, "Blocking wait unavailable");
					return false;
				}
				if (caps.native)
					native.push_back(&w);
			}
			if (native.empty())
				queue->wait(timeout);
			else if (!waiter->wait(timeout, native)) {
				getLogger("Ladybyte")
					.log(LogLevel::Error, "Native wait failed");
				return false;
			}
			pump();
		}
		for (auto &event: queue->take()) {
			route(event);
			if (phase == Lifecycle::terminated)
				return false;
		}
		if (queue->closed())
			phase = Lifecycle::stopping;
		auto now = eventTime();
		while (!work.empty() && work.begin()->first <= now &&
			   phase < Lifecycle::stopping) {
			auto task = work.extract(work.begin());
			task.mapped()();
		}
		if (phase == Lifecycle::running && update)
			update(std::chrono::duration<core::f32>(now - last).count());
		last = now;
		if (phase == Lifecycle::terminated)
			return false;
		if (phase == Lifecycle::stopping) {
			windows.clear();
			queue->shutdown();
			for (auto &event: queue->take()) {
				route(event);
				if (phase == Lifecycle::terminated)
					return false;
			}
			shutdown();
			return false;
		}
		return true;
	}
	int Application::run() {
		return run(Execution::continuous) ? EXIT_SUCCESS : EXIT_FAILURE;
	}
	bool Application::run(Execution mode, const Update &update,
						  Nanoseconds idle) {
		if (!onOwner() || busy || driver || idle.count() < 0)
			return false;
		if (phase == Lifecycle::uninitialized && !start())
			return false;
		if (phase >= Lifecycle::stopping)
			return false;
		if (mode == Execution::host) {
			driver = platform::scheduleFrames(
				context, [this, update] { return frame(update); });
			return driver != nullptr;
		}
		while (phase < Lifecycle::stopping) {
			for (auto &[id, w]: windows)
				if (capabilities(w.backend()).hostControlled)
					return false;
			if (!frame(update, mode == Execution::eventDriven ||
									   phase == Lifecycle::suspended
								   ? idle
								   : Nanoseconds{}))
				break;
		}
		return phase == Lifecycle::terminated;
	}
	void Application::shutdown() {
		if (!onOwner() || phase == Lifecycle::terminated)
			return;
		phase = Lifecycle::stopping;
		driver.reset();
		windows.clear();
		queue->shutdown();
		waiter.reset();
		dispatcher.shutdown();
		work.clear();
		states.clear();
		devices = {};
		phase	= Lifecycle::terminated;
	}
} // namespace ladybyte::app
