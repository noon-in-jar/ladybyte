#include <chrono>
#include <ladybyte/platform/window.h>
#include <thread>

int main() {
    ladybyte::platform::Context platform;
    ladybyte::platform::Window window{platform};
    if (!window.open({.title = "LadyByte standalone window"}))
        return 1;

    while (window.poll())
        std::this_thread::sleep_for(std::chrono::milliseconds(8));

    window.close();
}
