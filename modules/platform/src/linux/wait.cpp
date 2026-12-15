#include <algorithm>
#include <cerrno>
#include <climits>
#include <detail/linux/connection.h>
#include <detail/surface.h>
#include <ladybyte/core/time/clock.h>
#include <poll.h>
#include <sys/eventfd.h>
#include <unistd.h>
namespace ladybyte::platform::detail {
	bool LinuxConnection::poll() {
		Nanoseconds timeout{};
		pollfd		fd{descriptor(), prepare(timeout), 0};
		if (!fd.events)
			return false;
		const int  result = ::poll(&fd, 1, 0);
		const bool valid  = result >= 0 || errno == EINTR;
		return finish(fd.revents) && valid && dispatch();
	}

	struct DescriptorWaiter final : Waiter {
		int fd = eventfd(0, EFD_CLOEXEC | EFD_NONBLOCK);
		~DescriptorWaiter() {
			if (fd >= 0)
				::close(fd);
		}
		void wake() noexcept override {
			while (eventfd_write(fd, 1) < 0 && errno == EINTR) {
			}
		}
		bool wait(Nanoseconds timeout, std::span<Surface *> surfaces) override {
			std::vector<LinuxConnection *> connections;
			connections.reserve(surfaces.size());
			for (auto *surface: surfaces) {
				auto *connection = surface->connection();
				if (!connection)
					return false;
				if (std::find(connections.begin(), connections.end(),
							  connection) == connections.end())
					connections.push_back(connection);
			}
			std::vector<pollfd> fds(connections.size() + 1);
			fds.back() = {fd, POLLIN, 0};
			bool valid = true;
			for (size_t i = 0; i < connections.size(); ++i) {
				auto	   &connection = *connections[i];
				const short mask	   = connection.prepare(timeout);
				if (!mask)
					valid = false;
				fds[i] = {connection.descriptor(), mask, 0};
			}
			auto ms =
				std::chrono::ceil<core::time::Milliseconds>(timeout).count();
			int result = valid ? ::poll(fds.data(), fds.size(),
										int(std::min<long long>(ms, INT_MAX)))
							   : 0;
			const bool polled = valid && (result >= 0 || errno == EINTR);
			valid			  = polled;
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
			if (!polled)
				return false;
			for (size_t i = 0; i < connections.size(); ++i)
				if (fds[i].events && !connections[i]->dispatch())
					valid = false;
			return valid;
		}
	};
	std::shared_ptr<Waiter> createWaiter() {
		auto w = std::make_shared<DescriptorWaiter>();
		return w->fd >= 0 ? w : nullptr;
	}
} // namespace ladybyte::platform::detail
