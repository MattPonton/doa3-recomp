cmake_minimum_required(VERSION 3.20)
if(POLICY CMP0184)
    cmake_policy(SET CMP0184 NEW)
endif()
project(doa3_recomp VERSION 1.0 LANGUAGES C CXX)

if(MSVC AND POLICY CMP0184)
    foreach(language C CXX)
        string(REPLACE "/RTC1" "" debug_flags "${CMAKE_${language}_FLAGS_DEBUG}")
        set(CMAKE_${language}_FLAGS_DEBUG "${debug_flags}" CACHE STRING
            "Flags used by the ${language} compiler during Debug builds" FORCE)
    endforeach()
endif()

# rollback.43: the C runtime is linked into the exe (/MT), so the math
# functions the recompiled code calls for the x87's fsin/fcos/fpatan/...
# are the same code on every PC; with the DLL runtime they come from
# Windows' ucrtbase.dll, which differs between Windows versions. (FMA3 paths
# are already off: _set_FMA3_enable(0) in main.c.)
if(MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

# Link-time code generation (MSVC /GL + /LTCG) for Release: every target,
# OpenAL Soft included, so inlining crosses the static libraries into
# DOA3.exe. Float semantics stay /fp:precise. Off by default: the link's
# code generation over the recompiled code takes a very long time.
option(DOA3_LTCG "Link-time code generation in Release builds" OFF)
if(DOA3_LTCG)
    include(CheckIPOSupported)
    check_ipo_supported(RESULT _ipo_ok OUTPUT _ipo_msg LANGUAGES C CXX)
    if(_ipo_ok)
        set(CMAKE_INTERPROCEDURAL_OPTIMIZATION_RELEASE ON)
    else()
        message(WARNING "DOA3_LTCG: link-time code generation unavailable: ${_ipo_msg}")
    endif()
endif()

# Common definitions
if(WIN32)
    add_compile_definitions(
        WIN32_LEAN_AND_MEAN
        NOMINMAX
    )
else()
    # Match MSVC's /fp:precise + _set_FMA3_enable(0): never fuse multiply-add on Linux
    add_compile_options(-ffp-contract=off)
    # Portable ELF lookup: bundled libdxvk_*.so / libvkd3d*.so sit beside the binary
    set(CMAKE_BUILD_RPATH "$ORIGIN:$ORIGIN/lib")
    set(CMAKE_INSTALL_RPATH "$ORIGIN:$ORIGIN/lib")
endif()

# rollback.220: the online lobby's default address ("host:port"), from the
# environment at configure time (a GitHub Actions secret or variable), so it
# is not written in the source. Players can override it with [Online] Server
# in doa3_settings.ini. This does not hide it from anyone who has the exe.
if(DEFINED ENV{DOA3_LOBBY_SERVER} AND NOT "$ENV{DOA3_LOBBY_SERVER}" STREQUAL "")
    add_compile_definitions(DOA3_LOBBY_SERVER="$ENV{DOA3_LOBBY_SERVER}")
endif()

# Version-specific XBE layout (xbe_layout.h), generated next to the recompiled
# code by `py -3 -m tools.xbe_layout --header src/game/recomp/gen/xbe_layout.h`.
include_directories(${CMAKE_SOURCE_DIR}/src/game/recomp/gen)
include_directories(${CMAKE_SOURCE_DIR}/src)

# ── OpenAL Soft (LGPL-2.1): the game's sound, linked static into DOA3 ──
# Only the library: no utilities, examples, install rules or legacy EAX.
set(LIBTYPE STATIC)
foreach(option ALSOFT_UTILS ALSOFT_EXAMPLES ALSOFT_TESTS ALSOFT_INSTALL
        ALSOFT_INSTALL_CONFIG ALSOFT_INSTALL_HRTF_DATA ALSOFT_INSTALL_AMBDEC_PRESETS
        ALSOFT_INSTALL_EXAMPLES ALSOFT_INSTALL_UTILS ALSOFT_UPDATE_BUILD_VERSION
        ALSOFT_EAX ALSOFT_BACKEND_JACK ALSOFT_BACKEND_PORTAUDIO
        ALSOFT_BACKEND_SDL2 ALSOFT_BACKEND_SDL3 ALSOFT_BACKEND_WAVE
        ALSOFT_ENABLE_MODULES)
    set(${option} OFF)
endforeach()
if(WIN32)
    # Backends limited to Windows' own (WASAPI, then DirectSound / WinMM) so a
    # JACK or PortAudio install on the build machine cannot change the build.
    set(ALSOFT_BACKEND_PIPEWIRE OFF)
    set(ALSOFT_BACKEND_PULSEAUDIO OFF)
else()
    # Linux / Steam Deck: PulseAudio (PipeWire exposes pipewire-pulse too) + ALSA fallback.
    set(ALSOFT_BACKEND_PULSEAUDIO ON)
    set(ALSOFT_BACKEND_ALSA ON)
    set(ALSOFT_BACKEND_PIPEWIRE OFF)
endif()
add_subdirectory(third_party/openal-soft EXCLUDE_FROM_ALL)

# ── Platform layer (deterministic math + Linux Win32/DXVK/SDL3 shims) ──
add_subdirectory(src/platform)

# ── Compatibility layers (static libraries) — mirrors burnout3 ──
add_subdirectory(src/kernel)   # Xbox kernel imports -> Win32, memory layout, dispatch
add_subdirectory(src/d3d)      # D3D8 -> D3D11 graphics abstraction
add_subdirectory(src/audio)    # Xbox DirectSound, high level, on OpenAL Soft
add_subdirectory(src/input)    # Xbox input -> XInput
add_subdirectory(src/online)   # Online VS play
add_subdirectory(src/ui)       # Overlay Menu (Esc Key)

# ── Recompiled game executable ─────────────────────────────────
add_subdirectory(src/game)
