#include <ladybyte/core/types.h>
#include "xdg-shell-client-protocol.h"
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <ladybyte/app/detail/linux/wayland/seat.h>
#include <poll.h>
#include <set>
#include <unistd.h>
#include <wayland-client.h>

namespace ladybyte::app::detail {

	struct WaylandSurface final : Surface {
		WaylandSurface() : Surface(WindowBackend::Wayland) {
		}
		wl_display			 *display = wl_display_connect(nullptr);
		wl_registry			 *registry{};
		wl_compositor		 *compositor{};
		wl_shm				 *shm{};
		xdg_wm_base			 *shell{};
		wl_surface			 *surface{};
		xdg_surface			 *role{};
		xdg_toplevel		 *top{};
		wl_buffer			 *buffer{};
		std::set<wl_buffer *> pending;
		bool				  waiting{};
		bool				  configured = false;
		bool				  closed	 = false;

		struct Output {
			WaylandSurface *owner;
			wl_output	   *handle{};
			int				scale = 1;
			bool			entered{};
			~Output() {
				if (handle)
					wl_output_destroy(handle);
			}
		};
		std::map<uint32_t, std::unique_ptr<Output>> outputs;
		int	 width{}, height{}, scale = 1;
		bool scaled{};
		bool fullscreen{}, active{}, maximized{};
		void observeDisplay() {
			DisplayId displayId{};
			int bestScale{};
			for (const auto &[id, output] : outputs) {
				if (output->entered && output->scale > bestScale) {
					displayId = id;
					bestScale = output->scale;
				}
			}
			emit(WindowPropertiesChanged{.displayId = displayId});
		}
		void observeMode() {
			emit(WindowPropertiesChanged{.fullscreen = fullscreen, .active = active});
			if (maximized)
				emit(WindowMaximized{});
			else
				emit(WindowRestored{});
		}
		bool perform(WindowAction action) override {
			switch (action) {
				case WindowAction::fullscreen:
					if (fullscreen)
						xdg_toplevel_unset_fullscreen(top);
					else
						xdg_toplevel_set_fullscreen(top, nullptr);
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
			return wl_display_flush(display) >= 0 || errno == EAGAIN;
		}
		void updateScale() {
			if (!scaled || !surface || !configured)
				return;
			int factor = 1;
			for (auto &[id, o]: outputs)
				if (o->entered)
					factor = std::max(factor, o->scale);
			if (scale == factor || factor > 16)
				return;
			auto replacement = allocate(width * factor, height * factor);
			if (!replacement)
				return;
			wl_buffer_destroy(buffer);
			buffer = replacement;
			scale  = factor;
			wl_surface_set_buffer_scale(surface, scale);
			wl_surface_attach(surface, buffer, 0, 0);
			wl_surface_damage(surface, 0, 0, width, height);
			wl_surface_commit(surface);
			emit(WindowScaleChanged{core::f64(scale)});
			emit(FramebufferResized{width * scale, height * scale});
		}
		void entered(wl_output *handle, bool value) {
			for (auto &[id, o]: outputs)
				if (o->handle == handle)
					o->entered = value;
			updateScale();
			observeDisplay();
		}
		void output(wl_registry *r, uint32_t name) {
			static const wl_output_listener listener{
				[](void *, wl_output *, int32_t, int32_t, int32_t, int32_t,
				   int32_t, const char *, const char *, int32_t) {},
				[](void *, wl_output *, uint32_t, int32_t, int32_t, int32_t) {},
				[](void *d, wl_output *) {
					static_cast<Output *>(d)->owner->updateScale();
				},
				[](void *d, wl_output *, int32_t scale) {
					static_cast<Output *>(d)->scale = scale;
				}};
			auto o	  = std::make_unique<Output>();
			o->owner  = this;
			o->handle = static_cast<wl_output *>(
				wl_registry_bind(r, name, &wl_output_interface, 2));
			if (!o->handle)
				return;
			wl_output_add_listener(o->handle, &listener, o.get());
			outputs[name] = std::move(o);
			emit(DisplayConnected{name});
		}
		PlatformCapabilities features() const override {
			auto caps	  = Surface::features();
			caps.keyboard = seat->keyboard;
			caps.pointer  = seat->pointer;
			caps.touch	  = seat->touch;
			caps.text	  = seat->state;
#ifdef LADYBYTE_TEXT_INPUT_V3
			caps.composition = seat->input;
			caps.text |= caps.composition;
#endif
			caps.scale = scaled;
			return caps;
		}
		void attached() override {
			observeDisplay();
			observeMode();
			emit(WindowScaleChanged{core::f64(scale)});
			emit(FramebufferResized{width * scale, height * scale});
		}
		std::unique_ptr<Seat> seat = std::make_unique<Seat>(*this);
		~WaylandSurface() override {
			for (auto b: pending)
				wl_buffer_destroy(b);
			outputs.clear();
			seat.reset();
			if (top)
				xdg_toplevel_destroy(top);
			if (role)
				xdg_surface_destroy(role);
			if (surface)
				wl_surface_destroy(surface);
			if (buffer)
				wl_buffer_destroy(buffer);
			if (shell)
				xdg_wm_base_destroy(shell);
			if (shm)
				wl_shm_destroy(shm);
			if (compositor)
				wl_compositor_destroy(compositor);
			if (registry)
				wl_registry_destroy(registry);
			if (display)
				wl_display_disconnect(display);
		}

		static void bind(void *data, wl_registry *registry, uint32_t name,
						 const char *interface, uint32_t version) {
			auto &self = *static_cast<WaylandSurface *>(data);
			if (!self.seat->seat && !std::strcmp(interface, "wl_seat"))
				self.seat->bind(registry, name, version);
#ifdef LADYBYTE_TEXT_INPUT_V3
			if (!self.seat->manager &&
				!std::strcmp(interface, "zwp_text_input_manager_v3"))
				self.seat->manager = static_cast<zwp_text_input_manager_v3 *>(
					wl_registry_bind(registry, name,
									 &zwp_text_input_manager_v3_interface, 1));
			self.seat->setupText();
#endif
			if (version >= 2 && !std::strcmp(interface, "wl_output"))
				self.output(registry, name);
			if (!self.compositor && !std::strcmp(interface, "wl_compositor")) {
				self.scaled		= version >= 3;
				self.compositor = static_cast<wl_compositor *>(
					wl_registry_bind(registry, name, &wl_compositor_interface,
									 std::min(version, 3u)));
			}
			if (!self.shm && !std::strcmp(interface, "wl_shm"))
				self.shm = static_cast<wl_shm *>(
					wl_registry_bind(registry, name, &wl_shm_interface, 1));
			if (!self.shell && !std::strcmp(interface, "xdg_wm_base")) {
				self.shell = static_cast<xdg_wm_base *>(wl_registry_bind(
					registry, name, &xdg_wm_base_interface, 1));
				static const xdg_wm_base_listener listener{
					[](void *, xdg_wm_base *base, uint32_t serial) {
						xdg_wm_base_pong(base, serial);
					}};
				if (self.shell)
					xdg_wm_base_add_listener(self.shell, &listener, data);
			}
		}

		wl_buffer *allocate(int w, int h, const PixelBuffer *pixels = nullptr) {
			if (w > INT32_MAX / 4 / h)
				return nullptr;
			const int									  size = w * h * 4;
			std::unique_ptr<FILE, decltype(&std::fclose)> file(std::tmpfile(),
															   std::fclose);
			if (!file || ftruncate(fileno(file.get()), size))
				return nullptr;
			if (pixels && (std::fwrite(pixels->bytes.data(), 1, size,
									   file.get()) != size_t(size) ||
						   std::fflush(file.get())))
				return nullptr;
			auto *pool = wl_shm_create_pool(shm, fileno(file.get()), size);
			if (!pool)
				return nullptr;
			auto result = wl_shm_pool_create_buffer(pool, 0, w, h, w * 4,
													WL_SHM_FORMAT_XRGB8888);
			wl_shm_pool_destroy(pool);
			return result;
		}
		bool initialize(const WindowConfig &config) {
			static const wl_registry_listener globals{
				bind, [](void *d, wl_registry *, uint32_t name) {
					auto &s = *static_cast<WaylandSurface *>(d);
					if (s.outputs.erase(name)) {
						s.emit(DisplayDisconnected{name});
						s.updateScale();
						s.observeDisplay();
					}
				}};
			if (!display || !(registry = wl_display_get_registry(display)))
				return false;
			wl_registry_add_listener(registry, &globals, this);
			if (wl_display_roundtrip(display) < 0 || !compositor || !shm ||
				!shell)
				return false;

			// A Wayland toplevel is not mapped until its first buffer is
			// committed. A zero-filled XRGB buffer gives us an opaque black
			// initial frame.
			width  = config.width;
			height = config.height;
			buffer = allocate(width, height);
			if (!buffer ||
				!(surface = wl_compositor_create_surface(compositor)))
				return false;
			static const wl_surface_listener changes{
				[](void *d, wl_surface *, wl_output *o) {
					static_cast<WaylandSurface *>(d)->entered(o, true);
				},
				[](void *d, wl_surface *, wl_output *o) {
					static_cast<WaylandSurface *>(d)->entered(o, false);
				}};
			wl_surface_add_listener(surface, &changes, this);
			role = xdg_wm_base_get_xdg_surface(shell, surface);
			if (!role || !(top = xdg_surface_get_toplevel(role)))
				return false;

			static const xdg_surface_listener configure{
				[](void *data, xdg_surface *role, uint32_t serial) {
					xdg_surface_ack_configure(role, serial);
					auto &s = *static_cast<WaylandSurface *>(data);
					s.configured = true;
					s.observeMode();
				}};
			static const xdg_toplevel_listener events{
				[](void *data, xdg_toplevel *, int32_t, int32_t, wl_array *states) {
					auto &s = *static_cast<WaylandSurface *>(data);
					s.fullscreen = s.active = s.maximized = false;
					auto values = static_cast<const uint32_t *>(states->data);
					for (size_t i = 0; i < states->size / sizeof(*values); ++i) {
						s.fullscreen |= values[i] == XDG_TOPLEVEL_STATE_FULLSCREEN;
						s.active |= values[i] == XDG_TOPLEVEL_STATE_ACTIVATED;
						s.maximized |= values[i] == XDG_TOPLEVEL_STATE_MAXIMIZED;
					}
				},
				[](void *data, xdg_toplevel *) {
					auto &s	 = *static_cast<WaylandSurface *>(data);
					s.closed = !s.requestClose();
				}};
			xdg_surface_add_listener(role, &configure, this);
			xdg_toplevel_add_listener(top, &events, this);
			xdg_toplevel_set_title(top, config.title.c_str());
			xdg_toplevel_set_min_size(top, config.width, config.height);
			xdg_toplevel_set_max_size(top, config.width, config.height);
			wl_surface_commit(surface);
			while (!configured && !closed)
				if (wl_display_dispatch(display) < 0)
					return false;
			if (closed)
				return false;
			wl_surface_attach(surface, buffer, 0, 0);
			wl_surface_damage(surface, 0, 0, config.width, config.height);
			wl_surface_commit(surface);
			return poll();
		}

		Nanoseconds deadline() const override {
			return seat->next;
		}
		int descriptor() const override {
			return wl_display_get_fd(display);
		}
		short prepare() override {
			while (wl_display_prepare_read(display) != 0)
				if (wl_display_dispatch_pending(display) < 0)
					return 0;
			if (wl_display_flush(display) >= 0)
				return POLLIN;
			if (errno == EAGAIN)
				return POLLIN | POLLOUT;
			wl_display_cancel_read(display);
			return 0;
		}
		bool finish(short flags) override {
			if (flags & POLLIN) {
				if (wl_display_read_events(display) < 0)
					return false;
			} else
				wl_display_cancel_read(display);
			if (flags & (POLLERR | POLLHUP | POLLNVAL))
				return false;
			if (wl_display_dispatch_pending(display) < 0)
				return false;
			return !closed &&
				   (wl_display_flush(display) >= 0 || errno == EAGAIN);
		}
		Presentation present(PixelBuffer p) override {

			if (!configured || closed)
				return Presentation::unavailable;
			if (p.width != width * scale || p.height != height * scale)
				return Presentation::invalid;
			if (pending.size() >= 3) {
				waiting = true;
				return Presentation::busy;
			}
			auto slot = pending.insert(nullptr).first;
			auto b	  = allocate(p.width, p.height, &p);
			auto node = pending.extract(slot);
			if (!b)
				return Presentation::failed;
			static const wl_buffer_listener listener{
				[](void *data, wl_buffer *b) {
					auto &self = *static_cast<WaylandSurface *>(data);
					self.pending.erase(b);
					wl_buffer_destroy(b);
					if (self.waiting) {
						self.waiting = false;
						self.requestRedraw();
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
			return wl_display_flush(display) < 0 && errno != EAGAIN
					   ? Presentation::failed
					   : Presentation::presented;
		}
		bool poll() override {
			pollfd fd{descriptor(), prepare(), 0};
			if (!fd.events)
				return false;
			if (::poll(&fd, 1, 0) < 0) {
				bool retry = errno == EINTR;
				wl_display_cancel_read(display);
				return retry;
			}
			bool ok = finish(fd.revents);
			seat->repeat();
			return ok;
		}
	};

	Owned createWayland(const WindowConfig &config) {
		auto surface = std::make_unique<WaylandSurface>();
		if (!surface->initialize(config))
			return {};
		return surface;
	}

} // namespace ladybyte::app::detail
