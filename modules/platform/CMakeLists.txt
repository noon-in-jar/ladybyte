ladybyte_module(
	platform
	src/common/context.cpp
	src/common/identity.cpp
	src/common/capabilities.cpp
	src/common/window.cpp
	src/common/events.cpp
	src/common/event_loop.cpp
	src/common/display.cpp
)
target_link_libraries(ladybyte-platform
	PUBLIC
		ladybyte::core
		ladybyte::graphics
)
target_include_directories(ladybyte-platform PRIVATE src/private)
target_compile_definitions(ladybyte-platform PUBLIC LADYBYTE_HAS_PLATFORM=1)
if(EMSCRIPTEN OR ANDROID OR CMAKE_SYSTEM_NAME STREQUAL "iOS")
	target_compile_definitions(ladybyte-platform PRIVATE LADYBYTE_HOSTED)
endif()
if(NOT LADYBYTE_WINDOWING)
	target_compile_definitions(ladybyte-platform PRIVATE LADYBYTE_HEADLESS_ONLY)
	return()
endif()
target_compile_definitions(ladybyte-platform PUBLIC LADYBYTE_HAS_WINDOWING=1)

if(EMSCRIPTEN)
	target_compile_definitions(ladybyte-platform PRIVATE LADYBYTE_WEB)
	target_sources(ladybyte-platform PRIVATE src/web/window.cpp)
elseif(ANDROID)
	target_compile_definitions(ladybyte-platform PRIVATE LADYBYTE_ANDROID)
	target_sources(ladybyte-platform PRIVATE src/android/window.cpp)
	target_link_libraries(ladybyte-platform PRIVATE android)
elseif(WIN32)
	target_compile_definitions(ladybyte-platform PRIVATE LADYBYTE_WINDOWS)
	target_sources(ladybyte-platform PRIVATE src/windows/window.cpp)
	target_link_libraries(ladybyte-platform PRIVATE user32 imm32 gdi32)
elseif(APPLE)
	enable_language(OBJCXX)
	target_link_libraries(ladybyte-platform
		PRIVATE
			"-framework CoreGraphics"
			"-framework QuartzCore"
	)
	set_property(TARGET ladybyte-platform PROPERTY OBJCXX_STANDARD 23)
	target_compile_options(ladybyte-platform
		PRIVATE "$<$<COMPILE_LANGUAGE:OBJCXX>:-fobjc-arc>"
	)
	if(CMAKE_SYSTEM_NAME STREQUAL "iOS")
		target_compile_definitions(ladybyte-platform PRIVATE LADYBYTE_IOS)
		target_sources(ladybyte-platform PRIVATE src/ios/window.mm)
		target_link_libraries(ladybyte-platform
			PRIVATE
				"-framework QuartzCore"
				"-framework UIKit"
				"-framework Foundation"
		)
	else()
		target_compile_definitions(ladybyte-platform PRIVATE LADYBYTE_MACOS)
		target_sources(ladybyte-platform
			PRIVATE
				src/macos/window.mm
				src/macos/display.mm
		)
		target_link_libraries(ladybyte-platform
			PRIVATE
				"-framework AppKit"
				"-framework Foundation"
		)
	endif()
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
	target_sources(ladybyte-platform PRIVATE src/linux/wait.cpp)
	option(LADYBYTE_WAYLAND "Build Wayland window support when available" ON)
	option(LADYBYTE_X11 "Build X11 window support when available" ON)
	set(found_backend FALSE)
	if(LADYBYTE_WAYLAND)
		find_package(PkgConfig QUIET)
		if(PkgConfig_FOUND)
			pkg_check_modules(WAYLAND QUIET IMPORTED_TARGET wayland-client xkbcommon)
			pkg_get_variable(protocols wayland-protocols pkgdatadir)
		endif()
		find_program(scanner wayland-scanner)
		set(shell_xml "${protocols}/stable/xdg-shell/xdg-shell.xml")
		if(TARGET PkgConfig::WAYLAND AND scanner AND EXISTS "${shell_xml}")
			enable_language(C)
			set(header "${CMAKE_CURRENT_BINARY_DIR}/xdg-shell-client-protocol.h")
			set(source "${CMAKE_CURRENT_BINARY_DIR}/xdg-shell-protocol.c")
			add_custom_command(
				OUTPUT
					"${header}"
					"${source}"
				COMMAND "${scanner}" client-header "${shell_xml}" "${header}"
				COMMAND "${scanner}" private-code "${shell_xml}" "${source}"
				DEPENDS "${shell_xml}"
				VERBATIM
			)
			target_sources(ladybyte-platform
				PRIVATE
					src/linux/wayland/window.cpp
					"${header}"
					"${source}"
			)
			target_include_directories(ladybyte-platform
				PRIVATE "${CMAKE_CURRENT_BINARY_DIR}"
			)
			target_link_libraries(ladybyte-platform PRIVATE PkgConfig::WAYLAND)
			target_compile_definitions(ladybyte-platform PRIVATE LADYBYTE_WAYLAND)
			set(text_xml "${protocols}/unstable/text-input/text-input-unstable-v3.xml")
			if(EXISTS "${text_xml}")
				set(text_header "${CMAKE_CURRENT_BINARY_DIR}/text-input-v3.h")
				set(text_source "${CMAKE_CURRENT_BINARY_DIR}/text-input-v3.c")
				add_custom_command(
					OUTPUT
						"${text_header}"
						"${text_source}"
					COMMAND "${scanner}" client-header "${text_xml}" "${text_header}"
					COMMAND "${scanner}" private-code "${text_xml}" "${text_source}"
					DEPENDS "${text_xml}"
					VERBATIM
				)
				target_sources(ladybyte-platform PRIVATE "${text_header}" "${text_source}")
				target_compile_definitions(ladybyte-platform PRIVATE LADYBYTE_TEXT_INPUT_V3)
			endif()
			set(found_backend TRUE)
			message(STATUS "LadyByte window backend: Wayland")
		endif()
	endif()
	if(LADYBYTE_X11)
		find_package(X11 QUIET)
		if(TARGET X11::X11)
			target_sources(ladybyte-platform PRIVATE src/linux/x11/window.cpp)
			target_link_libraries(ladybyte-platform PRIVATE X11::X11)
			target_compile_definitions(ladybyte-platform PRIVATE LADYBYTE_X11)
			if(TARGET X11::Xrandr)
				target_link_libraries(ladybyte-platform PRIVATE X11::Xrandr)
				target_compile_definitions(ladybyte-platform PRIVATE LADYBYTE_XRANDR)
			endif()
			if(TARGET X11::Xi)
				target_link_libraries(ladybyte-platform PRIVATE X11::Xi)
				target_compile_definitions(ladybyte-platform PRIVATE LADYBYTE_XINPUT2)
			endif()
			set(found_backend TRUE)
			message(STATUS "LadyByte window backend: X11")
		endif()
	endif()
	if(NOT found_backend)
		message(FATAL_ERROR
			"Install libx11-dev or libwayland-dev + libxkbcommon-dev + wayland-protocols + pkg-config, or disable LADYBYTE_WINDOWING"
		)
	endif()
else()
	message(FATAL_ERROR
		"Unsupported window platform. Configure with -DLADYBYTE_WINDOWING=OFF for Core and UI."
	)
endif()
