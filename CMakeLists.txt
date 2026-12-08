cmake_minimum_required(VERSION 3.26)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if (NOT DEFINED CMAKE_BUILD_TYPE AND NOT DEFINED ENV{CMAKE_BUILD_TYPE})
    set(CMAKE_BUILD_TYPE "RelWithDebInfo" CACHE STRING "Build type")
endif ()

project(aim_control VERSION 1.0.0 LANGUAGES CXX)

# The Dusklight version to build against: a release tag (e.g. "v2.0.0") or a commit SHA.
# Pinned to the same release as the mod-template this project was started from.
if (NOT DUSKLIGHT_VERSION)
    set(DUSKLIGHT_VERSION "v2.0.2")
endif ()
# Fetches the Dusklight sources into ./dusklight and provides DUSKLIGHT_DIR.
# Use -DDUSKLIGHT_DIR= to point at an existing Dusklight checkout.
include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/FetchDusklight.cmake")
add_subdirectory("${DUSKLIGHT_DIR}/sdk" dusklight-sdk EXCLUDE_FROM_ALL)

configure_file(mod.json.in "${CMAKE_CURRENT_BINARY_DIR}/mod.json" @ONLY NEWLINE_STYLE LF)

add_mod(aim_control
        FEATURES game
        SOURCES src/mod.cpp src/aim_control.cpp
        MOD_JSON "${CMAKE_CURRENT_BINARY_DIR}/mod.json"
        RES_DIR res            # mod resources, including icon.png and banner.png
        OVERLAY_DIR overlay    # game file overlays; remove if unused
        TEXTURES_DIR textures  # texture replacements; remove if unused
)

# Game-internal headers. The actor headers (d_a_alink.h and friends) are not in the public mod
# ABI, so aim_control.cpp also needs the host's src/ tree (for dusk/config_var.hpp) and extern/.
# dusk/config_var.hpp is optional: without it, camera-relative aim stays off.
target_include_directories(aim_control PRIVATE
        "${DUSKLIGHT_DIR}/src"
        "${DUSKLIGHT_DIR}/extern")

# MSVC reports __cplusplus as 199711L unless this is set. The host headers (dolphin/types.h) then
# define NULL as 0, and the standard library fails to compile (C2440 in <utility>). The game's own
# build sets this flag too.
target_compile_options(aim_control PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/Zc:__cplusplus>)
