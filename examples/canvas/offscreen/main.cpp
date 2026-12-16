#include <ladybyte/canvas.h>

#include <iostream>

int main(int argc, char** argv) {
	using namespace ladybyte::canvas;

	const auto output = argc > 1 ? argv[1] : "canvas.png";
	Surface surface(320, 200);
	Painter painter(surface);
	if (!painter.valid()) {
		return 1;
	}

	painter.clear({.06, .09, .16});
	painter.fill(Path{}.ellipse({80, 20, 160, 160}),
	             Brush({.20, .80, .75}, {{80, 20}, {240, 180}, {.35, .28, .90}}));
	painter.stroke(Path{}.move({120, 100}).line({148, 128}).line({198, 72}), {Color{1, 1, 1}, 8});
	if (!painter.valid()) {
		return 1;
	}
	if (const auto saved = surface.save(output); !saved) {
		std::cerr << ladybyte::image::to_string(saved.error()) << '\n';
		return 1;
	}
	return 0;
}
