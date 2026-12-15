#include <detail/identity_allocator.h>
#include <ladybyte/core/assert.h>

namespace ladybyte::platform::detail {
	template<typename Id>
	Id allocateIdentity() noexcept {
		static constinit IdentityCounter counter;
		const auto						 value = counter.tryAllocate();
		if (!value)
			core::diagnostics::panic("Platform resource identities exhausted");
		return Id{value};
	}

	template WindowId  allocateIdentity<WindowId>() noexcept;
	template DisplayId allocateIdentity<DisplayId>() noexcept;
	template SurfaceId allocateIdentity<SurfaceId>() noexcept;
	template TouchId   allocateIdentity<TouchId>() noexcept;
} // namespace ladybyte::platform::detail
