/// @file
/// @brief Private bridge between the text backend and the CPU painter.
#pragma once
#include <cairo.h>
#include <ladybyte/text.h>
namespace ladybyte::text::detail {
	/// Draw a shaped layout without transferring ownership of the context.
	struct CairoText {
		static void draw(cairo_t *, const TextLayout &, double x, double y);
	};
} // namespace ladybyte::text::detail
