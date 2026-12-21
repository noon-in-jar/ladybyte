#pragma once
#include <bit>
#include <cstdint>
#include <cstring>
#include <stdexcept>
#include <string_view>

namespace ladybyte::l10n::detail {
  /// Validate the revision-zero, hash-free profile emitted by the portable compiler.
  /// libintl still owns all lookup, metadata interpretation and plural selection.
  inline void validatePortable(std::string_view bytes) {
    auto require = [](bool ok) {
      if (!ok) {
        throw std::invalid_argument("Invalid portable MO (expected revision zero, --no-hash)");
      }
    };
    require(bytes.size() >= 28);
    bool swap = false;
    auto word = [&](size_t offset) {
      uint32_t value;
      std::memcpy(&value, bytes.data() + offset, sizeof(value));
      return swap ? std::byteswap(value) : value;
    };
    swap = word(0) == 0xde120495;
    require(word(0) == 0x950412de && word(4) == 0 && word(20) == 0);
    size_t count = word(8);
    require(count != 0);
    for (size_t table : {word(12), word(16)}) {
      require(table >= 28 && table <= bytes.size() && count <= (bytes.size() - table) / 8);
      for (size_t i = 0; i < count; ++i) {
        size_t size = word(table + i * 8), start = word(table + i * 8 + 4);
        require(start < bytes.size() && size < bytes.size() - start && bytes[start + size] == '\0');
      }
    }
    require(word(word(12)) == 0);
  }
}  // namespace ladybyte::l10n::detail
