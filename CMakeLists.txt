cmake_minimum_required(VERSION 3.21)
project(auto_scale_factor LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Slint QUIET)
if (NOT Slint_FOUND)
    message(STATUS "Slint could not be located in the CMake module search path. Downloading it from Git and building it locally")
    include(FetchContent)
    set(SLINT_FEATURE_INTERPRETER ON)
    FetchContent_Declare(
        Slint
        GIT_REPOSITORY https://github.com/slint-ui/slint.git
        GIT_TAG release/1
        SOURCE_SUBDIR api/cpp
    )
    FetchContent_MakeAvailable(Slint)
endif()

find_package(PkgConfig REQUIRED)
pkg_check_modules(WAYLAND_CLIENT REQUIRED IMPORTED_TARGET wayland-client)

add_executable(auto-scale-factor src/main.cpp src/wayland_output.cpp src/edid.cpp)
target_link_libraries(auto-scale-factor PRIVATE Slint::Slint PkgConfig::WAYLAND_CLIENT)

install(TARGETS auto-scale-factor)
