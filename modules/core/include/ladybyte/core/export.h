#pragma once

// Symbol visibility and library linkage.

#if defined(LADYBYTE_CORE_STATIC)

#define LADYBYTE_CORE_API
#define LADYBYTE_CORE_LOCAL

#elif defined(_WIN32) || defined(__CYGWIN__)

#if defined(LADYBYTE_CORE_BUILDING)
#define LADYBYTE_CORE_API __declspec(dllexport)
#else
#define LADYBYTE_CORE_API __declspec(dllimport)
#endif

#define LADYBYTE_CORE_LOCAL

#elif defined(__GNUC__) || defined(__clang__)

#define LADYBYTE_CORE_API __attribute__((visibility("default")))

#define LADYBYTE_CORE_LOCAL __attribute__((visibility("hidden")))

#else

#define LADYBYTE_CORE_API
#define LADYBYTE_CORE_LOCAL

#endif
