#include <ladybyte/core/time/clock.h>

#include <algorithm>
#include <array>
#include <cerrno>
#include <climits>

#include <detail/linux/connection.h>
#include <detail/surface.h>
#include <poll.h>
#include <sys/eventfd.h>
#include <unistd.h>

namespace ladybyte::platform::detail {
	bool LinuxConnection::poll() {
		Nanoseconds timeout{};
		pollfd fd{descriptor(), prepare(timeout), 0};
		if (!fd.events) {
			return false;
		}
		const int result = ::poll(&fd, 1, 0);
		const bool valid = result >= 0 || errno == EINTR;
		return finish(fd.revents) && valid && dispatch();
	}

	struct DescriptorWaiter final : Waiter {
		int fd = eventfd(0, EFD_CLOEXEC | EFD_NONBLOCK);

		~DescriptorWaiter() {
			if (fd >= 0) {
				::close(fd);
			}
		}

		void wake() noexcept override {
			while (eventfd_write(fd, 1) < 0 && errno == EINTR) {
			}
		}

		EventLoopResult wait(Nanoseconds timeout,
		                     std::span<LinuxConnection*> connections) override {
			std::array<pollfd, 3> descriptors{};
			auto fds = std::span(descriptors).first(connections.size() + 1);
			fds.back() = {fd, POLLIN, 0};
			bool valid = true;
			for (size_t i = 0; i < connections.size(); ++i) {
				auto& connection = *connections[i];
				const short mask = connection.prepare(timeout);
				if (!mask) {
					valid = false;
				}
				fds[i] = {connection.descriptor(), mask, 0};
			}
			auto ms = std::chrono::ceil<core::time::Milliseconds>(timeout).count();
			int result = valid ? ::poll(fds.data(),
			                            fds.size(),
			                            timeout == Nanoseconds::max()
			                                ? -1
			                                : int(std::min<long long>(ms, INT_MAX)))
			                   : 0;
			const bool interrupted = result < 0 && errno == EINTR;
			const bool polled = valid && (result >= 0 || interrupted);
			valid = polled;
			if (fds.back().revents & POLLIN) {
				eventfd_t value;
				eventfd_read(fd, &value);
			}
			for (size_t i = 0; i < connections.size(); ++i) {
				if (fds[i].events && !connections[i]->finish(fds[i].revents)) {
					fds[i].events = 0;
					valid = false;
				}
			}
			// Complete every prepared read before dispatch can queue more
			// protocol requests or publish events.
			if (!polled) {
				return EventLoopResult::Failed;
			}
			for (size_t i = 0; i < connections.size(); ++i) {
				if (fds[i].events && !connections[i]->dispatch()) {
					valid = false;
				}
			}
			if (!valid) {
				return EventLoopResult::Failed;
			}
			if (interrupted) {
				return EventLoopResult::Interrupted;
			}
			return result == 0 ? EventLoopResult::TimedOut : EventLoopResult::Succeeded;
		}
	};

	std::shared_ptr<Waiter> createWaiter() {
		auto w = std::make_shared<DescriptorWaiter>();
		return w->fd >= 0 ? w : nullptr;
	}
}  // namespace ladybyte::platform::detail
