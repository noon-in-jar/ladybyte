#pragma once

#include <ladybyte/platform/context.h>
#include <ladybyte/platform/events.h>

#include <SDL3/SDL_events.h>

#include <map>
#include <memory>
#include <vector>

#include "window.h"

namespace ladybyte::platform::sdl3 {
  class Context : public platform::Context {
    public:
      [[nodiscard]]
      static core::Result<std::shared_ptr<Context>, Error> create();

      ~Context() override;

      Context(const Context&) = delete;
      Context& operator=(const Context&) = delete;

      Context(Context&&) = delete;
      Context& operator=(Context&&) = delete;

      core::Result<WindowId, Error> createWindow(const WindowDescriptor& descriptor) override;
      core::Result<void, Error> destroyWindow(WindowId id) override;
      void pollEvents() override;
      void processWindowCloseRequests() override;
      Window* getWindow(WindowId id) noexcept override;
      const Window* getWindow(WindowId id) const noexcept override;

    private:
      Context() = default;

      using Participants = std::vector<std::shared_ptr<Context>>;
      static Participants activeContexts();
      static void translateEvent(const SDL_Event& source, const Participants& active);
      static void routeEvent(const PlatformEvent& event, const Participants& active);
      void deliverEvent(const PlatformEvent& event);
      void closeRequestedWindows();
      void eraseWindow(std::map<WindowId, Window>::iterator window) noexcept;

      bool initialized_ = false;
      std::map<WindowId, Window> windows_;
  };
}  // namespace ladybyte::platform::sdl3
