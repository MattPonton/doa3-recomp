# Cross-platform runtime helpers:
# - recomp_math.c: deterministic musl v1.2.5 transcendentals (Windows + Linux)
# - On Linux/POSIX: Win32 compat layer, System V fiber switcher, DXVK-Native,
#   SDL3, and vkd3d-shader/vkd3d-utils include/library configuration.

set(PLATFORM_SOURCES
    recomp_math.c
)

if(NOT WIN32)
    enable_language(ASM)
    list(APPEND PLATFORM_SOURCES
        win32_compat.c
        d3dcompile_vkd3d.c
        fiber_switch_x86_64.S
    )
endif()

add_library(doa3_platform STATIC ${PLATFORM_SOURCES})

target_include_directories(doa3_platform PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)

if(WIN32)
    if(MSVC)
        target_compile_options(doa3_platform PRIVATE /O2 /fp:precise)
        set_property(TARGET doa3_platform PROPERTY MSVC_RUNTIME_CHECKS "")
    endif()
else()
    # Locate Linux dependency prefix (default: ~/.local/doa3-deps or DOA3_LINUX_DEPS_PREFIX)
    if(NOT DOA3_LINUX_DEPS_PREFIX)
        if(DEFINED ENV{DOA3_LINUX_DEPS_PREFIX} AND NOT "$ENV{DOA3_LINUX_DEPS_PREFIX}" STREQUAL "")
            set(DOA3_LINUX_DEPS_PREFIX "$ENV{DOA3_LINUX_DEPS_PREFIX}")
        elseif(EXISTS "$ENV{HOME}/.local/doa3-deps/include/dxvk")
            set(DOA3_LINUX_DEPS_PREFIX "$ENV{HOME}/.local/doa3-deps")
        endif()
    endif()

    find_package(PkgConfig REQUIRED)
    find_package(Threads REQUIRED)

    if(DOA3_LINUX_DEPS_PREFIX)
        set(ENV{PKG_CONFIG_PATH}
            "${DOA3_LINUX_DEPS_PREFIX}/lib/pkgconfig:${DOA3_LINUX_DEPS_PREFIX}/lib/x86_64-linux-gnu/pkgconfig:${DOA3_LINUX_DEPS_PREFIX}/share/pkgconfig:$ENV{PKG_CONFIG_PATH}")
        list(PREPEND CMAKE_PREFIX_PATH "${DOA3_LINUX_DEPS_PREFIX}")
    endif()

    pkg_check_modules(SDL3 REQUIRED IMPORTED_TARGET sdl3)
    pkg_check_modules(DXVK_D3D11 REQUIRED IMPORTED_TARGET dxvk-d3d11)
    pkg_check_modules(DXVK_DXGI REQUIRED IMPORTED_TARGET dxvk-dxgi)

    # Link libvkd3d-shader statically when available (d3dcompile_vkd3d.c wraps
    # vkd3d_shader_compile directly in System V ABI, avoiding libvkd3d-utils's
    # Win64 ms_abi COM vtable mismatch and eliminating all vkd3d .so bundling).
    if(DOA3_LINUX_DEPS_PREFIX AND EXISTS "${DOA3_LINUX_DEPS_PREFIX}/lib/libvkd3d-shader.a")
        set(DOA3_VKD3D_LIBS "${DOA3_LINUX_DEPS_PREFIX}/lib/libvkd3d-shader.a")
    else()
        pkg_check_modules(VKD3D_SHADER REQUIRED IMPORTED_TARGET libvkd3d-shader)
        set(DOA3_VKD3D_LIBS PkgConfig::VKD3D_SHADER)
    endif()

    # Order matters! linux_inc/ sits ahead of dxvk/ so #include <windows.h>
    # hits linux_inc/windows.h first, which then #include_next <windows.h>
    # to pull in DXVK-Native's windows_base.h + unknwn.h cleanly.
    target_include_directories(doa3_platform PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/linux_inc
        ${DOA3_LINUX_DEPS_PREFIX}/include/dxvk
        ${DOA3_LINUX_DEPS_PREFIX}/include
    )
    target_include_directories(doa3_platform PRIVATE
        ${DOA3_LINUX_DEPS_PREFIX}/include/vkd3d
    )

    target_compile_definitions(doa3_platform PUBLIC
        COBJMACROS
        DXVK_WSI_SDL3=1
        _GNU_SOURCE=1
    )

    target_compile_options(doa3_platform PRIVATE -O2 -ffp-contract=off -Wno-unused-parameter)

    target_link_libraries(doa3_platform PUBLIC
        ${SDL3_LINK_LIBRARIES}
        PkgConfig::DXVK_D3D11
        PkgConfig::DXVK_DXGI
        ${DOA3_VKD3D_LIBS}
        Threads::Threads
        dl
        m
    )
endif()
