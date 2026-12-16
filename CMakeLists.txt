cmake_minimum_required(VERSION 3.24)
project(ladybyte LANGUAGES CXX)

# We can remove this and ask developers to use -DCMAKE_EXPORT_COMPILE_COMMANDS=ON when building.
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(cmake/modules/Version.cmake)
message(STATUS "LadyByte ${LADYBYTE_VERSION}")
add_custom_target(ladybyte-version ALL
	COMMAND "${CMAKE_COMMAND}" -P
		"${CMAKE_CURRENT_SOURCE_DIR}/cmake/modules/Version.cmake"
	BYPRODUCTS
		"${CMAKE_CURRENT_BINARY_DIR}/version.txt"
		"${CMAKE_CURRENT_BINARY_DIR}/generated/ladybyte_version.h"
	VERBATIM
)

add_library(ladybyte INTERFACE)
add_library(ladybyte::ladybyte ALIAS ladybyte)
option(LADYBYTE_WINDOWING "Build the native window module" ON)
target_include_directories(ladybyte
	INTERFACE "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/modules/include>"
)

include(cmake/modules/LadyByteModule.cmake)
add_subdirectory(modules/core)
option(LADYBYTE_CORE_ONLY "Build Core without other Ladybyte modules" OFF)
if(NOT LADYBYTE_CORE_ONLY)
	add_subdirectory(modules/graphics)
endif()
option(LADYBYTE_APP "Build application orchestration" ON)
option(LADYBYTE_UI "Build CPU application UI" OFF)
option(LADYBYTE_CANVAS "Build standalone CPU raster drawing" OFF)
option(LADYBYTE_IMAGE "Build the CPU image module" ON)
if(NOT LADYBYTE_CORE_ONLY
	AND (LADYBYTE_IMAGE OR LADYBYTE_CANVAS OR LADYBYTE_UI)
)
	add_subdirectory(modules/image)
endif()
option(LADYBYTE_MATH "Build the standalone mathematics module" ON)
if(NOT LADYBYTE_CORE_ONLY AND LADYBYTE_MATH)
	add_subdirectory(modules/math)
endif()
if(NOT LADYBYTE_CORE_ONLY)
	add_subdirectory(modules/platform)
	if(LADYBYTE_APP OR LADYBYTE_UI)
		add_subdirectory(modules/app)
	endif()
endif()
option(LADYBYTE_TEXT "Build standalone typography" OFF)
if(NOT LADYBYTE_CORE_ONLY AND (LADYBYTE_TEXT OR LADYBYTE_CANVAS OR LADYBYTE_UI))
	add_subdirectory(modules/text)
endif()
if(NOT LADYBYTE_CORE_ONLY AND (LADYBYTE_CANVAS OR LADYBYTE_UI))
	add_subdirectory(modules/canvas)
endif()
if(NOT LADYBYTE_CORE_ONLY AND LADYBYTE_UI)
	add_subdirectory(modules/ui)
endif()

if(PROJECT_IS_TOP_LEVEL)
	include(CTest)
	if(BUILD_TESTING)
		add_subdirectory(tests)
	endif()
endif()

option(LADYBYTE_WINDOW_EXAMPLE
	"Build desktop window example and display check"
	OFF
)
if(LADYBYTE_WINDOW_EXAMPLE AND NOT LADYBYTE_CORE_ONLY)
	if(NOT LADYBYTE_WINDOWING)
		message(FATAL_ERROR "The window example requires LADYBYTE_WINDOWING")
	endif()
	add_subdirectory(examples/hello-window)
	add_executable(ladybyte-display-check tests/window_display.cpp)
	target_link_libraries(ladybyte-display-check PRIVATE ladybyte::platform)
endif()

if(LADYBYTE_WINDOW_EXAMPLE
	AND NOT LADYBYTE_CORE_ONLY
	AND TARGET ladybyte-app
	AND CMAKE_SYSTEM_NAME STREQUAL "Darwin"
)
	enable_language(OBJCXX)
	add_executable(ladybyte-events-check tests/events_display.mm)
	set_property(TARGET ladybyte-events-check PROPERTY OBJCXX_STANDARD 23)
	target_compile_options(ladybyte-events-check PRIVATE -fobjc-arc)
	target_link_libraries(ladybyte-events-check PRIVATE ladybyte::app)
endif()

option(LADYBYTE_PLATFORM_EXAMPLES
	"Build the Platform documentation examples"
	OFF
)
if(LADYBYTE_PLATFORM_EXAMPLES AND NOT LADYBYTE_CORE_ONLY)
	add_subdirectory(examples/platform)
endif()
