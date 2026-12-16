#include "xdg-shell-client-protocol.h"

#include <ladybyte/core/io/logging/logger.h>
#include <ladybyte/core/types.h>

#include <cerrno>
#include <cstdio>
#include <cstring>
#include <set>

#include <detail/linux/wayland/outputs.h>
#include <detail/linux/wayland/seat.h>
#include <poll.h>
#include <unistd.h>
#include <wayland-client.h>

namespace ladybyte::platform::detail {

	struct WaylandSurface;

	struct WaylandConnection final : LinuxConnection {
		WindowBackend displayBackend() const noexcept override {
			return WindowBackend::Wayland;
		}

		wl_display* display{};
		wl_registry* registry{};
		wl_compositor* compositor{};
		wl_shm* shm{};
		xdg_wm_base* shell{};
		std::unique_ptr<Seat> seat = std::make_unique<Seat>();
#ifdef LADYBYTE_TEXT_INPUT_V3
		zwp_text_input_manager_v3* textManager{};
#endif
		uint32_t compositorName{}, shmName{}, shellName{}, seatName{}, textManagerName{};
		bool scaled{};
		bool lost{};
		bool readPrepared{};
		WaylandOutputs<> observations;
		std::set<WaylandSurface*> windows;

		struct Output {
			WaylandConnection& connection;
			wl_output* handle{};
			DisplayId id{};
			int scale = 1;

			explicit Output(WaylandConnection& connection)
			    : connection(connection) {}

			~Output() {
				if (!handle) {
					return;
				}
				if (wl_output_get_version(handle) >= WL_OUTPUT_RELEASE_SINCE_VERSION) {
					wl_output_release(handle);
				} else {
					wl_output_destroy(handle);
				}
			}
		};

		std::map<uint32_t, std::unique_ptr<Output>> outputs;

		~WaylandConnection() override;
		bool initialize();
		static void bind(void*, wl_registry*, uint32_t, const char*, uint32_t);
		void bindOutput(uint32_t name, uint32_t version);
		void removeOutput(uint32_t name);
		void updateOutput(const Output& output);

		bool displayEnumerationAvailable() const noexcept override {
			return !lost && display && registry;
		}

		bool displaySnapshotAvailable() const noexcept override {
			return connectionHealthy() && observations.valid;
		}

		bool refreshDisplaySnapshot() noexcept override {
			if (!connectionHealthy() || readPrepared) {
				return false;
			}
			if (!dispatchNative(wl_display_roundtrip)) {
				return false;
			}
			return synchronizeOutputs(true);
		}

		void observed() override {
			(void)synchronizeOutputs(false);
		}

		bool connectionHealthy() const noexcept override {
			return !lost && display && registry;
		}

		bool displayHotplugAvailable() const noexcept override {
			return connectionHealthy();
		}

		bool synchronizeOutputs(bool announce) noexcept;
		void displayIdentitiesChanged(
		    const std::map<core::u64, DisplayId>& identities) noexcept override;

		bool dispatchNative(int (*operation)(wl_display*)) noexcept {
			return !lost && display && !readPrepared &&
			       observations.dispatch(
			           [&] {
				           return operation(display);
			           },
			           [this] {
				           disconnect();
			           });
		}

		bool flush();
		bool disconnect() noexcept;

		void describe_capabilities(CapabilityRegistry& registry) const noexcept override {
			bool composition = false;
#ifdef LADYBYTE_TEXT_INPUT_V3
			composition = textManagerName && seat->input;
#endif
			if (!lost && compositorName && shmName && shellName) {
				describe_wayland(registry, scaled, seatName != 0, composition);
			}
		}

		int descriptor() const override {
			return wl_display_get_fd(display);
		}

		short prepare(Nanoseconds& timeout) override;
		bool finish(short flags) override;
		bool dispatch() override;
	};

	struct WaylandSurface final : Surface {
		explicit WaylandSurface(WaylandConnection& connection)
		    : Surface(WindowBackend::Wayland),
		      connection_(connection) {}

		WaylandConnection& connection_;

		LinuxConnection* connection() const override {
			return &connection_;
		}

		wl_surface* surface{};
		xdg_surface* role{};
		xdg_toplevel* top{};
		wl_buffer* buffer{};
		std::set<wl_buffer*> pending;
		bool waiting{}, redrawPending{};
		bool configured = false;
		bool closed = false;

		std::set<wl_output*> enteredOutputs;
		int width{}, height{}, scale = 1;
		bool fullscreen{}, active{}, maximized{};

		void observeDisplay() {
			DisplayId displayId{};
			int bestScale{};
			for (const auto& [id, output] : connection_.outputs) {
				if (enteredOutputs.contains(output->handle) && output->scale > bestScale) {
					displayId = output->id;
					bestScale = output->scale;
				}
			}
			emit(WindowPropertiesChanged{.displayId = displayId});
		}

		void observeMode() {
			emit(WindowPropertiesChanged{.fullscreen = fullscreen, .active = active});
			if (maximized) {
				emit(WindowMaximized{});
			} else {
				emit(WindowRestored{});
			}
		}

		bool perform(WindowAction action) override {
			if (closed || connection_.lost) {
				return false;
			}
			switch (action) {
				case WindowAction::fullscreen:
					if (fullscreen) {
						xdg_toplevel_unset_fullscreen(top);
					} else {
						xdg_toplevel_set_fullscreen(top, nullptr);
					}
					break;
				case WindowAction::minimize:
					xdg_toplevel_set_minimized(top);
					break;
				case WindowAction::maximize:
					xdg_toplevel_set_maximized(top);
					break;
				case WindowAction::restore:
					xdg_toplevel_unset_maximized(top);
					break;
				default:
					return false;
			}
			return connection_.flush();
		}

		void updateScale() {
			if (!connection_.scaled || !surface || !configured) {
				return;
			}
			int factor = 1;
			for (const auto& [id, o] : connection_.outputs) {
				if (enteredOutputs.contains(o->handle)) {
					factor = std::max(factor, o->scale);
				}
			}
			if (scale == factor || factor > 16) {
				return;
			}
			auto replacement = allocate(width * factor, height * factor);
			if (!replacement) {
				return;
			}
			wl_buffer_destroy(buffer);
			buffer = replacement;
			scale = factor;
			wl_surface_set_buffer_scale(surface, scale);
			wl_surface_attach(surface, buffer, 0, 0);
			wl_surface_damage(surface, 0, 0, width, height);
			wl_surface_commit(surface);
			emit(WindowScaleChanged{core::f64(scale)});
			emit(FramebufferResized{width * scale, height * scale});
		}
		void entered(wl_output* handle, bool value) noexcept try {
			if (value) {
				enteredOutputs.insert(handle);
			} else {
				enteredOutputs.erase(handle);
			}
			updateScale();
			observeDisplay();
		} catch (...) {
			connection_.observations.incomplete = true;
		}

		PlatformCapabilities features() const override {
			auto caps = Surface::features();
			caps.keyboard = connection_.seat->keyboard;
			caps.pointer = connection_.seat->pointer;
			caps.touch = connection_.seat->touch;
			caps.text = connection_.seat->state;
#ifdef LADYBYTE_TEXT_INPUT_V3
			caps.composition = connection_.seat->input;
			caps.text |= caps.composition;
#endif
			caps.scale = connection_.scaled;
			return caps;
		}

		void attached() override {
			observeDisplay();
			observeMode();
			emit(WindowScaleChanged{core::f64(scale)});
			emit(FramebufferResized{width * scale, height * scale});
		}

		~WaylandSurface() override {
			connection_.windows.erase(this);
			connection_.seat->forget(*this);
			for (auto b : pending) {
				wl_buffer_destroy(b);
			}
			if (top) {
				xdg_toplevel_destroy(top);
			}
			if (role) {
				xdg_surface_destroy(role);
			}
			if (surface) {
				wl_surface_destroy(surface);
			}
			if (buffer) {
				wl_buffer_destroy(buffer);
			}
			connection_.flush();
		}

		wl_buffer* allocate(int w, int h, const PixelBuffer* pixels = nullptr) {
			if (w > INT32_MAX / 4 / h) {
				return nullptr;
			}
			const int size = w * h * 4;
			std::unique_ptr<FILE, decltype(&std::fclose)> file(std::tmpfile(), std::fclose);
			if (!file || ftruncate(fileno(file.get()), size)) {
				return nullptr;
			}
			if (pixels && (std::fwrite(pixels->bytes.data(), 1, size, file.get()) != size_t(size) ||
			               std::fflush(file.get()))) {
				return nullptr;
			}
			auto* pool = wl_shm_create_pool(connection_.shm, fileno(file.get()), size);
			if (!pool) {
				return nullptr;
			}
			auto result = wl_shm_pool_create_buffer(pool, 0, w, h, w * 4, WL_SHM_FORMAT_XRGB8888);
			wl_shm_pool_destroy(pool);
			return result;
		}

		bool initialize(const WindowConfig& config) {
			// A Wayland toplevel is not mapped until its first buffer is
			// committed. A zero-filled XRGB buffer gives us an opaque black
			// initial frame.
			width = config.width;
			height = config.height;
			buffer = allocate(width, height);
			if (!buffer || !(surface = wl_compositor_create_surface(connection_.compositor))) {
				return false;
			}
			static const wl_surface_listener changes{
			    [](void* d, wl_surface*, wl_output* o) {
				    static_cast<WaylandSurface*>(static_cast<Surface*>(d))->entered(o, true);
			    },
			    [](void* d, wl_surface*, wl_output* o) {
				    static_cast<WaylandSurface*>(static_cast<Surface*>(d))->entered(o, false);
			    }};
			wl_surface_add_listener(surface, &changes, static_cast<Surface*>(this));
			connection_.windows.insert(this);
			role = xdg_wm_base_get_xdg_surface(connection_.shell, surface);
			if (!role || !(top = xdg_surface_get_toplevel(role))) {
				return false;
			}

			static const xdg_surface_listener configure{
			    [](void* data, xdg_surface* role, uint32_t serial) {
				    xdg_surface_ack_configure(role, serial);
				    auto& s = *static_cast<WaylandSurface*>(data);
				    s.configured = true;
				    try {
					    s.observeMode();
				    } catch (...) {
					    s.closed = true;
				    }
			    }};
			static const xdg_toplevel_listener events{
			    [](void* data, xdg_toplevel*, int32_t, int32_t, wl_array* states) {
				    auto& s = *static_cast<WaylandSurface*>(data);
				    s.fullscreen = s.active = s.maximized = false;
				    auto values = static_cast<const uint32_t*>(states->data);
				    for (size_t i = 0; i < states->size / sizeof(*values); ++i) {
					    s.fullscreen |= values[i] == XDG_TOPLEVEL_STATE_FULLSCREEN;
					    s.active |= values[i] == XDG_TOPLEVEL_STATE_ACTIVATED;
					    s.maximized |= values[i] == XDG_TOPLEVEL_STATE_MAXIMIZED;
				    }
			    },
			    [](void* data, xdg_toplevel*) {
				    auto& s = *static_cast<WaylandSurface*>(data);
				    try {
					    s.closed = !s.requestClose();
				    } catch (...) {
					    s.closed = true;
				    }
			    }};
			xdg_surface_add_listener(role, &configure, this);
			xdg_toplevel_add_listener(top, &events, this);
			xdg_toplevel_set_title(top, config.title.c_str());
			xdg_toplevel_set_min_size(top, config.width, config.height);
			xdg_toplevel_set_max_size(top, config.width, config.height);
			wl_surface_commit(surface);
			while (!configured && !closed) {
				if (!connection_.dispatchNative(wl_display_dispatch)) {
					return false;
				}
			}
			if (closed) {
				return false;
			}
			wl_surface_attach(surface, buffer, 0, 0);
			wl_surface_damage(surface, 0, 0, config.width, config.height);
			wl_surface_commit(surface);
			return connection_.flush();
		}

		Presentation present(PixelBuffer p) override {
			if (!configured || closed || connection_.lost) {
				return Presentation::unavailable;
			}
			if (p.width != width * scale || p.height != height * scale) {
				return Presentation::invalid;
			}
			if (pending.size() >= 3) {
				waiting = true;
				return Presentation::busy;
			}
			auto slot = pending.insert(nullptr).first;
			auto b = allocate(p.width, p.height, &p);
			auto node = pending.extract(slot);
			if (!b) {
				return Presentation::failed;
			}
			static const wl_buffer_listener listener{[](void* data, wl_buffer* b) {
				auto& self = *static_cast<WaylandSurface*>(data);
				self.pending.erase(b);
				wl_buffer_destroy(b);
				if (self.waiting) {
					self.waiting = false;
					self.redrawPending = true;
				}
			}};
			if (wl_buffer_add_listener(b, &listener, this)) {
				wl_buffer_destroy(b);
				return Presentation::failed;
			}
			node.value() = b;
			pending.insert(std::move(node));
			wl_surface_attach(surface, b, 0, 0);
			wl_surface_damage(surface, 0, 0, width, height);
			wl_surface_commit(surface);
			return connection_.flush() ? Presentation::presented : Presentation::failed;
		}

		bool maintain() override {
			return !closed && !connection_.lost;
		}

		bool takeRedraw() override {
			return std::exchange(redrawPending, false);
		}
	};

	void WaylandConnection::displayIdentitiesChanged(
	    const std::map<core::u64, DisplayId>& identities) noexcept {
		observations.assign(outputs, identities);
		for (auto* window : windows) {
			try {
				window->observeDisplay();
			} catch (...) {
			}
		}
	}

	WaylandConnection::~WaylandConnection() {
		if (readPrepared) {
			wl_display_cancel_read(display);
		}
		seat.reset();
#ifdef LADYBYTE_TEXT_INPUT_V3
		if (textManager) {
			zwp_text_input_manager_v3_destroy(textManager);
		}
#endif
		outputs.clear();
		if (shell) {
			xdg_wm_base_destroy(shell);
		}
		if (shm) {
			wl_shm_destroy(shm);
		}
		if (compositor) {
			wl_compositor_destroy(compositor);
		}
		if (registry) {
			wl_registry_destroy(registry);
		}
		if (display) {
			wl_display_disconnect(display);
		}
	}

	bool WaylandConnection::initialize() {
		static const wl_registry_listener globals{
		    bind, [](void* data, wl_registry*, uint32_t name) {
			    auto& self = *static_cast<WaylandConnection*>(data);
			    for (auto* global : {&self.compositorName,
				                     &self.shmName,
				                     &self.shellName,
				                     &self.seatName,
				                     &self.textManagerName}) {
				    if (*global == name) {
					    *global = 0;
				    }
			    }
			    self.capabilities_changed();
			    try {
				    self.removeOutput(name);
			    } catch (...) {
				    self.observations.incomplete = true;
			    }
		    }};
		display = wl_display_connect(nullptr);
		if (!display || !(registry = wl_display_get_registry(display))) {
			return false;
		}
		if (wl_registry_add_listener(registry, &globals, this) < 0) {
			return false;
		}
		return dispatchNative(wl_display_roundtrip) && compositor && shm && shell;
	}

	void WaylandConnection::bind(
	    void* data, wl_registry* registry, uint32_t name, const char* interface, uint32_t version) {
		auto& self = *static_cast<WaylandConnection*>(data);
		try {
			if (!std::strcmp(interface, "wl_output")) {
				if (version >= 1) {
					self.bindOutput(name, version);
				} else {
					self.observations.incomplete = true;
				}
				return;
			}
			if (!self.seat->seat && !std::strcmp(interface, "wl_seat")) {
				self.seat->bind(registry, name, version);
				if (self.seat->seat) {
					self.seatName = name;
				}
			}
#ifdef LADYBYTE_TEXT_INPUT_V3
			if (!self.textManager && !std::strcmp(interface, "zwp_text_input_manager_v3")) {
				self.textManager = static_cast<zwp_text_input_manager_v3*>(
				    wl_registry_bind(registry, name, &zwp_text_input_manager_v3_interface, 1));
				if (self.textManager) {
					self.textManagerName = name;
				}
			}
			self.seat->setupText(self.textManager);
#endif
			if (!self.compositor && !std::strcmp(interface, "wl_compositor")) {
				self.scaled = version >= 3;
				self.compositor = static_cast<wl_compositor*>(wl_registry_bind(
				    registry, name, &wl_compositor_interface, std::min(version, 3u)));
				if (self.compositor) {
					self.compositorName = name;
				}
			}
			if (!self.shm && !std::strcmp(interface, "wl_shm")) {
				self.shm =
				    static_cast<wl_shm*>(wl_registry_bind(registry, name, &wl_shm_interface, 1));
				if (self.shm) {
					self.shmName = name;
				}
			}
			if (!self.shell && !std::strcmp(interface, "xdg_wm_base")) {
				self.shell = static_cast<xdg_wm_base*>(
				    wl_registry_bind(registry, name, &xdg_wm_base_interface, 1));
				static const xdg_wm_base_listener listener{
				    [](void*, xdg_wm_base* base, uint32_t serial) {
					    xdg_wm_base_pong(base, serial);
				    }};
				if (self.shell) {
					self.shellName = name;
					xdg_wm_base_add_listener(self.shell, &listener, data);
				}
			}
			self.capabilities_changed();
		} catch (...) {
			// Native protocol callbacks must not unwind through libwayland.
		}
	}

	void WaylandConnection::bindOutput(uint32_t name, uint32_t version) {
		static const wl_output_listener listener{
		    [](void*,
			   wl_output*,
			   int32_t,
			   int32_t,
			   int32_t,
			   int32_t,
			   int32_t,
			   const char*,
			   const char*,
			   int32_t) {},
		    [](void*, wl_output*, uint32_t, int32_t, int32_t, int32_t) {},
		    [](void* data, wl_output*) {
			    try {
				    auto& output = *static_cast<Output*>(data);
				    output.connection.updateOutput(output);
			    } catch (...) {
			    }
		    },
		    [](void* data, wl_output*, int32_t scale) {
			    static_cast<Output*>(data)->scale = scale;
		    }};
		observations.bind(name, version, [&] {
			if (outputs.contains(name)) {
				return true;
			}
			auto output = std::make_unique<Output>(*this);
			output->handle = static_cast<wl_output*>(
			    wl_registry_bind(registry, name, &wl_output_interface, std::min(version, 3u)));
			if (!output->handle ||
			    wl_output_add_listener(output->handle, &listener, output.get()) < 0) {
				return false;
			}
			outputs.emplace(name, std::move(output));
			return true;
		});
	}

	void WaylandConnection::removeOutput(uint32_t name) {
		auto output = outputs.extract(name);
		observations.unresolved.erase(name);
		if (output.empty()) {
			return;
		}
		for (auto* window : windows) {
			window->entered(output.mapped()->handle, false);
		}
	}

	bool WaylandConnection::synchronizeOutputs(bool announce) noexcept {
		return observations.synchronize(
		    outputs,
		    [this](auto name, auto version) {
			    bindOutput(name, version);
		    },
		    [this, announce](const auto& keys) {
			    return syncDisplays(WindowBackend::Wayland, keys, announce);
		    });
	}

	void WaylandConnection::updateOutput(const Output& output) {
		if (output.id) {
			publish(DisplayConfigurationChanged{output.id});
		}
		for (auto* window : windows) {
			if (window->enteredOutputs.contains(output.handle)) {
				window->updateScale();
				window->observeDisplay();
			}
		}
	}

	bool WaylandConnection::disconnect() noexcept {
		if (!lost) {
			lost = true;
			capabilities_changed();
			try {
				using namespace core::io::logging;
				getLogger("Ladybyte").log(LogLevel::Error, "Wayland connection lost");
			} catch (...) {
			}
		}
		return false;
	}

	bool WaylandConnection::flush() {
		if (lost) {
			return false;
		}
		if (wl_display_flush(display) >= 0 || errno == EAGAIN) {
			return true;
		}
		return disconnect();
	}

	short WaylandConnection::prepare(Nanoseconds& timeout) {
		if (lost) {
			return 0;
		}
		readPrepared = wl_display_prepare_read(display) == 0;
		if (!readPrepared) {
			timeout = Nanoseconds{};
		}
		if (seat->next != Nanoseconds::max()) {
			timeout = std::min(timeout, std::max(Nanoseconds{}, seat->next - eventTime()));
		}
		if (wl_display_flush(display) >= 0) {
			return POLLIN;
		}
		if (errno == EAGAIN) {
			return POLLIN | POLLOUT;
		}
		if (readPrepared) {
			wl_display_cancel_read(display);
			readPrepared = false;
		}
		disconnect();
		return 0;
	}

	bool WaylandConnection::finish(short flags) {
		if (readPrepared) {
			readPrepared = false;
			if (flags & POLLIN) {
				if (wl_display_read_events(display) < 0) {
					return disconnect();
				}
			} else {
				wl_display_cancel_read(display);
			}
		}
		if (flags & (POLLERR | POLLHUP | POLLNVAL)) {
			return disconnect();
		}
		return true;
	}

	bool WaylandConnection::dispatch() {
		if (!dispatchNative(wl_display_dispatch_pending)) {
			return false;
		}
		seat->repeat();
		// Display collection can be retried independently of surface events.
		(void)synchronizeOutputs(true);
		return flush();
	}

	std::unique_ptr<LinuxConnection> connectWayland() {
		auto connection = std::make_unique<WaylandConnection>();
		if (!connection->initialize()) {
			return {};
		}
		return connection;
	}

	Owned createWayland(LinuxConnection& state, const WindowConfig& config) {
		auto& connection = static_cast<WaylandConnection&>(state);
		if (connection.lost) {
			return {};
		}
		auto surface = std::make_unique<WaylandSurface>(connection);
		if (!surface->initialize(config)) {
			return {};
		}
		return surface;
	}

}  // namespace ladybyte::platform::detail
