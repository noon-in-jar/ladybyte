#pragma once
#include <ladybyte/core/time/clock.h>

namespace ladybyte::platform::detail {
	// One native event stream, shared by every surface on this connection.
	struct LinuxConnection {
		virtual ~LinuxConnection() = default;
		virtual int descriptor() const = 0;
		// Shorten the wait for buffered events or a backend deadline. Zero
		// readiness means preparation failed and there is no read to finish.
		virtual short prepare(core::time::Nanoseconds &timeout) = 0;
		// Pair with successful preparation even on timeout or interruption.
		virtual bool finish(short readiness) = 0;
		virtual bool dispatch() = 0;

		bool poll();
	};
}
