/// @file
/// @brief Image module symbol visibility.
#pragma once

#if defined(LADYBYTE_IMAGE_STATIC)
#define LADYBYTE_IMAGE_API
#elif defined(_WIN32) || defined(__CYGWIN__)
#if defined(LADYBYTE_IMAGE_BUILDING)
#define LADYBYTE_IMAGE_API __declspec(dllexport)
#else
#define LADYBYTE_IMAGE_API __declspec(dllimport)
#endif
#elif defined(__GNUC__) || defined(__clang__)
#define LADYBYTE_IMAGE_API __attribute__((visibility("default")))
#else
#define LADYBYTE_IMAGE_API
#endif
