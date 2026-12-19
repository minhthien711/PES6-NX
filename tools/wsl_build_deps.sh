#!/usr/bin/env bash
set -euo pipefail

export PES_BUILD_ROOT=/root/pes-build
export DEVKITPRO=/opt/devkitpro
export DEVKITA64="$DEVKITPRO/devkitA64"
export PES_JOBS=$(nproc)
PROJ='/mnt/d/Port Pes6 Switch/pes13_nx'

echo "=== [1/3] Bootstrap pinned Wine-NX, Mesa-Switch, Box64 (jobs=$PES_JOBS) ==="
bash "$PROJ/tools/bootstrap-wsl.sh"

echo "=== [2/3] Configure Wine PE and build required COM/config headers ==="
TOOLCHAIN="$PES_BUILD_ROOT/toolchains/llvm-mingw-20260505-ucrt-ubuntu-22.04-x86_64"
export PATH="$TOOLCHAIN/bin:/usr/bin:/bin"
mkdir -p "$PES_BUILD_ROOT/pe"
if [ ! -f "$PES_BUILD_ROOT/pe/Makefile" ]; then
    (cd "$PES_BUILD_ROOT/pe" && "$PES_BUILD_ROOT/source/configure" -C --enable-archs=aarch64,i386 --enable-winebox64=aarch64 --without-x --without-freetype)
fi
make -C "$PES_BUILD_ROOT/pe" -j"$PES_JOBS" include/config.h include/audioclient.h include/mmdeviceapi.h include/audiopolicy.h
ls -la "$PES_BUILD_ROOT/pe/include/config.h" "$PES_BUILD_ROOT/pe/include/audioclient.h"

echo "=== [3/3] Build Mesa-Switch Vulkan/EGL/NVK static libraries ==="
ln -sf /usr/local/bin/meson /usr/bin/meson
bash "$PROJ/tools/build-mesa-wsl.sh"
echo "DEPS_BUILD_OK"
