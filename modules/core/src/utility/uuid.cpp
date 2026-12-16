#include <ladybyte/core/utility/uuid.h>

#include <random>
#include <stdexcept>

namespace ladybyte::core {
	namespace {
		int hexDigit(char digit) noexcept {
			if (digit >= '0' && digit <= '9') {
				return digit - '0';
			}
			if (digit >= 'a' && digit <= 'f') {
				return digit - 'a' + 10;
			}
			if (digit >= 'A' && digit <= 'F') {
				return digit - 'A' + 10;
			}
			return -1;
		}

		constexpr bool separator(Size offset) noexcept {
			return offset == 8 || offset == 13 || offset == 18 || offset == 23;
		}
	}  // namespace

	Uuid Uuid::nil() noexcept {
		return {};
	}

	Result<Uuid> Uuid::generate() {
		Uuid id;
		try {
			std::random_device random;
			std::uniform_int_distribution<unsigned> byte(0, 255);
			for (auto& value : id.value) {
				value = static_cast<Byte>(byte(random));
			}
		} catch (const std::bad_alloc&) {
			return std::unexpected(Error::NoMemory);
		} catch (const std::runtime_error&) {
			return std::unexpected(Error::Unavailable);
		}

		id.value[6] = (id.value[6] & Byte{0x0f}) | Byte{0x40};
		id.value[8] = (id.value[8] & Byte{0x3f}) | Byte{0x80};
		return id;
	}

	Result<Uuid> Uuid::parse(std::string_view text) {
		if (text.size() != 36) {
			return std::unexpected(Error::InvalidArgument);
		}

		Uuid id;
		Size index = 0;
		for (Size offset = 0; offset < text.size();) {
			if (separator(offset)) {
				if (text[offset++] != '-') {
					return std::unexpected(Error::InvalidArgument);
				}
				continue;
			}
			const int high = hexDigit(text[offset++]);
			const int low = hexDigit(text[offset++]);
			if (high < 0 || low < 0) {
				return std::unexpected(Error::InvalidArgument);
			}
			id.value[index++] = static_cast<Byte>((high << 4) | low);
		}
		return id;
	}

	std::string Uuid::toString() const {
		constexpr char digits[] = "0123456789abcdef";
		std::string text(36, '-');
		Size offset = 0;
		for (auto byte : value) {
			if (separator(offset)) {
				++offset;
			}
			const auto octet = std::to_integer<unsigned>(byte);
			text[offset++] = digits[octet >> 4];
			text[offset++] = digits[octet & 0x0f];
		}
		return text;
	}

	std::array<Byte, 16> Uuid::bytes() const noexcept {
		return value;
	}

	bool Uuid::isNil() const noexcept {
		return *this == nil();
	}
}  // namespace ladybyte::core
