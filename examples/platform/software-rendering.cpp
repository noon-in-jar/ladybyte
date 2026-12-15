#include <cstdint>
#include <ladybyte/app/application.h>
#include <span>
#include <vector>

int main() {
    using namespace ladybyte::app;
    ladybyte::platform::Context platform;
    Application app{platform};
    if (!app.start())
        return 1;
    const auto id = app.open({.width = 64, .height = 48, .backend = WindowBackend::Headless});
    if (!id)
        return 2;

    std::vector<std::uint32_t> pixels;
    bool accepted = false;
    const bool stopped = app.run(Execution::continuous, [&](float) {
        if (const auto *state = app.window(id); state && state->is_surface_available() &&
                state->pixelWidth > 0 && state->pixelHeight > 0) {
            const int width = state->pixelWidth;
            const int height = state->pixelHeight;
            pixels.resize(static_cast<std::size_t>(width) * height);
            for (int y = 0; y < height; ++y)
                for (int x = 0; x < width; ++x)
                    pixels[static_cast<std::size_t>(y) * width + x] =
                        ((x / 8 + y / 8) % 2) ? 0xffaa44ffu : 0xff113344u;
            const auto outcome = app.present(
                id, {width, height, width * 4, std::as_bytes(std::span(pixels))});
            accepted = outcome == Presentation::presented &&
                       app.framebuffer(id).width == width;
        }

        if (app.publisher()->publish({ApplicationQuitRequested{}}) !=
                Publication::Published)
            app.shutdown();
    });
    return stopped && accepted ? 0 : 3;
}
