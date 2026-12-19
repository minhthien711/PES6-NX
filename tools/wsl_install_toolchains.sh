#!/usr/bin/env bash
set -euo pipefail

export DEBIAN_FRONTEND=noninteractive
mkdir -p /root/pes-build/toolchains

# 1. Base build packages + meson 1.10.1
apt-get update
apt-get install -y build-essential git curl wget ca-certificates cmake ninja-build \
    python3 python3-pip python3-mako python3-yaml pkg-config bison flex \
    libelf-dev libssl-dev libzstd-dev zlib1g-dev lsb-release gnupg \
    software-properties-common xz-utils unzip zip glslang-tools spirv-tools libexpat1-dev
pip3 install --break-system-packages --no-cache-dir meson==1.10.1

# 2. devkitPro (/opt/devkitpro from official Docker Hub image devkitpro/devkita64:latest)
if [ ! -x /opt/devkitpro/devkitA64/bin/aarch64-none-elf-gcc ]; then
    python3 '/mnt/d/Port Pes6 Switch/tools/pull_devkitpro_oci.py' /
fi

# 3. LLVM 21 (noble)
if [ ! -f /etc/apt/sources.list.d/llvm-21.list ]; then
    curl -fsSL https://apt.llvm.org/llvm-snapshot.gpg.key | gpg --dearmor -o /usr/share/keyrings/llvm-archive-keyring.gpg
    echo 'deb [signed-by=/usr/share/keyrings/llvm-archive-keyring.gpg] http://apt.llvm.org/noble/ llvm-toolchain-noble-21 main' > /etc/apt/sources.list.d/llvm-21.list
fi
apt-get update
apt-get install -y llvm-21 llvm-21-dev clang-21 libclang-21-dev libclang-cpp21-dev libclc-21-dev || \
    apt-get install -y llvm-21 llvm-21-dev clang-21 libclang-21-dev libclang-cpp21-dev
apt-get install -y libllvmspirvlib-21-dev llvm-spirv-21 2>/dev/null || \
    apt-get install -y libllvmspirvlib-dev llvm-spirv 2>/dev/null || true

# 4. Rust 1.93.1 + aarch64-unknown-linux-gnu + bindgen-cli
export CARGO_HOME=/root/pes-build/toolchains/rust/cargo
export RUSTUP_HOME=/root/pes-build/toolchains/rust/rustup
if [ ! -x "$CARGO_HOME/bin/rustc" ]; then
    curl -fsSL https://sh.rustup.rs | sh -s -- -y --default-toolchain 1.93.1 --profile minimal --no-modify-path
fi
export PATH="$CARGO_HOME/bin:$PATH"
rustup target add aarch64-unknown-linux-gnu
if [ ! -x "$CARGO_HOME/bin/bindgen" ]; then
    cargo install --locked bindgen-cli
fi
ln -sf "$CARGO_HOME/bin/bindgen" /usr/bin/bindgen

# 5. llvm-mingw-20260505-ucrt-ubuntu-22.04-x86_64
cd /root/pes-build/toolchains
if [ ! -x llvm-mingw-20260505-ucrt-ubuntu-22.04-x86_64/bin/i686-w64-mingw32-clang ]; then
    curl -fsSL https://github.com/mstorsjo/llvm-mingw/releases/download/20260505/llvm-mingw-20260505-ucrt-ubuntu-22.04-x86_64.tar.xz -o llvm-mingw.tar.xz
    tar -xf llvm-mingw.tar.xz
    rm -f llvm-mingw.tar.xz
fi

echo "=== TOOLCHAIN VERSIONS ==="
/opt/devkitpro/devkitA64/bin/aarch64-none-elf-gcc --version | head -n 1
/usr/lib/llvm-21/bin/llvm-config --version
"$CARGO_HOME/bin/rustc" --version
/usr/bin/bindgen --version
/root/pes-build/toolchains/llvm-mingw-20260505-ucrt-ubuntu-22.04-x86_64/bin/i686-w64-mingw32-clang --version | head -n 1
meson --version
echo "ALL_TOOLCHAINS_OK"
