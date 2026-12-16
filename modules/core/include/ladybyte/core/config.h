#pragma once

// The Core target supplies the feature values for the linked archive.
#ifndef LADYBYTE_MEMORY_TRACKING
#define LADYBYTE_MEMORY_TRACKING 0
#endif
#ifndef LADYBYTE_MEMORY_GUARDS
#define LADYBYTE_MEMORY_GUARDS 0
#endif
#ifndef LADYBYTE_MEMORY_QUARANTINE
#define LADYBYTE_MEMORY_QUARANTINE 0
#endif
#ifndef LADYBYTE_MEMORY_FILL
#define LADYBYTE_MEMORY_FILL 0
#endif
#ifndef LADYBYTE_MEMORY_STACKTRACE
#define LADYBYTE_MEMORY_STACKTRACE 0
#endif
#ifndef LADYBYTE_MEMORY_PROFILING
#define LADYBYTE_MEMORY_PROFILING 0
#endif
#ifndef LADYBYTE_MEMORY_BUDGETS
#define LADYBYTE_MEMORY_BUDGETS 0
#endif

#ifdef NDEBUG
#define LADYBYTE_DEBUG 0
#else
#define LADYBYTE_DEBUG 1
#endif

#if defined(_WIN32)
#define LADYBYTE_PLATFORM_WINDOWS 1
#else
#define LADYBYTE_PLATFORM_WINDOWS 0
#endif

#if defined(__APPLE__)
#include <TargetConditionals.h>
#endif

#if defined(__APPLE__) && TARGET_OS_OSX
#define LADYBYTE_PLATFORM_MACOS 1
#else
#define LADYBYTE_PLATFORM_MACOS 0
#endif

#if defined(__APPLE__) && TARGET_OS_IOS
#define LADYBYTE_PLATFORM_IOS 1
#else
#define LADYBYTE_PLATFORM_IOS 0
#endif

#if defined(__ANDROID__)
#define LADYBYTE_PLATFORM_ANDROID 1
#else
#define LADYBYTE_PLATFORM_ANDROID 0
#endif

#if defined(__EMSCRIPTEN__) || defined(__wasm__)
#define LADYBYTE_PLATFORM_WEB 1
#else
#define LADYBYTE_PLATFORM_WEB 0
#endif

#if defined(__linux__) && !LADYBYTE_PLATFORM_ANDROID && !LADYBYTE_PLATFORM_WEB
#define LADYBYTE_PLATFORM_LINUX 1
#else
#define LADYBYTE_PLATFORM_LINUX 0
#endif

#if (defined(__x86_64__) || defined(_M_X64)) && !defined(_M_ARM64EC)
#define LADYBYTE_ARCH_X64 1
#else
#define LADYBYTE_ARCH_X64 0
#endif

#if defined(__aarch64__) || defined(_M_ARM64) || defined(_M_ARM64EC)
#define LADYBYTE_ARCH_ARM64 1
#else
#define LADYBYTE_ARCH_ARM64 0
#endif

#if defined(__wasm32__)
#define LADYBYTE_ARCH_WASM32 1
#else
#define LADYBYTE_ARCH_WASM32 0
#endif

#define LADYBYTE_ENABLE_ASSERTIONS      LADYBYTE_DEBUG
#define LADYBYTE_ENABLE_MEMORY_TRACKING LADYBYTE_MEMORY_TRACKING

#ifndef LADYBYTE_ENABLE_PROFILING
#define LADYBYTE_ENABLE_PROFILING 1
#endif
