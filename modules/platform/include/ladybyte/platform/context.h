#pragma once
#include <thread>

namespace ladybyte::platform {
	/// @brief Own the process's platform backend session.
	/// @warning Destroy on the platform main thread after all borrowers.
	class Context final {
	  public:
		/// @brief Initialize the backend. Check is_initialized() before use.
		Context() noexcept;
		/// @brief Release the backend session and allow another context to start.
		~Context() noexcept;

		/// @brief A platform session has one owner.
		Context(const Context &) = delete;
		/// @brief Platform ownership cannot be copied.
		Context &operator=(const Context &) = delete;
		/// @brief Borrowers rely on the context address.
		Context(Context &&) = delete;
		/// @brief Platform ownership cannot be transferred.
		Context &operator=(Context &&) = delete;

		/// @return False if startup failed or another context is active.
		[[nodiscard]] bool is_initialized() const noexcept { return initialized; }

		/// @return Whether the caller is on the platform thread. On backends
		/// without a prescribed main thread, this is the construction thread.
		[[nodiscard]] bool is_main_thread() const noexcept;

	  private:
		friend class Window;
		friend class EventWaiter;
		friend struct FrameDriver;

		const std::thread::id owner = std::this_thread::get_id();
		bool initialized{};
		unsigned resources{};
		unsigned rawInputUsers{};
	};
}
