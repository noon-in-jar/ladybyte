cmake_minimum_required(VERSION 4.0)
project(@NAME@ LANGUAGES NONE)
if(NOT IOS)
    message(FATAL_ERROR "Use the simulator or device preset with Xcode on macOS")
endif()
find_program(cli ladybyte REQUIRED NO_CMAKE_FIND_ROOT_PATH)
set(options)
string(TOLOWER "${CMAKE_OSX_SYSROOT}" sysroot)
if(sysroot MATCHES "iphoneos")
    list(APPEND options --device)
endif()
add_custom_target(@NAME@ ALL
    COMMAND "${cli}" build --platform ios ${options} --config "$<IF:$<CONFIG:Debug>,Debug,Release>"
    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/../.."
    VERBATIM)
