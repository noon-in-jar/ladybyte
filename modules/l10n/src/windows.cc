#include <windows.h>

#include "native.h"

namespace ladybyte::l10n::detail {
  Catalog nativeCatalog(std::string domain, Locale locale, std::filesystem::path root) {
    auto path = std::filesystem::absolute(root / locale.tag() / (domain + ".dll"));
    std::shared_ptr<std::remove_pointer_t<HMODULE>> module(
      LoadLibraryExW(path.c_str(),
        nullptr,
        LOAD_LIBRARY_AS_DATAFILE_EXCLUSIVE | LOAD_LIBRARY_AS_IMAGE_RESOURCE),
      FreeLibrary);
    if (!module) {
      throw std::runtime_error("Cannot open localization module");
    }
    return [module](const Request& r) -> std::optional<std::string> {
      if (!r.plural.empty()) {
        return {};
      }
      const wchar_t* text = nullptr;
      int length =
        LoadStringW(module.get(), 1 + identifier(r) % 65534, reinterpret_cast<LPWSTR>(&text), 0);
      if (!length) {
        return {};
      }
      int size = WideCharToMultiByte(CP_UTF8,
        WC_ERR_INVALID_CHARS,
        text,
        length,
        nullptr,
        0,
        nullptr,
        nullptr);
      std::string value(size, '\0');
      if (!size
        || !WideCharToMultiByte(CP_UTF8,
          WC_ERR_INVALID_CHARS,
          text,
          length,
          value.data(),
          size,
          nullptr,
          nullptr)) {
        throw std::runtime_error("Invalid UTF-16 resource");
      }
      // Verify the full key on misses that alias a 16-bit slot.
      auto prefix = key(r) + ":";
      if (!value.starts_with(prefix)) {
        return {};
      }
      return value.substr(prefix.size());
    };
  }
}  // namespace ladybyte::l10n::detail
