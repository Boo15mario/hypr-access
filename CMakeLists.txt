cmake_minimum_required(VERSION 3.19)
project(hypr-access
        VERSION 0.1.0
        DESCRIPTION "Compositor-level accessibility plugins for Hyprland"
        HOMEPAGE_URL "https://github.com/Boo15mario/hypr-access"
        LANGUAGES CXX)

# Hyprland 0.57.x headers use C++23 (std::expected, std::format).
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

find_package(PkgConfig REQUIRED)

# The headers of the exact Hyprland build the plugin will be loaded
# into. The plugin loader verifies a hash composed from these headers
# (Hyprland commit + aquamarine/hyprutils/hyprgraphics/hyprcursor/
# hyprlang versions), so a plugin built against different headers is
# rejected at load time. Target: Hyprland 0.57.2.
pkg_check_modules(HYPRLAND REQUIRED IMPORTED_TARGET hyprland)

# Optional: speech-dispatcher client library. When found, the
# announcer can use a persistent libspeechd connection; without it,
# the spd-say backend is the only speech path. Either way the plugin
# builds and works.
pkg_check_modules(SPEECHD IMPORTED_TARGET speech-dispatcher)

add_library(hypr-access-announcer SHARED
    announcer/main.cpp
    announcer/speech.cpp
)
target_link_libraries(hypr-access-announcer PRIVATE PkgConfig::HYPRLAND)
set_target_properties(hypr-access-announcer PROPERTIES
    PREFIX ""
    OUTPUT_NAME "hypr-access-announcer"
)

if(SPEECHD_FOUND)
    target_compile_definitions(hypr-access-announcer PRIVATE HYPR_ACCESS_HAVE_LIBSPEECHD=1)
    target_link_libraries(hypr-access-announcer PRIVATE PkgConfig::SPEECHD)
    message(STATUS "hypr-access: libspeechd found, libspeechd backend enabled")
else()
    message(STATUS "hypr-access: libspeechd not found, spd-say backend only")
endif()

# Install under the build's libdir (lib64 on Fedora/openSUSE, lib on
# Nix and most other builds) so distro packaging lands the plugin in
# the same tree as the compositor it plugs into.
include(GNUInstallDirs)
install(TARGETS hypr-access-announcer
        LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}/hypr-access)

# Verification tools (tests/): the loader harness and the header-hash
# probe build with the plugin and run under ctest. They are never
# installed; the plugin .so remains the only payload.
include(CTest)
if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
