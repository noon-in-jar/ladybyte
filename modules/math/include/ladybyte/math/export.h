#pragma once

// Symbol visibility and library linkage.

#if defined(LADYBYTE_MATH_STATIC)

#define LADYBYTE_MATH_API
#define LADYBYTE_MATH_LOCAL

#elif defined(_WIN32) || defined(__CYGWIN__)

#if defined(LADYBYTE_MATH_BUILDING)
#define LADYBYTE_MATH_API __declspec(dllexport)
#else
#define LADYBYTE_MATH_API __declspec(dllimport)
#endif

#define LADYBYTE_MATH_LOCAL

#elif defined(__GNUC__) || defined(__clang__)

#define LADYBYTE_MATH_API __attribute__((visibility("default")))

#define LADYBYTE_MATH_LOCAL __attribute__((visibility("hidden")))

#else

#define LADYBYTE_MATH_API
#define LADYBYTE_MATH_LOCAL

#endif
