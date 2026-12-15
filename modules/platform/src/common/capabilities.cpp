#include <detail/linux/connection.h>
#include <ladybyte/platform/context.h>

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
			Dom			= 1,
			Pointer		= 2,
			Fullscreen	= 4,
			PointerLock = 8,
			Composition = 16,
			Visibility	= 32,
			PixelRatio	= 64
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

		void describe_web(CapabilityRegistry &registry,
						  unsigned			  features) noexcept {
			if (!(features & Dom))
				return;
			registry.add({C::MultipleWindows, C::WindowResizing,
						  C::PhysicalKeyboard, C::TextInput},
						 S::Partial);
			registry.add({C::VirtualKeyboard, C::VirtualKeyboardControl},
						 S::Partial, R::Foreground | R::UserActivation);
			if (features & PixelRatio)
				registry.add({C::HighDPI});
			if (features & Composition)
				registry.add({C::TextComposition});
			if (features & Visibility)
				registry.add({C::BrowserVisibility, C::ApplicationVisibility,
							  C::ApplicationSuspension,
							  C::ApplicationResumption},
							 S::Partial);
			if (features & Pointer)
				registry.add({C::TouchInput, C::MultiTouch, C::PointerHover,
							  C::PointerCapture});
			if (features & Fullscreen)
				registry.add({C::WindowFullscreen}, S::Partial,
							 R::UserActivation | R::Foreground);
			if ((features & (Pointer | PointerLock)) == (Pointer | PointerLock))
				registry.add({C::CursorLock, C::RawMouseInput}, S::Partial,
							 R::UserActivation | R::Foreground);
		}
#else
		void describe_native(
			[[maybe_unused]] CapabilityRegistry &registry) noexcept {
#if defined(LADYBYTE_WINDOWS) || defined(LADYBYTE_MACOS)
			registry.add({C::MultipleWindows, C::WindowMinimization,
						  C::WindowMaximization, C::WindowFullscreen,
						  C::AlwaysOnTop, C::PhysicalKeyboard, C::TextInput,
						  C::TextComposition, C::PointerHover,
						  C::ApplicationActivation, C::HighDPI});
			registry.add({C::WindowPositioning, C::WindowResizing,
						  C::ServerSideDecorations},
						 S::Partial);
#ifdef LADYBYTE_WINDOWS
			registry.add({C::PointerCapture});
			registry.add({C::KeyboardLayout}, S::Partial);
			registry.add({C::RawMouseInput}, S::Partial, R::Foreground);
#else
			registry.add({C::WindowTransparency});
#endif
#elif defined(LADYBYTE_IOS)
			registry.add({C::MultipleWindows, C::WindowResizing, C::HighDPI,
						  C::ApplicationActivation, C::ApplicationVisibility,
						  C::ApplicationSuspension, C::ApplicationResumption,
						  C::MemoryPressureNotifications},
						 S::Partial);
			registry.add({C::PhysicalKeyboard, C::TouchInput, C::MultiTouch,
						  C::TextInput, C::VirtualKeyboard,
						  C::VirtualKeyboardControl},
						 S::Partial, R::Foreground);
#elif defined(LADYBYTE_ANDROID)
			registry.add({C::WindowResizing, C::HighDPI,
						  C::ApplicationVisibility, C::ApplicationSuspension,
						  C::ApplicationResumption,
						  C::MemoryPressureNotifications},
						 S::Partial);
			registry.add({C::PhysicalKeyboard, C::TouchInput, C::MultiTouch,
						  C::VirtualKeyboard, C::VirtualKeyboardControl},
						 S::Partial, R::Foreground);
#endif
		}
#endif
	} // namespace

#ifdef LADYBYTE_X11
	void detail::describe_x11(CapabilityRegistry &registry, bool text,
							  bool touch) noexcept {
		registry.add(
			{C::MultipleWindows, C::PhysicalKeyboard, C::PointerHover});
		registry.add({C::WindowPositioning, C::WindowResizing,
					  C::WindowMinimization, C::KeyboardLayout},
					 S::Partial);
		if (text)
			registry.add({C::TextInput}, S::Partial);
		if (touch)
			registry.add({C::TouchInput, C::MultiTouch});
	}
#endif

#ifdef LADYBYTE_WAYLAND
	void detail::describe_wayland(CapabilityRegistry &registry, bool scaled,
								  bool seat, bool composition) noexcept {
		registry.add({C::MultipleWindows});
		registry.add({C::WindowMinimization, C::WindowMaximization,
					  C::WindowFullscreen, C::MonitorHotplug},
					 S::Partial);
		if (scaled)
			registry.add({C::HighDPI}, S::Partial);
		if (seat)
			registry.add({C::PhysicalKeyboard, C::TouchInput, C::MultiTouch,
						  C::PointerHover, C::TextInput, C::KeyboardLayout},
						 S::Partial);
		if (seat && composition)
			registry.add({C::TextComposition});
	}
#endif

	PlatformCapabilitySnapshot Context::compiled_capabilities() noexcept {
		CapabilityRegistry registry;
#ifdef LADYBYTE_WEB
		describe_web(registry, Dom | Pointer | Fullscreen | PointerLock |
								   Composition | Visibility | PixelRatio);
#else
		describe_native(registry);
#endif
#ifdef LADYBYTE_X11
		registry.add(
			{C::WindowMaximization, C::WindowFullscreen, C::AlwaysOnTop},
			S::Partial);
		detail::describe_x11(registry, true,
#ifdef LADYBYTE_XINPUT2
							 true
#else
							 false
#endif
		);
#endif
#ifdef LADYBYTE_WAYLAND
		detail::describe_wayland(registry, true, true,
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
		if (wayland)
			wayland->describe_capabilities(registry);
		if (x11)
			x11->describe_capabilities(registry);
		capabilitySnapshot = registry.snapshot;
	}
} // namespace ladybyte::platform
