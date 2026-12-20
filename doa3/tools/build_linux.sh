#!/usr/bin/env bash
# build_linux.sh - Build and stage a self-contained native Linux / Steam Deck
# release bundle of DOA3 (SDL3 + DXVK-Native + static vkd3d-shader + OpenAL Soft).
#
# Usage:
#   ./doa3/tools/build_linux.sh [--deps-only] [--skip-deps] [--package OUT.tar.gz]
#
# Environment overrides:
#   DOA3_LINUX_DEPS_PREFIX  Dependency install prefix (default: $HOME/.local/doa3-deps)
#   DOA3_LINUX_BUILD_DIR    CMake build directory     (default: $HOME/.cache/doa3-linux-build)
#   DOA3_LINUX_STAGE_DIR    Staging directory         (default: $HOME/.cache/doa3-stage)
#   DOA3_LOBBY_SERVER       Optional default lobby server "host:port" baked into binary
#   JOBS                    Parallel build jobs       (default: nproc)

set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
DOA3_SRC_DIR="$(cd "${SCRIPT_DIR}/.." && pwd)"

DEPS_PREFIX="${DOA3_LINUX_DEPS_PREFIX:-$HOME/.local/doa3-deps}"
DEPS_SRC="${DOA3_LINUX_DEPS_SRC:-$HOME/.local/doa3-deps-src}"
BUILD_DIR="${DOA3_LINUX_BUILD_DIR:-$HOME/.cache/doa3-linux-build}"
STAGE_DIR="${DOA3_LINUX_STAGE_DIR:-$HOME/.cache/doa3-stage}"
JOBS="${JOBS:-$(nproc)}"

SDL3_VER="3.2.10"
GLSLANG_VER="15.1.0"
VKD3D_VER="1.19"
DXVK_VER="2.6.1"

DEPS_ONLY=0
SKIP_DEPS=0
PACKAGE_OUT=""

while [[ $# -gt 0 ]]; do
    case "$1" in
        --deps-only) DEPS_ONLY=1; shift ;;
        --skip-deps) SKIP_DEPS=1; shift ;;
        --package)   PACKAGE_OUT="$2"; shift 2 ;;
        *) echo "Unknown option: $1" >&2; exit 1 ;;
    esac
done
# build_deps changes directory, so a relative --package path is taken from
# where the script was started, before anything else runs.
if [[ -n "${PACKAGE_OUT}" && "${PACKAGE_OUT}" != /* ]]; then
    PACKAGE_OUT="${PWD}/${PACKAGE_OUT}"
fi

export PATH="${DEPS_PREFIX}/bin:${PATH}"
export PKG_CONFIG_PATH="${DEPS_PREFIX}/lib/pkgconfig:${DEPS_PREFIX}/lib/x86_64-linux-gnu/pkgconfig:${DEPS_PREFIX}/share/pkgconfig:${PKG_CONFIG_PATH:-}"

build_deps() {
    mkdir -p "${DEPS_PREFIX}" "${DEPS_SRC}"

    # 1. SDL3 (shared, so DOA3 and DXVK-Native's SDL3 WSI share one SDL3 instance)
    if [[ ! -f "${DEPS_PREFIX}/lib/libSDL3.so.0" ]]; then
        echo "=== Building SDL3 ${SDL3_VER} ==="
        cd "${DEPS_SRC}"
        if [[ ! -d "SDL3-${SDL3_VER}" ]]; then
            curl -fsSL "https://github.com/libsdl-org/SDL/releases/download/release-${SDL3_VER}/SDL3-${SDL3_VER}.tar.gz" | tar xz
        fi
        cmake -S "SDL3-${SDL3_VER}" -B "SDL3-${SDL3_VER}/build" -G Ninja \
            -DCMAKE_BUILD_TYPE=Release \
            -DCMAKE_INSTALL_PREFIX="${DEPS_PREFIX}" \
            -DSDL_SHARED=ON -DSDL_STATIC=OFF \
            -DSDL_TESTS=OFF -DSDL_EXAMPLES=OFF
        ninja -C "SDL3-${SDL3_VER}/build" -j"${JOBS}" install
    fi

    # 2. SPIRV-Headers (needed by vkd3d)
    if [[ ! -f "${DEPS_PREFIX}/include/spirv/unified1/spirv.h" ]]; then
        echo "=== Installing SPIRV-Headers ==="
        cd "${DEPS_SRC}"
        if [[ ! -d "SPIRV-Headers" ]]; then
            git clone --depth 1 https://github.com/KhronosGroup/SPIRV-Headers.git
        fi
        cmake -S SPIRV-Headers -B SPIRV-Headers/build -G Ninja \
            -DCMAKE_INSTALL_PREFIX="${DEPS_PREFIX}"
        ninja -C SPIRV-Headers/build install
    fi

    # 3. glslangValidator (needed by DXVK-Native build)
    if ! command -v glslangValidator >/dev/null 2>&1; then
        echo "=== Building glslang ${GLSLANG_VER} ==="
        cd "${DEPS_SRC}"
        if [[ ! -d "glslang-${GLSLANG_VER}" ]]; then
            curl -fsSL "https://github.com/KhronosGroup/glslang/archive/refs/tags/${GLSLANG_VER}.tar.gz" | tar xz
        fi
        cmake -S "glslang-${GLSLANG_VER}" -B "glslang-${GLSLANG_VER}/build" -G Ninja \
            -DCMAKE_BUILD_TYPE=Release \
            -DCMAKE_INSTALL_PREFIX="${DEPS_PREFIX}" \
            -DENABLE_OPT=OFF -DBUILD_TESTING=OFF -DENABLE_CTEST=OFF
        ninja -C "glslang-${GLSLANG_VER}/build" -j"${JOBS}" install
    fi

    # 4. vkd3d-shader (static System V HLSL -> DXBC compiler)
    if [[ ! -f "${DEPS_PREFIX}/lib/libvkd3d-shader.a" ]]; then
        echo "=== Building vkd3d ${VKD3D_VER} (static) ==="
        cd "${DEPS_SRC}"
        if [[ ! -d "vkd3d-${VKD3D_VER}" ]]; then
            curl -fsSL "https://dl.winehq.org/vkd3d/source/vkd3d-${VKD3D_VER}.tar.xz" | tar xJ
        fi
        cd "vkd3d-${VKD3D_VER}"
        ./configure --prefix="${DEPS_PREFIX}" \
            --disable-tests --disable-demos \
            --enable-static --disable-shared \
            CPPFLAGS="-I${DEPS_PREFIX}/include"
        make -j"${JOBS}" install
    fi

    # 5. DXVK-Native (D3D11 + DXGI over Vulkan with SDL3 WSI)
    if [[ ! -f "${DEPS_PREFIX}/lib/x86_64-linux-gnu/libdxvk_d3d11.so.0" && ! -f "${DEPS_PREFIX}/lib/libdxvk_d3d11.so.0" ]]; then
        echo "=== Building DXVK-Native ${DXVK_VER} ==="
        cd "${DEPS_SRC}"
        if [[ ! -d "dxvk-${DXVK_VER}" ]]; then
            git clone --depth 1 --branch "v${DXVK_VER}" --recursive https://github.com/doitsujin/dxvk.git "dxvk-${DXVK_VER}"
        fi
        cd "dxvk-${DXVK_VER}"
        rm -rf build-native
        meson setup build-native \
            --prefix="${DEPS_PREFIX}" \
            --buildtype=release \
            -Denable_d3d8=false -Denable_d3d9=false -Denable_d3d10=false \
            -Denable_d3d11=true -Denable_dxgi=true \
            -Ddxvk_native_wsi=sdl3
        ninja -C build-native -j"${JOBS}" install
    fi
}

if [[ "${SKIP_DEPS}" -eq 0 ]]; then
    build_deps
fi

if [[ "${DEPS_ONLY}" -eq 1 ]]; then
    echo "Dependencies ready in ${DEPS_PREFIX}"
    exit 0
fi

echo "=== Configuring DOA3 (Linux Release) ==="
cmake -S "${DOA3_SRC_DIR}" -B "${BUILD_DIR}" -G Ninja \
    -DCMAKE_BUILD_TYPE=Release \
    -DDOA3_LINUX_DEPS_PREFIX="${DEPS_PREFIX}"

echo "=== Building DOA3 ==="
ninja -C "${BUILD_DIR}" -j"${JOBS}" doa3

echo "=== Staging self-contained bundle in ${STAGE_DIR} ==="
rm -rf "${STAGE_DIR}"
mkdir -p "${STAGE_DIR}/lib"

cp -f "${BUILD_DIR}/release/DOA3" "${STAGE_DIR}/DOA3"
cp -Lf "${DEPS_PREFIX}/lib/libSDL3.so.0" "${STAGE_DIR}/lib/libSDL3.so.0"

DXVK_LIBDIR="${DEPS_PREFIX}/lib/x86_64-linux-gnu"
[[ -f "${DXVK_LIBDIR}/libdxvk_d3d11.so.0" ]] || DXVK_LIBDIR="${DEPS_PREFIX}/lib"
cp -Lf "${DXVK_LIBDIR}/libdxvk_d3d11.so.0" "${STAGE_DIR}/lib/libdxvk_d3d11.so.0"
cp -Lf "${DXVK_LIBDIR}/libdxvk_dxgi.so.0"  "${STAGE_DIR}/lib/libdxvk_dxgi.so.0"

strip --strip-unneeded "${STAGE_DIR}/DOA3" "${STAGE_DIR}/lib/"*.so*
chmod +x "${STAGE_DIR}/DOA3"

echo "=== Verifying ELF RPATH & dependencies ==="
readelf -d "${STAGE_DIR}/DOA3" | grep -E 'NEEDED|RPATH|RUNPATH'
ldd "${STAGE_DIR}/DOA3"
ls -lh "${STAGE_DIR}" "${STAGE_DIR}/lib"

if [[ -n "${PACKAGE_OUT}" ]]; then
    mkdir -p "$(dirname "${PACKAGE_OUT}")"
    tar -C "${STAGE_DIR}" -czf "${PACKAGE_OUT}" DOA3 lib
    ls -lh "${PACKAGE_OUT}"
fi
