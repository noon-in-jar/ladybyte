#include <detail/identity_allocator.h>

namespace ladybyte::platform::detail {
	template<typename Id>
	Id allocateIdentity() noexcept {
		static constinit IdentityCounter counter;
		return Id{counter.tryAllocate()};
	}

	template WindowId  allocateIdentity<WindowId>() noexcept;
	template DisplayId allocateIdentity<DisplayId>() noexcept;
	template SurfaceId allocateIdentity<SurfaceId>() noexcept;
	template DeviceId  allocateIdentity<DeviceId>() noexcept;
	template TouchId   allocateIdentity<TouchId>() noexcept;
} // namespace ladybyte::platform::detail
