#pragma once

#include <detail/surface.h>
#include <map>
#include <unordered_map>

namespace ladybyte::platform {
	namespace detail {
		struct EventListener {
			EventFilter	  filter;
			EventCallback callback;
			void		 *userData;
			bool		  active{true};
		};
	} // namespace detail

	struct Context::EventRuntime {
		// Finite queue. Rejection is surfaced by the next collection call.
		static bool priority(const Event &event) noexcept {
			return scope(event) == EventScope::Application ||
				   event.is<KeyReleased>() || event.is<MouseButtonReleased>() ||
				   event.is<GamepadButtonReleased>() ||
				   event.is<GamepadDisconnected>() ||
				   event.is<TouchCancelled>() || event.is<TouchEnded>() ||
				   event.is<WindowCloseRequested>() ||
				   event.is<WindowDestroyed>() ||
				   event.is<SurfaceDestroyed>() ||
				   event.is<DisplayDisconnected>() ||
				   event.is<DeviceDisconnected>() ||
				   event.is<SystemSuspending>() || event.is<SystemResumed>();
		}
		EventQueue						   queue{65536, 4096, priority};
		std::shared_ptr<detail::Waiter>	   waiter;
		std::shared_ptr<void>			   nativeEvents;
		bool							   monitorHotplugObserver{};
		bool							   displayChangePending{};
		std::map<WindowBackend, core::u64> primaryDisplays{
			{WindowBackend::Win32, 0},
			{WindowBackend::Cocoa, 0},
			{WindowBackend::UIKit, 0}};
		DisplayId (*allocateDisplay)() noexcept =
			detail::allocateIdentity<DisplayId>;
		std::map<WindowId, Window *>							windows;
		std::unordered_map<DisplayId, std::unique_ptr<Display>> displays;
		std::map<DisplayId, WindowBackend>						displayBackends;
		std::map<WindowBackend, std::map<core::u64, DisplayId>> nativeDisplays;
		std::optional<WindowBackend>						displayAuthority;
		std::vector<std::shared_ptr<detail::EventListener>> listeners;
		WindowId											lastRegistration{};
		u64													reportedDrops{};
		EventDispatchMode mode{EventDispatchMode::Manual};
		bool			  dispatching{};
		bool			  collecting{};
		bool			  refreshingDisplays{};
		bool			  displaySnapshotInitialized{};
	};
} // namespace ladybyte::platform
