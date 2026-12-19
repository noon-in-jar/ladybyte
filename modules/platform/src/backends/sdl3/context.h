#pragma once

#include <ladybyte/platform/context.h>

#include <memory>

namespace ladybyte::platform::sdl3 {
  class Context final : public platform::Context {
    public:
      [[nodiscard]]
      static core::Result<std::unique_ptr<Context>, Error> create();

      ~Context() override;

      Context(const Context&) = delete;
      Context& operator=(const Context&) = delete;

      Context(Context&&) = delete;
      Context& operator=(Context&&) = delete;

    private:
      Context() = default;

      bool initialized_ = false;
  };
}  // namespace ladybyte::platform::sdl3
