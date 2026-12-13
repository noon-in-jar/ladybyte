/// @file
/// @brief Wayland input device and text protocol listeners.
#pragma once
#include <ladybyte/core/time/clock.h>
#include <algorithm>
#include <ladybyte/app/detail/keys.h>
#include <ladybyte/app/detail/surface.h>
#include <map>
#include <sys/mman.h>
#include <unistd.h>
#include <wayland-client.h>
#include <xkbcommon/xkbcommon.h>
#ifdef LADYBYTE_TEXT_INPUT_V3
#include "text-input-v3.h"
#endif
namespace ladybyte::app::detail {
	// Version four adds repeat_info and needs the seat name listener.
	/// @brief Manage the input proxies for one Wayland seat.
	struct Seat {
		Surface				   &out;
		wl_seat				   *seat{};
		wl_pointer			   *pointer{};
		wl_keyboard			   *keyboard{};
		wl_touch			   *touch{};
		xkb_context			   *context = xkb_context_new(XKB_CONTEXT_NO_FLAGS);
		xkb_state			   *state{};
		Point					position;
		int						rate = 25, delay = 600;
		std::optional<unsigned> held;
		Nanoseconds				next = Nanoseconds::max();
		/// @brief Cancel keyboard repeat and clear its wake deadline.
		void stop() {
			held.reset();
			next = Nanoseconds::max();
		}
		/// @brief Emit a due repeat and schedule the next interval.
		void repeat() {
			if (held && rate > 0 && eventTime() >= next) {
				key(*held, true, true);
				next = eventTime() + Nanoseconds(1000000000 / rate);
			}
		}
		std::map<int, Point> contacts;
		/// @brief Borrow the owning surface for translated events.
		explicit Seat(Surface &s) : out(s) {
		}
		bool editing{};
#ifdef LADYBYTE_TEXT_INPUT_V3
		zwp_text_input_manager_v3 *manager{};
		zwp_text_input_v3		  *input{};
		bool					   composing{};
		std::optional<std::string> preedit, commit;
		/// @brief Bind the text input protocol once the manager and seat exist.
		void setupText() {
			if (!manager || !seat || input)
				return;
			input = zwp_text_input_manager_v3_get_text_input(manager, seat);
			static const zwp_text_input_v3_listener listener{
				[](void *d, zwp_text_input_v3 *i, wl_surface *) {
					from(d).editing = true;
					zwp_text_input_v3_enable(i);
					zwp_text_input_v3_commit(i);
				},
				[](void *d, zwp_text_input_v3 *i, wl_surface *) {
					auto &s	  = from(d);
					s.editing = false;
					if (s.composing)
						s.out.emit(TextCompositionCancelled{});
					s.composing = false;
					s.preedit.reset();
					s.commit.reset();
					zwp_text_input_v3_disable(i);
					zwp_text_input_v3_commit(i);
				},
				[](void *d, zwp_text_input_v3 *, const char *v, int32_t,
				   int32_t) { from(d).preedit = v ? v : ""; },
				[](void *d, zwp_text_input_v3 *, const char *v) {
					from(d).commit = v ? v : "";
				},
				[](void *, zwp_text_input_v3 *, uint32_t, uint32_t) {},
				[](void *d, zwp_text_input_v3 *, uint32_t) {
					auto &s = from(d);
					if (s.composing &&
						(s.commit || (s.preedit && s.preedit->empty()))) {
						if (s.commit)
							s.out.emit(TextCompositionEnded{});
						else
							s.out.emit(TextCompositionCancelled{});
						s.composing = false;
					}
					if (s.commit && !s.commit->empty())
						s.out.emit(TextInput{std::move(*s.commit)});
					if (s.preedit && !s.preedit->empty()) {
						if (!s.composing)
							s.out.emit(TextCompositionStarted{});
						s.composing = true;
						s.out.emit(
							TextCompositionUpdated{std::move(*s.preedit)});
					}
					s.commit.reset();
					s.preedit.reset();
				}};
			if (input)
				zwp_text_input_v3_add_listener(input, &listener, this);
		}
#endif
		/// @brief Release protocol objects and keyboard state before
		/// disconnecting.
		~Seat() {
#ifdef LADYBYTE_TEXT_INPUT_V3
			if (input)
				zwp_text_input_v3_destroy(input);
			if (manager)
				zwp_text_input_manager_v3_destroy(manager);
#endif
			if (pointer)
				wl_pointer_destroy(pointer);
			if (keyboard)
				wl_keyboard_destroy(keyboard);
			if (touch)
				wl_touch_destroy(touch);
			if (seat)
				wl_seat_destroy(seat);
			xkb_state_unref(state);
			xkb_context_unref(context);
		}
		/// @brief Recover the seat registered as listener data.
		static Seat &from(void *d) {
			return *static_cast<Seat *>(d);
		}
		/// @brief Convert Wayland fixed-point coordinates to logical units.
		static Point point(wl_fixed_t x, wl_fixed_t y) {
			return {wl_fixed_to_double(x), wl_fixed_to_double(y)};
		}
		/// @brief Bind a seat at the highest supported protocol version.
		void bind(wl_registry *r, uint32_t name, uint32_t version) {
			seat = static_cast<wl_seat *>(wl_registry_bind(
				r, name, &wl_seat_interface, std::min(version, 4u)));
			static const wl_seat_listener listener{
				[](void *d, wl_seat *, uint32_t mask) {
					from(d).devices(mask);
				},
				[](void *, wl_seat *, const char *) {}};
			if (seat)
				wl_seat_add_listener(seat, &listener, this);
		}
		/// @brief Translate an XKB key transition or repeat and optional text.
		void key(unsigned code, bool down, bool repeated) {
			auto	&s = *this;
			unsigned sym =
				s.state ? xkb_state_key_get_one_sym(s.state, code + 8) : 0;
			auto mod = [&](const char *name) {
				return s.state &&
					   xkb_state_mod_name_is_active(
						   s.state, name, XKB_STATE_MODS_EFFECTIVE) > 0;
			};
			unsigned mods = mod("Shift") | (mod("Control") << 1) |
							(mod("Mod1") << 2) | (mod("Mod4") << 3);
			if (down) {
				if (repeated)
					s.out.emit(KeyRepeated{scanPosition(code), sym, mods});
				else {
					s.out.emit(KeyPressed{scanPosition(code), sym, mods});
					if (rate > 0 && state &&
						xkb_keymap_key_repeats(xkb_state_get_keymap(state),
											   code + 8)) {
						held = code;
						next = eventTime() + core::time::Milliseconds(delay);
					}
				}
				if (!editing && s.state) {
					char buf[64];
					auto n = xkb_state_key_get_utf8(s.state, code + 8, buf,
													sizeof buf);
					if (n > 0 && n < int(sizeof buf))
						s.out.emit(TextInput{std::string(buf, n)});
				}
			} else {
				if (held == code)
					stop();
				s.out.emit(KeyReleased{scanPosition(code), sym, mods});
			}
		}
		/// @brief Reconcile keyboard, touch and pointer proxies with the seat
		/// mask.
		void devices(uint32_t mask) {
			static const wl_pointer_listener mouse{
				[](void *d, wl_pointer *, uint32_t, wl_surface *, wl_fixed_t x,
				   wl_fixed_t y) {
					auto &s	   = from(d);
					s.position = point(x, y);
					s.out.emit(MouseEntered{}, 1);
					s.out.motion(s.position);
				},
				[](void *d, wl_pointer *, uint32_t, wl_surface *) {
					from(d).out.previous.reset();
					from(d).out.emit(MouseLeft{}, 1);
				},
				[](void *d, wl_pointer *, uint32_t, wl_fixed_t x,
				   wl_fixed_t y) {
					auto &s	   = from(d);
					s.position = point(x, y);
					s.out.motion(s.position);
				},
				[](void *d, wl_pointer *, uint32_t, uint32_t, uint32_t code,
				   uint32_t down) {
					if (code < 0x110 || code > 0x112)
						return;
					auto &s = from(d);
					auto  b = code == 0x110	  ? Button::Left
							  : code == 0x111 ? Button::Right
											  : Button::Middle;
					if (down)
						s.out.emit(MouseButtonPressed{b, s.position}, 1);
					else
						s.out.emit(MouseButtonReleased{b, s.position}, 1);
				},
				[](void *d, wl_pointer *, uint32_t, uint32_t axis,
				   wl_fixed_t value) {
					auto delta = wl_fixed_to_double(value);
					from(d).out.emit(
						MouseScrolled{axis ? Point{delta, 0} : Point{0, delta},
									  ScrollUnit::Pixels},
						1);
				}};
			static const wl_keyboard_listener keys{
				[](void *d, wl_keyboard *, uint32_t format, int32_t fd,
				   uint32_t size) {
					auto &s = from(d);
					auto p = mmap(nullptr, size, PROT_READ, MAP_PRIVATE, fd, 0);
					::close(fd);
					if (p == MAP_FAILED)
						return;
					s.stop();
					xkb_state_unref(s.state);
					s.state = nullptr;
					if (s.context &&
						format == WL_KEYBOARD_KEYMAP_FORMAT_XKB_V1 && size) {
						auto map = xkb_keymap_new_from_buffer(
							s.context, static_cast<char *>(p), size - 1,
							XKB_KEYMAP_FORMAT_TEXT_V1,
							XKB_KEYMAP_COMPILE_NO_FLAGS);
						if (map) {
							s.state = xkb_state_new(map);
							xkb_keymap_unref(map);
						}
					}
					munmap(p, size);
					s.out.emit(KeyboardLayoutChanged{});
				},
				[](void *d, wl_keyboard *, uint32_t, wl_surface *, wl_array *) {
					from(d).out.emit(WindowFocused{});
				},
				[](void *d, wl_keyboard *, uint32_t, wl_surface *) {
					from(d).stop();
					from(d).out.emit(WindowUnfocused{});
				},
				[](void *d, wl_keyboard *, uint32_t, uint32_t, uint32_t code,
				   uint32_t down) { from(d).key(code, down, false); },
				[](void *d, wl_keyboard *, uint32_t, uint32_t depressed,
				   uint32_t latched, uint32_t locked, uint32_t group) {
					auto s = from(d).state;
					if (s)
						xkb_state_update_mask(s, depressed, latched, locked, 0,
											  0, group);
				},
				[](void *d, wl_keyboard *, int32_t rate, int32_t delay) {
					auto &s = from(d);
					s.stop();
					s.rate	= std::clamp(rate, 0, 1000);
					s.delay = std::max(delay, 0);
				}};
			static const wl_touch_listener fingers{
				[](void	  *d, wl_touch *, uint32_t, uint32_t, wl_surface *,
				   int32_t id, wl_fixed_t x, wl_fixed_t y) {
					auto &s		   = from(d);
					s.contacts[id] = point(x, y);
					s.out.emit(TouchStarted{id, s.contacts[id]}, 2);
				},
				[](void *d, wl_touch *, uint32_t, uint32_t, int32_t id) {
					auto &s = from(d);
					s.out.emit(TouchEnded{id, s.contacts[id]}, 2);
					s.contacts.erase(id);
				},
				[](void *d, wl_touch *, uint32_t, int32_t id, wl_fixed_t x,
				   wl_fixed_t y) {
					auto &s		   = from(d);
					s.contacts[id] = point(x, y);
					s.out.emit(TouchMoved{id, s.contacts[id]}, 2);
				},
				[](void *, wl_touch *) {},
				[](void *d, wl_touch *) { from(d).cancel(); }};
			if (mask & WL_SEAT_CAPABILITY_POINTER) {
				if (!pointer && (pointer = wl_seat_get_pointer(seat)))
					wl_pointer_add_listener(pointer, &mouse, this);
			} else if (pointer) {
				wl_pointer_destroy(pointer);
				pointer = nullptr;
				out.emit(MouseCaptureLost{}, 1);
			}
			if (mask & WL_SEAT_CAPABILITY_KEYBOARD) {
				if (!keyboard && (keyboard = wl_seat_get_keyboard(seat)))
					wl_keyboard_add_listener(keyboard, &keys, this);
			} else if (keyboard) {
				wl_keyboard_destroy(keyboard);
				keyboard = nullptr;
				stop();
				out.emit(WindowUnfocused{});
			}
			if (mask & WL_SEAT_CAPABILITY_TOUCH) {
				if (!touch && (touch = wl_seat_get_touch(seat)))
					wl_touch_add_listener(touch, &fingers, this);
			} else if (touch) {
				wl_touch_destroy(touch);
				touch = nullptr;
				cancel();
			}
		}
		/// @brief Cancel all active contacts before removing the touch device.
		void cancel() {
			for (auto &[id, p]: contacts)
				out.emit(TouchCancelled{id, p}, 2);
			contacts.clear();
		}
	};
} // namespace ladybyte::app::detail
