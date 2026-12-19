#!/usr/bin/env bash
set -euo pipefail

export DEBIAN_FRONTEND=noninteractive
apt-get install -y libdrm-dev spirv-headers libclc-21-dev || apt-get install -y libdrm-dev spirv-headers

# Build KhronosGroup/SPIRV-LLVM-Translator (llvm_release_210) for LLVM 21
SRC=/root/pes-build/spirv-llvm-translator
HDR=/root/pes-build/spirv-headers
BLD=/root/pes-build/spirv-llvm-translator-build
if [ ! -f /usr/local/lib/pkgconfig/LLVMSPIRVLib.pc ] && [ ! -f /usr/lib/pkgconfig/LLVMSPIRVLib.pc ]; then
    if [ ! -d "$HDR" ]; then
        git clone --depth=1 https://github.com/KhronosGroup/SPIRV-Headers.git "$HDR"
    fi
    if [ ! -d "$SRC" ]; then
        git clone --depth=1 --branch llvm_release_210 https://github.com/KhronosGroup/SPIRV-LLVM-Translator.git "$SRC"
    fi
    rm -rf "$BLD"
    cmake -S "$SRC" -B "$BLD" -G Ninja \
        -DCMAKE_BUILD_TYPE=Release \
        -DLLVM_DIR=/usr/lib/llvm-21/lib/cmake/llvm \
        -DCMAKE_INSTALL_PREFIX=/usr/local \
        -DLLVM_EXTERNAL_SPIRV_HEADERS_SOURCE_DIR="$HDR" \
        -DLLVM_SPIRV_INCLUDE_TESTS=OFF
    cmake --build "$BLD" -j"$(nproc)"
    cmake --install "$BLD"
    ldconfig
fi

pkg-config --modversion LLVMSPIRVLib
echo "LLVMSPIRVLIB_OK"
