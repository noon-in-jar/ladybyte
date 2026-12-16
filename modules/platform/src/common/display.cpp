#include <ladybyte/platform/display.h>

#include <detail/display.h>

namespace ladybyte::platform {

Display::Display(DisplayId id, std::string name)
    : state_{std::make_shared<detail::DisplayState>(detail::DisplayState{
          .id = id,
          .name = std::move(name),
          .connected = true,
      })} {}

Display::Display(std::shared_ptr<detail::DisplayState> state) noexcept
    : state_{std::move(state)} {}

DisplayId Display::id() const noexcept {
  return state_ ? state_->id : DisplayId{};
}

std::string Display::name() const {
  return state_ ? state_->name : std::string{};
}

bool Display::hasName() const noexcept {
  return state_ && !state_->name.empty();
}

bool Display::isConnected() const noexcept {
  return state_ && state_->connected;
}

Display::operator bool() const noexcept { return isConnected(); }

bool Display::operator==(const Display &other) const noexcept {
  return id() == other.id();
}

} // namespace ladybyte::platform
