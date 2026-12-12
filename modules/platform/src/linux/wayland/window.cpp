#include "surface.h"
#include "xdg-shell-client-protocol.h"
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <poll.h>
#include <unistd.h>
#include <wayland-client.h>

namespace ladybyte::app::detail {

	struct WaylandSurface final : Surface {
		WaylandSurface() : Surface(WindowBackend::Wayland) {
		}
		wl_display	  *display = wl_display_connect(nullptr);
		wl_registry	  *registry{};
		wl_compositor *compositor{};
		wl_shm		  *shm{};
		xdg_wm_base	  *shell{};
		wl_surface	  *surface{};
		xdg_surface	  *role{};
		xdg_toplevel  *top{};
		wl_buffer	  *buffer{};
		bool		   configured = false;
		bool		   closed	  = false;

		~WaylandSurface() override {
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
						 const char *interface, uint32_t) {
			auto &self = *static_cast<WaylandSurface *>(data);
			if (!self.compositor && !std::strcmp(interface, "wl_compositor"))
				self.compositor = static_cast<wl_compositor *>(wl_registry_bind(
					registry, name, &wl_compositor_interface, 1));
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

		bool initialize(const WindowConfig &config) {
			static const wl_registry_listener globals{
				bind, [](void *, wl_registry *, uint32_t) {}};
			if (!display || !(registry = wl_display_get_registry(display)))
				return false;
			wl_registry_add_listener(registry, &globals, this);
			if (wl_display_roundtrip(display) < 0 || !compositor || !shm ||
				!shell)
				return false;

			// A Wayland toplevel is not mapped until its first buffer is
			// committed. A zero-filled XRGB buffer gives us an opaque black
			// initial frame.
			const int size = config.width * config.height * 4;
			std::unique_ptr<FILE, decltype(&std::fclose)> file(std::tmpfile(),
															   std::fclose);
			if (!file || ftruncate(fileno(file.get()), size))
				return false;
			auto *pool = wl_shm_create_pool(shm, fileno(file.get()), size);
			if (!pool)
				return false;
			buffer = wl_shm_pool_create_buffer(pool, 0, config.width,
											   config.height, config.width * 4,
											   WL_SHM_FORMAT_XRGB8888);
			wl_shm_pool_destroy(pool);
			if (!buffer ||
				!(surface = wl_compositor_create_surface(compositor)))
				return false;
			role = xdg_wm_base_get_xdg_surface(shell, surface);
			if (!role || !(top = xdg_surface_get_toplevel(role)))
				return false;

			static const xdg_surface_listener configure{
				[](void *data, xdg_surface *role, uint32_t serial) {
					xdg_surface_ack_configure(role, serial);
					static_cast<WaylandSurface *>(data)->configured = true;
				}};
			static const xdg_toplevel_listener events{
				[](void *, xdg_toplevel *, int32_t, int32_t, wl_array *) {},
				[](void *data, xdg_toplevel *) {
					static_cast<WaylandSurface *>(data)->closed = true;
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

		bool poll() override {
			// This connection is private to the window and has a single reader.
			if (wl_display_dispatch_pending(display) < 0 || closed)
				return false;
			if (wl_display_flush(display) < 0 && errno != EAGAIN)
				return false;
			pollfd fd{wl_display_get_fd(display), POLLIN, 0};
			int	   ready = ::poll(&fd, 1, 0);
			if (ready < 0)
				return errno == EINTR;
			if (fd.revents & (POLLERR | POLLHUP | POLLNVAL))
				return false;
			if ((fd.revents & POLLIN) && wl_display_dispatch(display) < 0)
				return false;
			return !closed;
		}
	};

	Owned createWayland(const WindowConfig &config) {
		auto surface = std::make_unique<WaylandSurface>();
		if (!surface->initialize(config))
			return {};
		return surface;
	}

} // namespace ladybyte::app::detail
