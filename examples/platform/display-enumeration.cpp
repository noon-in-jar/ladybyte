#include <ladybyte/platform.h>
#include <iostream>

int main() {
	ladybyte::platform::Context context;
	const auto snapshot = context.enumerateDisplays();
	if (snapshot.status !=
		ladybyte::platform::DisplayEnumerationStatus::Succeeded) {
		std::cout << "Display enumeration unavailable\n";
		return 0;
	}
	for (const auto display : snapshot.displays)
		std::cout << "Display " << display.value << '\n';
}
