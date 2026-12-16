#include <ladybyte/platform/context.h>

#include <detail/event_runtime.h>
#include <detail/linux/connection.h>

#ifdef LADYBYTE_WEB
#include <emscripten.h>
#endif

namespace ladybyte::platform {
	namespace {
		using C = PlatformCapability;
		using R = CapabilityRequirement;
		using S = CapabilitySupport;
		using detail::CapabilityRegistry;

#ifdef LADYBYTE_WEB
		enum WebFeature : unsigned {
			Dom = 1,
			Pointer = 2,
			Fullscreen = 4,
			PointerLock = 8,
			Composition = 16,
			Visibility = 32,
			PixelRatio = 64
		};

		// Probe the page's APIs without creating a canvas or requesting access.
		// clang-format off
		EM_JS(unsigned, browser_features, (), {
			if (typeof document === 'undefined' || !document.body ||
				typeof HTMLCanvasElement === 'undefined' ||
				typeof ResizeObserver === 'undefined' ||
				typeof AbortController === 'undefined')
				return 0;
			const canvas = HTMLCanvasElement.prototype;
			let flags = 1;
			if (typeof PointerEvent !== 'undefined' && canvas.setPointerCapture)
				flags |= 2;
			if (document.fullscreenEnabled && canvas.requestFullscreen &&
				document.exitFullscreen && navigator.userActivation)
				flags |= 4;
			if (canvas.requestPointerLock)
				flags |= 8;
			if (typeof CompositionEvent !== 'undefined')
				flags |= 16;
			if ('hidden' in document)
				flags |= 32;
			if (typeof devicePixelRatio === 'number')
				flags |= 64;
			return flags;
		});
		// clang-format on

		void describe_web(CapabilityRegistry& registry, unsigned features) noexcept {
			if (!(features & Dom)) {
				return;
			}
			registry.add({C::MultipleWindows, C::WindowResizing, C::PhysicalKeyboard, C::TextInput},
			             S::Partial);
			registry.add({C::VirtualKeyboard, C::VirtualKeyboardControl},
			             S::Partial,
			             R::Foreground | R::UserActivation);
			if (features & PixelRatio) {
				registry.add({C::HighDPI});
			}
			if (features & Composition) {
				registry.add({C::TextComposition});
			}
			if (features & Visibility) {
				registry.add({C::BrowserVisibility,
				              C::ApplicationVisibility,
				              C::ApplicationSuspension,
				              C::ApplicationResumption},
				             S::Partial);
			}
			if (features & Pointer) {
				registry.add({C::TouchInput, C::MultiTouch, C::PointerHover, C::PointerCapture});
			}
			if (features & Fullscreen) {
				registry.add({C::WindowFullscreen}, S::Partial, R::UserActivation | R::Foreground);
			}
			if ((features & (Pointer | PointerLock)) == (Pointer | PointerLock)) {
				registry.add({C::CursorLock, C::RawMouseInput},
				             S::Partial,
				             R::UserActivation | R::Foreground);
			}
		}
#else
		void describe_native([[maybe_unused]] CapabilityRegistry& registry) noexcept {
#if defined(LADYBYTE_WINDOWS) || defined(LADYBYTE_MACOS)
			registry.add({C::MultipleWindows,
			              C::WindowMinimization,
			              C::WindowMaximization,
			              C::WindowFullscreen,
			              C::AlwaysOnTop,
			              C::PhysicalKeyboard,
			              C::TextInput,
			              C::TextComposition,
			              C::PointerHover,
			              C::ApplicationActivation,
			              C::HighDPI,
			              C::MonitorEnumeration,
			              C::PrimaryDisplay});
			registry.add({C::WindowPositioning, C::WindowResizing, C::ServerSideDecorations},
			             S::Partial);
#ifdef LADYBYTE_WINDOWS
			registry.add({C::PointerCapture});
			registry.add({C::KeyboardLayout}, S::Partial);
			registry.add({C::RawMouseInput}, S::Partial, R::Foreground);
#else
			registry.add({C::WindowTransparency});
#endif
#elif defined(LADYBYTE_IOS)
			registry.add({C::MultipleWindows,
			              C::WindowResizing,
			              C::HighDPI,
			              C::ApplicationActivation,
			              C::ApplicationVisibility,
			              C::ApplicationSuspension,
			              C::ApplicationResumption,
			              C::MemoryPressureNotifications},
			             S::Partial);
			registry.add({C::PhysicalKeyboard,
			              C::TouchInput,
			              C::MultiTouch,
			              C::TextInput,
			              C::VirtualKeyboard,
			              C::VirtualKeyboardControl},
			             S::Partial,
			             R::Foreground);
			registry.add({C::MonitorEnumeration, C::PrimaryDisplay}, S::Partial);
#elif defined(LADYBYTE_ANDROID)
			registry.add({C::WindowResizing,
			              C::HighDPI,
			              C::ApplicationVisibility,
			              C::ApplicationSuspension,
			              C::ApplicationResumption,
			              C::MemoryPressureNotifications},
			             S::Partial);
			registry.add({C::PhysicalKeyboard,
			              C::TouchInput,
			              C::MultiTouch,
			              C::VirtualKeyboard,
			              C::VirtualKeyboardControl},
			             S::Partial,
			             R::Foreground);
#elif defined(LADYBYTE_HEADLESS_ONLY)
			registry.add({C::MonitorEnumeration, C::PrimaryDisplay});
#endif
		}
#endif
	}  // namespace

#ifdef LADYBYTE_X11
	void detail::describe_x11(CapabilityRegistry& registry,
	                          bool text,
	                          bool touch,
	                          bool monitorHotplug) noexcept {
		registry.add({C::MultipleWindows, C::PhysicalKeyboard, C::PointerHover});
		registry.add({C::MonitorEnumeration, C::PrimaryDisplay}, S::Partial);
		if (monitorHotplug) {
			registry.add({C::MonitorHotplug}, S::Partial);
		}
		registry.add(
		    {C::WindowPositioning, C::WindowResizing, C::WindowMinimization, C::KeyboardLayout},
		    S::Partial);
		if (text) {
			registry.add({C::TextInput}, S::Partial);
		}
		if (touch) {
			registry.add({C::TouchInput, C::MultiTouch});
		}
	}
#endif

#ifdef LADYBYTE_WAYLAND
	void detail::describe_wayland(CapabilityRegistry& registry,
	                              bool scaled,
	                              bool seat,
	                              bool composition) noexcept {
		registry.add({C::MultipleWindows});
		registry.add({C::WindowMinimization,
		              C::WindowMaximization,
		              C::WindowFullscreen,
		              C::MonitorHotplug,
		              C::MonitorEnumeration},
		             S::Partial);
		if (scaled) {
			registry.add({C::HighDPI}, S::Partial);
		}
		if (seat) {
			registry.add({C::PhysicalKeyboard,
			              C::TouchInput,
			              C::MultiTouch,
			              C::PointerHover,
			              C::TextInput,
			              C::KeyboardLayout},
			             S::Partial);
		}
		if (seat && composition) {
			registry.add({C::TextComposition});
		}
	}
#endif

	PlatformCapabilitySnapshot Context::compiled_capabilities() noexcept {
		CapabilityRegistry registry;
#ifdef LADYBYTE_WEB
		describe_web(registry,
		             Dom | Pointer | Fullscreen | PointerLock | Composition | Visibility |
		                 PixelRatio);
#else
		describe_native(registry);
#endif
#if defined(LADYBYTE_WINDOWS) || defined(LADYBYTE_MACOS) || defined(LADYBYTE_IOS)
		registry.add({C::MonitorHotplug}, S::Partial);
#endif
#ifdef LADYBYTE_X11
		registry.add({C::WindowMaximization, C::WindowFullscreen, C::AlwaysOnTop}, S::Partial);
		detail::describe_x11(registry,
		                     true,
#ifdef LADYBYTE_XINPUT2
		                     true
#else
		                     false
#endif
		                     ,
#ifdef LADYBYTE_XRANDR
		                     true
#else
		                     false
#endif
		);
#endif
#ifdef LADYBYTE_WAYLAND
		detail::describe_wayland(registry,
		                         true,
		                         true,
#ifdef LADYBYTE_TEXT_INPUT_V3
		                         true
#else
		                         false
#endif
		);
#endif
		return registry.snapshot;
	}

	void Context::refresh_capabilities() noexcept {
		CapabilityRegistry registry;
#ifdef LADYBYTE_WEB
		describe_web(registry, browser_features());
#else
		describe_native(registry);
#endif
		if (wayland) {
			wayland->describe_capabilities(registry);
		}
		if (x11) {
			x11->describe_capabilities(registry);
		}
		if (events_ && events_->monitorHotplugObserver) {
			registry.add({C::MonitorHotplug}, S::Partial);
		}
#if defined(LADYBYTE_X11) || defined(LADYBYTE_WAYLAND)
		const bool reconcileDisplays = true;
#else
		const bool reconcileDisplays = events_ && events_->displayAuthority.has_value();
#endif
		if (reconcileDisplays) {
			registry.replace(C::MonitorEnumeration, {});
			registry.replace(C::PrimaryDisplay, {});
			registry.replace(C::MonitorHotplug, {});
			if (events_ && events_->displayAuthority) {
				const auto* source = *events_->displayAuthority == WindowBackend::Wayland
				                         ? wayland.get()
				                         : x11.get();
				if (source && source->displayEnumerationAvailable()) {
					registry.replace(C::MonitorEnumeration,
					                 {CapabilitySupport::Partial, CapabilityRequirement::None});
				}
				if (source && source->primaryDisplayAvailable()) {
					registry.replace(C::PrimaryDisplay,
					                 {CapabilitySupport::Partial, CapabilityRequirement::None});
				}
				if (source && source->displayHotplugAvailable()) {
					registry.replace(C::MonitorHotplug,
					                 {CapabilitySupport::Partial, CapabilityRequirement::None});
				}
			}
		}
		capabilitySnapshot = registry.snapshot;
	}

	bool Context::supportsEvent(EventType type) const noexcept {
		if (!is_main_thread() || !events_) {
			return false;
		}
		using Type = EventType;
		using Capability = PlatformCapability;
#ifdef LADYBYTE_WINDOWS
		if (type == Type::ApplicationQuitRequested) {
			return true;
		}
#endif
#ifdef LADYBYTE_MACOS
		if (type == Type::ApplicationActivated || type == Type::ApplicationDeactivated) {
			return bool(events_->nativeEvents);
		}
		if (type == Type::DisplayConfigurationChanged) {
			return events_->monitorHotplugObserver;
		}
#endif
		if ((type == Type::DisplayConnected || type == Type::DisplayDisconnected ||
		     type == Type::DisplayConfigurationChanged) &&
		    supports(Capability::MonitorHotplug)) {
			return true;
		}

		for (const auto& [id, window] : events_->windows) {
			if (window->surface_->sink != &events_->queue) {
				continue;
			}
			const auto backend = window->backend();
			const auto caps = window->features();
			switch (type) {
				case Type::WindowCreated:
				case Type::WindowDestroyed:
				case Type::SurfaceCreated:
				case Type::SurfaceDestroyed:
					return true;
				case Type::FramebufferResized:
					if (backend != WindowBackend::Android && backend != WindowBackend::UIKit) {
						return true;
					}
					break;
				case Type::WindowCloseRequested:
					if (caps.native && caps.closeCancellation) {
						return true;
					}
					break;
				case Type::WindowFocused:
				case Type::WindowUnfocused:
				case Type::WindowPropertiesChanged:
					if (caps.native) {
						return true;
					}
					break;
				case Type::WindowResized:
					if (caps.native && backend != WindowBackend::Wayland) {
						return true;
					}
					break;
				case Type::WindowMoved:
					if (backend == WindowBackend::Win32 || backend == WindowBackend::Cocoa ||
					    backend == WindowBackend::X11) {
						return true;
					}
					break;
				case Type::WindowScaleChanged:
					if (caps.scale) {
						return true;
					}
					break;
				case Type::KeyPressed:
				case Type::KeyReleased:
					if (caps.keyboard) {
						return true;
					}
					break;
				case Type::KeyRepeated:
					if (caps.keyboard && backend != WindowBackend::UIKit) {
						return true;
					}
					break;
				case Type::TextInput:
					if (caps.text) {
						return true;
					}
					break;
				case Type::TextCompositionStarted:
				case Type::TextCompositionUpdated:
				case Type::TextCompositionEnded:
				case Type::TextCompositionCancelled:
					if (caps.composition) {
						return true;
					}
					break;
				case Type::MouseMoved:
				case Type::MouseButtonPressed:
				case Type::MouseButtonReleased:
				case Type::MouseScrolled:
				case Type::MouseEntered:
				case Type::MouseLeft:
					if (caps.pointer) {
						return true;
					}
					break;
				case Type::TouchStarted:
				case Type::TouchMoved:
				case Type::TouchEnded:
					if (caps.touch) {
						return true;
					}
					break;
				case Type::TouchCancelled:
					if (caps.touch && backend != WindowBackend::X11) {
						return true;
					}
					break;
				case Type::ApplicationActivated:
				case Type::ApplicationDeactivated:
					if (backend == WindowBackend::Win32 || backend == WindowBackend::UIKit) {
						return true;
					}
					break;
				case Type::ApplicationSuspended:
				case Type::ApplicationResumed:
				case Type::ApplicationEnteredBackground:
				case Type::ApplicationEnteredForeground:
					if (supports(Capability::ApplicationVisibility) && caps.hostControlled) {
						return true;
					}
					break;
				case Type::ApplicationLowMemory:
					if (supports(Capability::MemoryPressureNotifications) && caps.hostControlled) {
						return true;
					}
					break;
				case Type::ApplicationQuitRequested:
					if (backend == WindowBackend::Android) {
						return true;
					}
					break;
				case Type::SurfaceResized:
					if (backend == WindowBackend::Android || backend == WindowBackend::UIKit) {
						return true;
					}
					break;
				case Type::DisplayConfigurationChanged:
					if (backend == WindowBackend::Android || backend == WindowBackend::Web) {
						return true;
					}
					break;
				case Type::WindowMinimized:
					if (backend == WindowBackend::Win32 || backend == WindowBackend::Cocoa ||
					    backend == WindowBackend::X11) {
						return true;
					}
					break;
				case Type::WindowMaximized:
				case Type::WindowRestored:
					if (backend == WindowBackend::Win32 || backend == WindowBackend::Cocoa ||
					    backend == WindowBackend::X11 || backend == WindowBackend::Wayland) {
						return true;
					}
					break;
				case Type::KeyboardLayoutChanged:
					if (caps.keyboard &&
					    (backend == WindowBackend::Win32 || backend == WindowBackend::X11 ||
					     backend == WindowBackend::Wayland)) {
						return true;
					}
					break;
				case Type::WindowRedrawRequested:
					if (backend == WindowBackend::Win32 || backend == WindowBackend::X11 ||
					    backend == WindowBackend::Wayland || backend == WindowBackend::Android) {
						return true;
					}
					break;
				case Type::MouseCaptureLost:
					if (caps.pointer &&
					    (backend == WindowBackend::Win32 || backend == WindowBackend::Web)) {
						return true;
					}
					break;
				default:
					return false;
			}
		}
		return false;
	}

}  // namespace ladybyte::platform
