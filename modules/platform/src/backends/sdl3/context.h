#pragma once

#include <ladybyte/platform/context.h>

#include <map>
#include <memory>

#include "window.h"

namespace ladybyte::platform::sdl3 {
  class Context : public platform::Context {
    public:
      [[nodiscard]]
      static core::Result<std::unique_ptr<Context>, Error> create();

      ~Context() override;

      Context(const Context&) = delete;
      Context& operator=(const Context&) = delete;

      Context(Context&&) = delete;
      Context& operator=(Context&&) = delete;

      core::Result<WindowId, Error> createWindow(const WindowDescriptor& descriptor) override;
      core::Result<void, Error> destroyWindow(WindowId id) override;
      void processWindowCloseRequests() override;
      Window* getWindow(WindowId id) noexcept override;
      const Window* getWindow(WindowId id) const noexcept override;

    private:
      Context() = default;

      void eraseWindow(std::map<WindowId, Window>::iterator window) noexcept;

      bool initialized_ = false;
      std::map<WindowId, Window> windows_;
  };
}  // namespace ladybyte::platform::sdl3
