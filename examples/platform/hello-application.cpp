#include <chrono>
#include <iostream>
#include <ladybyte/app/application.h>

int main() {
    using namespace ladybyte::app;
    ladybyte::platform::Context platform;
    Application app{platform};
    auto started = app.events().subscribe<ApplicationStarted>([](const auto &) {
        std::cout << "Application started\n";
    });

    if (!app.start() || !app.open({.backend = WindowBackend::Headless}))
        return 1;

    if (!app.schedule(std::chrono::milliseconds(10), [&] {
            if (app.publisher()->publish({ApplicationQuitRequested{}}) !=
                Publication::Published)
                app.shutdown();
        }))
        return 2;

    return app.run(Execution::eventDriven) ? 0 : 3;
}
