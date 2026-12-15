#include <chrono>
#include <iostream>
#include <ladybyte/app/application.h>
#include <thread>

int main() {
    using namespace ladybyte::app;
    using namespace std::chrono_literals;
    Application app(true);
    if (!app.start())
        return 1;

    const auto id = app.open({.backend = WindowBackend::Headless});
    if (!id)
        return 2;
    auto monitor = app.events().subscribeAll([](const Event &event, DispatchContext &) {
        std::cout << event.metadata.sequence << " window=" << event.metadata.window
                  << " category=" << static_cast<int>(category(event))
                  << " synthetic=" << event.metadata.synthetic << '\n';
    });

    std::jthread worker([queue = app.publisher(), id] {
        std::this_thread::sleep_for(10ms);
        if (queue->publish({MouseMoved{{12, 8}, {2, 1}}, id, 1, true}) !=
                Publication::Published ||
            queue->publish({ApplicationQuitRequested{}}) != Publication::Published)
            queue->shutdown();
    });
    return app.run(Execution::eventDriven) ? 0 : 3;
}
