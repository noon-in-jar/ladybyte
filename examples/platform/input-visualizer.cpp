#include <iostream>
#include <ladybyte/app/application.h>

int main() {
    using namespace ladybyte::app;
    ladybyte::platform::Context platform;
    Application app{platform};
    if (!app.start())
        return 1;
    const auto id = app.open({.backend = WindowBackend::Headless});
    if (!id)
        return 2;

    auto composition = app.events().subscribe<TextCompositionUpdated>(
        [](const auto &event) { std::cout << "Preedit: " << event.text << '\n'; },
        {.window = id});
    auto commit = app.events().subscribe<TextInput>(
        [](const auto &event) { std::cout << "Commit: " << event.text << '\n'; },
        {.window = id});

    const Event samples[] = {
        {KeyPressed{44}, id, DeviceId{}, true},
        {KeyReleased{44}, id, DeviceId{}, true},
        {MouseMoved{{20, 10}, {3, 5}}, id, DeviceId{1}, true},
        {MouseScrolled{{0, 2}, ScrollUnit::Lines}, id, DeviceId{1}, true},
        {TouchStarted{ladybyte::platform::TouchId{8}, {13, 9}}, id, DeviceId{2}, true},
        {GamepadConnected{}, id, DeviceId{3}, true},
        {GamepadButtonPressed{1}, id, DeviceId{3}, true},
        {GamepadAxisChanged{Axis::LeftX, 0.5f}, id, DeviceId{3}, true},
        {TextCompositionStarted{}, id, DeviceId{}, true},
        {TextCompositionUpdated{"a"}, id, DeviceId{}, true},
        {TextCompositionEnded{}, id, DeviceId{}, true},
        {TextInput{"a"}, id, DeviceId{}, true},
    };
    for (const auto &sample : samples)
        if (app.publisher()->publish(sample) != Publication::Published)
            return 3;

    if (!app.frame())
        return 4;
    const auto &keys = app.input().state(id).keys;
    std::cout << "Space transitions: " << keys.pressed.contains(44) << '/'
              << keys.released.contains(44) << '\n'
              << "Pointer x: " << app.input().state(id, DeviceId{1}).position.x << '\n'
              << "Contacts: " << app.input().state(id, DeviceId{2}).contacts.size() << '\n'
              << "Controller button down: " << app.input().state(id, DeviceId{3}).gamepad.down.contains(1) << '\n'
              << "Stick x: " << app.input().state(id, DeviceId{3}).axes.at(Axis::LeftX) << '\n';
}
