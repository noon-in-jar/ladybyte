#pragma once
#include <ladybyte/core/events/dispatcher.h>
#include <ladybyte/platform/events.h>

namespace ladybyte::app {
	/// @brief Dispatch order from the earliest filter through game listeners.
	enum class Stage {
		/// @brief Early policy and input filtering.
		Filter,
		/// @brief User interface listeners.
		Ui,
		/// @brief Application listeners and the default stage.
		Application,
		/// @brief Game logic listeners.
		Game,
		/// @brief Compatibility spelling of Filter.
		filter = Filter,
		/// @brief Compatibility spelling of Ui.
		ui = Ui,
		/// @brief Compatibility spelling of Application.
		application = Application,
		/// @brief Compatibility spelling of Game.
		game = Game,
	};

	/// @brief core::events::Subscription stage and optional routing constraints. All specified constraints must match.
	struct Filter {
		/// @brief Stage at which the callback runs.
		Stage stage = Stage::Application;
		/// @brief Required payload category, or any category when empty.
		std::optional<platform::Category> category;
		/// @brief Required window identity, or any window when empty.
		std::optional<platform::WindowId> window;
		/// @brief Required device identity, or any device when empty.
		std::optional<platform::DeviceId> device;
	};

	/// @brief Apply native stage, filtering and cancellation rules on dispatch.
	class Dispatcher {
		core::events::Dispatcher<platform::Event> dispatcher;

	public:
		/// @brief Register a listener on the dispatch owner thread.
		/// @tparam T The whole platform::Event or a Payload alternative.
		/// @tparam F Callable accepted by the Core dispatcher.
		/// @param callback Callback stored by the dispatcher. Arguments are borrowed during dispatch.
		/// @param filter Stage and matching constraints.
		/// @return core::events::Subscription whose lifetime controls registration.
		template <typename T = platform::Event, typename F>
		[[nodiscard]] core::events::Subscription subscribe(F&& callback, Filter filter = {}) {
			return dispatcher.subscribe<T>(
			    std::forward<F>(callback),
			    {static_cast<int>(filter.stage), [filter](const platform::Event& event) {
				     const auto& metadata = event.metadata;
				     return (!filter.window || *filter.window == metadata.window) &&
					        (!filter.device || *filter.device == metadata.device) &&
					        (!filter.category || *filter.category == category(event));
			     }});
		}

		/// @brief Register a callback that sees each matching event.
		/// @param callback Callable receiving the borrowed event and mutable dispatch context.
		/// @param filter Stage and matching constraints.
		/// @return core::events::Subscription, or an empty handle when the callable is empty.
		[[nodiscard]] core::events::Subscription subscribeAll(
		    std::function<void(const platform::Event&, core::events::DispatchContext&)> callback,
		    Filter filter = {}) {
			if (!callback) {
				return {};
			}
			return subscribe(std::move(callback), filter);
		}

		/// @brief Route an event synchronously on the dispatch owner thread.
		/// @param event platform::Event borrowed for the duration of dispatch.
		/// @param allowClose Whether a window close request may be prevented.
		/// @return Final context, or an empty result if dispatch was rejected.
		std::optional<core::events::DispatchContext> dispatch(const platform::Event& event,
		                                                      bool allowClose = false) {
			return dispatcher.tryDispatch(event,
			                              allowClose && event.is<platform::WindowCloseRequested>());
		}

		/// @brief Disconnect all current listeners while leaving registration available.
		void clear() {
			dispatcher.clear();
		}

		/// @brief Stop dispatch and disconnect listeners permanently.
		void shutdown() {
			dispatcher.shutdown();
		}
	};
}  // namespace ladybyte::app
