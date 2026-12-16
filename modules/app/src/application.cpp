#include <ladybyte/app/application.h>
#include <ladybyte/core/io/logging/logger.h>
#include <ladybyte/core/types.h>

#include <cstdlib>

namespace ladybyte::app {
	using namespace core::io::logging;

	Application::Application(platform::Context& context, bool coalesce)
	    : context(context),
	      queue(std::make_shared<EventQueue>(0,
		                                     std::pmr::get_default_resource(),
		                                     coalesce ? EventQueue::Coalescer(coalesceEvents)
		                                              : EventQueue::Coalescer{})) {}

	Presentation Application::present(WindowId id, PixelBuffer p) {
		if (!onOwner() || phase != Lifecycle::running || !windows.contains(id)) {
			return Presentation::unavailable;
		}
		auto s = window(id);
		if (!s || !s->is_surface_available() || !s->is_visible()) {
			return Presentation::unavailable;
		}
		return windows.at(id).present(p);
	}

	PixelBuffer Application::framebuffer(WindowId id) const {
		return onOwner() && windows.contains(id) ? windows.at(id).framebuffer() : PixelBuffer{};
	}

	bool Application::requestRedraw(WindowId id) {
		if (!onOwner() || !windows.contains(id)) {
			return false;
		}
		windows.at(id).requestRedraw();
		return true;
	}

	bool Application::onRedraw(WindowId id, std::weak_ptr<Redraw> fn) {
		if (!onOwner() || !windows.contains(id)) {
			return false;
		}
		return windows.at(id).onRedraw(std::move(fn));
	}

	Application::~Application() {
		shutdown();
	}

	bool Application::onOwner() const {
		if (owner == std::this_thread::get_id() && context.is_main_thread()) {
			return true;
		}
		getLogger("Ladybyte").log(LogLevel::Error, "Application operation on wrong thread");
		return false;
	}

	bool Application::start() {
		if (!onOwner() || !context.is_initialized() || phase != Lifecycle::uninitialized ||
		    queue->closed()) {
			return false;
		}
		phase = Lifecycle::initializing;
		last = eventTime();
		return queue->publish({ApplicationStarted{}}) == Publication::Published;
	}

	bool Application::schedule(Nanoseconds delay, std::function<void()> callback) {
		if (!onOwner() || !callback || phase >= Lifecycle::stopping) {
			return false;
		}
		auto now = eventTime();
		work.emplace(now + std::clamp(delay, Nanoseconds{}, Nanoseconds::max() - now),
		             std::move(callback));
		return true;
	}

	WindowId Application::open(const WindowConfig& config) {
		if (!onOwner() || phase == Lifecycle::uninitialized || phase >= Lifecycle::stopping) {
			return {};
		}
		// Keep the Window at a stable address while Platform assigns its ID.
		// Reinserting the node under that ID requires no allocation.
		auto entry = windows.extract(windows.try_emplace(WindowId{}, context).first);
		auto& window = entry.mapped();
		if (!window.open(config, *queue)) {
			return {};
		}
		const auto id = window.id();
		entry.key() = id;
		windows.insert(std::move(entry));
		auto caps = capabilities(window.backend());
		if (caps.native && caps.blockingWait && !waiter) {
			waiter.emplace(context, *queue);
			if (!*waiter) {
				waiter.reset();
			}
		}
		return id;
	}

	bool Application::perform(WindowId id, WindowAction action) {
		if (!onOwner()) {
			return false;
		}
		auto it = windows.find(id);
		return it != windows.end() && it->second.perform(action);
	}

	bool Application::keyboardVisible(WindowId id, bool visible) {
		return onOwner() && windows.contains(id) && windows.at(id).keyboardVisible(visible);
	}

	bool Application::close(WindowId id) {
		return onOwner() && windows.erase(id) > 0;
	}

	PlatformCapabilities Application::features(WindowId id) const {
		auto it = windows.find(id);
		if (it == windows.end()) {
			return {};
		}
		auto result = it->second.features();
		if (result.native && !waiter) {
			result.blockingWait = false;
		}
		return result;
	}

	WindowBackend Application::backend(WindowId id) const {
		auto it = windows.find(id);
		return it == windows.end() ? WindowBackend::Automatic : it->second.backend();
	}

	const WindowState* Application::window(WindowId id) const {
		auto it = states.find(id);
		return it == states.end() ? nullptr : &it->second;
	}

	bool Application::synchronize(const Event& e) {
		if (e.get<ApplicationStarted>()) {
			if (phase != Lifecycle::initializing) {
				return false;
			}
			phase = Lifecycle::running;
		}
		if (e.get<ApplicationSuspended>()) {
			if (phase != Lifecycle::running) {
				return false;
			}
			phase = Lifecycle::suspended;
		}
		if (e.get<ApplicationResumed>()) {
			if (phase != Lifecycle::suspended) {
				return false;
			}
			phase = Lifecycle::running;
			last = eventTime();
		}
		if (e.get<ApplicationQuitRequested>()) {
			phase = Lifecycle::stopping;
		}
		if (e.get<ApplicationActivated>()) {
			active_ = true;
		}
		if (e.get<ApplicationDeactivated>()) {
			active_ = false;
		}
		if (e.is<ApplicationEnteredBackground>() || e.is<ApplicationEnteredForeground>()) {
			visible_ = e.is<ApplicationEnteredForeground>();
			for (auto& entry : states) {
				entry.second.foreground = visible_;
			}
		}
		if (auto p = e.get<WindowCreated>()) {
			const auto backend = this->backend(e.metadata.window);
			const bool decorated = backend == WindowBackend::Win32 ||
			                       backend == WindowBackend::Cocoa || backend == WindowBackend::X11;
			WindowState state;
			state.pixelWidth = p->width;
			state.pixelHeight = p->height;
			state.foreground = visible_;
			state.resizable = state.decorated = decorated;
			state.visible = backend != WindowBackend::Android;
			states[e.metadata.window] = state;
		}
		if (e.get<WindowDestroyed>()) {
			states.erase(e.metadata.window);
		}
		if (auto it = states.find(e.metadata.window); it != states.end()) {
			it->second.apply(e);
		}
		return true;
	}

	void Application::route(const Event& e) {
		auto start = core::time::now();
		if (!synchronize(e)) {
			getLogger("Ladybyte").log(LogLevel::Warning, "Invalid lifecycle transition");
			return;
		}
		const auto id = e.metadata.window;
		const auto* state = window(id);
		const auto* destroyed = e.get<SurfaceDestroyed>();
		const bool staleLoss = destroyed && state && state->surfaceIdentity &&
		                       destroyed->surface < state->surfaceIdentity;
		auto recovery = staleLoss ? std::vector<Event>{} : devices.apply(e);
		const bool request =
		    e.is<WindowCloseRequested>() && capabilities(backend(id)).closeCancellation;
		auto context = dispatcher.dispatch(e, request);
		++stats_.dispatched;
		for (auto& release : recovery) {
			dispatcher.dispatch(release);
			++stats_.dispatched;
		}
		if (e.is<WindowCloseRequested>()) {
			if (auto state = states.find(id); state != states.end()) {
				state->second.closeRequested = false;
			}
			if (request && context && windows.contains(id)) {
				if (context->prevented()) {
					windows.at(id).resolveCloseRequest(false);
				} else {
					close(id);
				}
			}
		}
		stats_.latency = std::chrono::duration_cast<Nanoseconds>(start - e.metadata.timestamp);
		stats_.duration = std::chrono::duration_cast<Nanoseconds>(core::time::now() - start);
	}

	bool Application::frame(const Update& update, Nanoseconds timeout) {
		if (!onOwner() || busy || phase == Lifecycle::uninitialized ||
		    phase >= Lifecycle::stopping) {
			return false;
		}
		busy = true;

		struct Guard {
			bool& flag;

			~Guard() {
				flag = false;
			}
		} guard{busy};

		devices.begin();
		auto pump = [&] {
			(void)context.pollEvents();
			std::erase_if(windows, [](const auto& entry) {
				return entry.second.backend() == WindowBackend::Automatic;
			});
		};
		pump();
		if (!work.empty()) {
			timeout = std::min(timeout, work.begin()->first - eventTime());
		}
		if (timeout.count() > 0 && queue->empty() && !queue->closed()) {
			std::vector<platform::Window*> native;
			for (auto& [id, w] : windows) {
				auto caps = capabilities(w.backend());
				if (caps.hostControlled || (caps.native && !waiter)) {
					getLogger("Ladybyte").log(LogLevel::Warning, "Blocking wait unavailable");
					return false;
				}
				if (caps.native) {
					native.push_back(&w);
				}
			}
			if (native.empty()) {
				queue->wait(timeout);
			} else if (!waiter->wait(timeout, native)) {
				getLogger("Ladybyte").log(LogLevel::Error, "Native wait failed");
				return false;
			}
			pump();
		}
		for (auto& event : queue->take()) {
			route(event);
			if (phase == Lifecycle::terminated) {
				return false;
			}
		}
		if (queue->closed()) {
			phase = Lifecycle::stopping;
		}
		auto now = eventTime();
		while (!work.empty() && work.begin()->first <= now && phase < Lifecycle::stopping) {
			auto task = work.extract(work.begin());
			task.mapped()();
		}
		if (phase == Lifecycle::running && update) {
			update(std::chrono::duration<core::f32>(now - last).count());
		}
		last = now;
		if (phase == Lifecycle::terminated) {
			return false;
		}
		if (phase == Lifecycle::stopping) {
			windows.clear();
			queue->shutdown();
			for (auto& event : queue->take()) {
				route(event);
				if (phase == Lifecycle::terminated) {
					return false;
				}
			}
			shutdown();
			return false;
		}
		return true;
	}

	int Application::run() {
		return run(Execution::continuous) ? EXIT_SUCCESS : EXIT_FAILURE;
	}

	bool Application::run(Execution mode, const Update& update, Nanoseconds idle) {
		if (!onOwner() || busy || driver || idle.count() < 0) {
			return false;
		}
		if (phase == Lifecycle::uninitialized && !start()) {
			return false;
		}
		if (phase >= Lifecycle::stopping) {
			return false;
		}
		if (mode == Execution::host) {
			driver = platform::scheduleFrames(context, [this, update] {
				return frame(update);
			});
			return driver != nullptr;
		}
		while (phase < Lifecycle::stopping) {
			for (auto& [id, w] : windows) {
				if (capabilities(w.backend()).hostControlled) {
					return false;
				}
			}
			if (!frame(update,
			           mode == Execution::eventDriven || phase == Lifecycle::suspended
			               ? idle
						   : Nanoseconds{})) {
				break;
			}
		}
		return phase == Lifecycle::terminated;
	}

	void Application::shutdown() {
		if (!onOwner() || phase == Lifecycle::terminated) {
			return;
		}
		phase = Lifecycle::stopping;
		driver.reset();
		windows.clear();
		queue->shutdown();
		waiter.reset();
		dispatcher.shutdown();
		work.clear();
		states.clear();
		devices = {};
		phase = Lifecycle::terminated;
	}
}  // namespace ladybyte::app
