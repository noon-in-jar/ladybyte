#include <ladybyte/app/application.h>

int main() {
    using namespace ladybyte::app;
    ladybyte::platform::Context platform;
    Application app{platform};
    if (!app.start())
        return 1;
    const auto id = app.open({.backend = WindowBackend::Headless});
    if (!id || !app.frame())
        return 2;

    auto queue = app.publisher();
    if (queue->publish({KeyPressed{44}, id, DeviceId{}, true}) != Publication::Published ||
        queue->publish({WindowUnfocused{}, id, DeviceId{}, true}) != Publication::Published ||
        !app.frame())
        return 3;

    const auto &keys = app.input().state(id).keys;
    if (keys.down.contains(44) || !keys.pressed.contains(44) ||
        !keys.released.contains(44))
        return 4;

    app.shutdown();
    return queue->publish({ApplicationQuitRequested{}}) == Publication::Closed ? 0 : 5;
}
