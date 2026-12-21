#include <ladybyte/platform/clipboard.h>

#include <SDL3/SDL_clipboard.h>
#include <SDL3/SDL_init.h>

#include <memory>
#include <utility>

namespace ladybyte::platform::clipboard {
  namespace {
    auto failure(const char* message) {
      return std::unexpected(Error{ErrorCode::ClipboardOperationFailed, message});
    }

    bool validType(const std::string& type) {
      const auto slash = type.find('/');
      return slash != std::string::npos && slash > 0 && slash + 1 < type.size()
          && type.find('\0') == std::string::npos;
    }

    struct Offer {
        std::string type;
        Bytes bytes;
    };

    // SDL has one process-wide offer. Keep the bytes alive even if a driver
    // reports a failure after SDL has registered the callbacks.
    std::unique_ptr<Offer> active;

    const void* SDLCALL provide(void* userdata, const char* type, size_t* size) {
      if (!active || active.get() != userdata || !type || !size || active->type != type) {
        return nullptr;
      }
      *size = active->bytes.size();
      return active->bytes.data();
    }

    void SDLCALL cleanup(void* userdata) {
      if (active.get() == userdata) {
        active.reset();
      }
    }
  }  // namespace

  core::Result<void, Error> writeText(const std::string& text) {
    if (text.find('\0') != std::string::npos) {
      return failure("Clipboard text contains an embedded NUL");
    }
    if (!(text.empty() ? SDL_ClearClipboardData() : SDL_SetClipboardText(text.c_str()))) {
      return failure(SDL_GetError());
    }
    return {};
  }

  core::Result<std::string, Error> readText() {
    if (!SDL_HasClipboardText()) {
      return failure("No clipboard text available");
    }
    std::unique_ptr<char, decltype(&SDL_free)> text(SDL_GetClipboardText(), SDL_free);
    if (!text || !*text) {
      return failure("Could not read clipboard text");
    }
    return std::string(text.get());
  }

  core::Result<void, Error> writeData(std::string mimeType, Bytes data) {
    if (!validType(mimeType) || data.empty()) {
      return failure("Expected a MIME type and nonempty clipboard data");
    }
    if (!SDL_WasInit(SDL_INIT_VIDEO)) {
      return failure("Clipboard requires initialized video");
    }
    // Keep the previous offer alive while SDL replaces it. Its cleanup
    // callback must not release the incoming offer.
    auto offer = std::make_unique<Offer>(std::move(mimeType), std::move(data));
    active.swap(offer);
    const char* type = active->type.c_str();
    if (!SDL_SetClipboardData(provide, cleanup, active.get(), &type, 1)) {
      return failure(SDL_GetError());
    }
    return {};
  }

  core::Result<Bytes, Error> readData(const std::string& mimeType) {
    if (!validType(mimeType)) {
      return failure("Expected a clipboard MIME type");
    }
    size_t size = 0;
    std::unique_ptr<void, decltype(&SDL_free)> data(
      SDL_GetClipboardData(mimeType.c_str(), &size), SDL_free);
    if (!data || !size) {
      return failure("No clipboard data available for this MIME type");
    }
    const auto* bytes = static_cast<const std::uint8_t*>(data.get());
    return Bytes(bytes, bytes + size);
  }
}  // namespace ladybyte::platform::clipboard
