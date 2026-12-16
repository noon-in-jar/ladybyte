#pragma once
#include <string_view>

namespace ladybyte::platform::detail {
	/// @brief Map scan codes to USB HID keyboard page usages for common desktop
	/// positions. Preserve unknown positions in a disjoint range so they cannot
	/// alias a mapped key.
	inline unsigned scanPosition(unsigned code) {
		constexpr std::string_view rows[] = {"qwertyuiop", "asdfghjkl", "zxcvbnm"};
		constexpr unsigned start[] = {16, 30, 44};
		for (unsigned i = 0; i < 3; i++) {
			auto offset = code - start[i];
			if (offset < rows[i].size()) {
				return 4 + rows[i][offset] - 'a';
			}
		}
		if (code >= 2 && code <= 11) {
			return 28 + code;
		}
		if (code >= 59 && code <= 68) {
			return code - 1;
		}
		switch (code) {
			case 1:
				return 41;
			case 14:
				return 42;
			case 15:
				return 43;
			case 28:
				return 40;
			case 29:
				return 224;
			case 42:
				return 225;
			case 54:
				return 229;
			case 56:
				return 226;
			case 57:
				return 44;
			case 103:
			case 328:
				return 82;
			case 105:
			case 331:
				return 80;
			case 106:
			case 333:
				return 79;
			case 108:
			case 336:
				return 81;
			default:
				return 0x10000 + code;
		}
	}
}  // namespace ladybyte::platform::detail
