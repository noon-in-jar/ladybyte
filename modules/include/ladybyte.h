/**
 * @file ladybyte.h
 * @brief Includes all public LadyByte modules.
 */
#pragma once

#if defined(LADYBYTE_HAS_PLATFORM)
#include <ladybyte/platform.h>
#endif
#if defined(LADYBYTE_HAS_APP)
#include <ladybyte/app.h>
#endif
#include <ladybyte/core.h>
#if defined(LADYBYTE_HAS_GRAPHICS)
#include <ladybyte/graphics.h>
#endif
#ifdef LADYBYTE_HAS_TEXT
#include <ladybyte/text.h>
#endif
#ifdef LADYBYTE_HAS_CANVAS
#include <ladybyte/canvas.h>
#endif
#ifdef LADYBYTE_HAS_UI
#include <ladybyte/ui.h>
#endif
#ifdef LADYBYTE_HAS_MATH
#include <ladybyte/math.h>
#endif
#ifdef LADYBYTE_HAS_IMAGE
#include <ladybyte/image.h>
#endif
