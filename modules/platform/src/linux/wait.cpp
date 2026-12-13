#include <ladybyte/core/time/clock.h>
#include <cerrno>
#include <climits>
#include <ladybyte/app/detail/surface.h>
#include <poll.h>
#include <sys/eventfd.h>
#include <unistd.h>
namespace ladybyte::app::detail {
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
			std::vector<pollfd> fds(surfaces.size() + 1);
			fds.back() = {fd, POLLIN, 0};
			bool valid = true;
			for (size_t i = 0; i < surfaces.size(); ++i) {
				auto &s	   = *surfaces[i];
				short mask = s.prepare();
				timeout =
					std::min(timeout, std::max(Nanoseconds{},
											   s.deadline() - eventTime()));
				if (!mask)
					valid = false;
				fds[i] = {s.descriptor(), mask, 0};
			}
			auto ms =
				std::chrono::ceil<core::time::Milliseconds>(timeout).count();
			int result = valid ? ::poll(fds.data(), fds.size(),
										int(std::min<long long>(ms, INT_MAX)))
							   : 0;
			valid	   = valid && (result >= 0 || errno == EINTR);
			if (fds.back().revents & POLLIN) {
				eventfd_t value;
				eventfd_read(fd, &value);
			}
			for (size_t i = 0; i < surfaces.size(); ++i) {
				if (fds[i].events && !surfaces[i]->finish(fds[i].revents))
					valid = false;
			}
			return valid;
		}
	};
	std::shared_ptr<Waiter> createWaiter() {
		auto w = std::make_shared<DescriptorWaiter>();
		return w->fd >= 0 ? w : nullptr;
	}
} // namespace ladybyte::app::detail
