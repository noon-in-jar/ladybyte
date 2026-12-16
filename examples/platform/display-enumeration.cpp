#include <ladybyte/platform.h>

#include <iostream>

int main() {
	ladybyte::platform::Context context;
	const auto snapshot = context.enumerateDisplays();
	switch (snapshot.status) {
		case ladybyte::platform::DisplayEnumerationStatus::Succeeded:
			break;
		case ladybyte::platform::DisplayEnumerationStatus::Unsupported:
			std::cout << "Display enumeration is unsupported\n";
			return 0;
		case ladybyte::platform::DisplayEnumerationStatus::Failed:
			std::cerr << "Display enumeration failed; retry later\n";
			return 1;
		case ladybyte::platform::DisplayEnumerationStatus::WrongThread:
		case ladybyte::platform::DisplayEnumerationStatus::NotInitialized:
			std::cerr << "Display enumeration requires an initialized Context "
			             "on its platform thread\n";
			return 1;
	}
	for (const auto display : snapshot.displays) {
		std::cout << "Display " << display.value << '\n';
	}
}
