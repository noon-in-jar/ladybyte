#pragma once
#include <atomic>
#include <memory>
#include <thread>

namespace ladybyte::platform {
	namespace detail {
		class ContextBorrower;
		struct LinuxConnection;
	}

	/// @brief Own the process's platform backend session.
	/// @warning Destroy on the platform main thread after all borrowers, even
	/// when initialization failed or borrowers have already released resources.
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
		friend class detail::ContextBorrower;

		const std::thread::id owner = std::this_thread::get_id();
		bool initialized{};
		std::atomic<unsigned> borrowers{};
		unsigned resources{};
		unsigned rawInputUsers{};
		std::unique_ptr<detail::LinuxConnection> wayland;
		std::unique_ptr<detail::LinuxConnection> x11;
	};

	namespace detail {
		// Keep the context borrowed until all other members have been destroyed.
		class ContextBorrower final {
		  public:
			explicit ContextBorrower(Context &context) noexcept;
			~ContextBorrower() noexcept;
			ContextBorrower(const ContextBorrower &) = delete;
			ContextBorrower &operator=(const ContextBorrower &) = delete;

		  private:
			Context &context;
		};
	}
}
