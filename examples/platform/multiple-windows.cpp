#include <iostream>
#include <ladybyte/app/application.h>
#include <string_view>

int main(int argc, char **argv) {
    using namespace ladybyte::app;
    const bool native = argc > 1 && std::string_view(argv[1]) == "--native";
    const auto backend = native ? WindowBackend::Automatic : WindowBackend::Headless;
    ladybyte::platform::Context platform;
    Application app{platform};
    if (!app.start())
        return 1;
    const auto document = app.open({.title = "Document", .backend = backend});
    const auto palette = app.open({.title = "Palette", .backend = backend});
    if (!document || !palette || !app.features(document).closeCancellation)
        return 2;

    bool firstRequest = true;
    auto confirm = app.events().subscribe<WindowCloseRequested>(
        [&](const auto &, DispatchContext &context) {
            if (firstRequest && context.preventDefault()) {
                firstRequest = false;
                std::cout << "Close again to confirm\n";
            }
        },
        {.stage = Stage::Filter, .window = document});
    auto quit = app.events().subscribe<WindowDestroyed>(
        [&](const auto &) {
            if (app.publisher()->publish({ApplicationQuitRequested{}}) !=
                Publication::Published)
                app.shutdown();
        },
        {.window = document});

    if (!native) {
        for (int attempt = 0; attempt < 2; ++attempt) {
            if (app.publisher()->publish({WindowCloseRequested{}, document, 0, true}) !=
                    Publication::Published ||
                !app.frame())
                return 3;
        }
    }

    return app.run(Execution::eventDriven) ? 0 : 4;
}
