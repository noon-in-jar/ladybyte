/// @file
/// @brief Private bridge between the text backend and the CPU painter.
#pragma once
#include <ladybyte/core/types.h>
#include <cairo.h>
#include <ladybyte/text.h>
namespace ladybyte::text::detail {
	/// Draw a shaped layout without transferring ownership of the context.
	struct CairoText {
		static void draw(cairo_t *, const TextLayout &, core::f64 x, core::f64 y);
	};
} // namespace ladybyte::text::detail
