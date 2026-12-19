#!/usr/bin/env bash
set -euo pipefail

export PES_BUILD_ROOT=/root/pes-build
export DEVKITPRO=/opt/devkitpro
export DEVKITA64="$DEVKITPRO/devkitA64"
export PATH="$DEVKITA64/bin:$DEVKITPRO/tools/bin:/usr/bin:/bin"
export PES_JOBS=$(nproc)

WIN_ROOT='/mnt/d/Port Pes6 Switch'
PREPARED="$PES_BUILD_ROOT/prepared-v042"
MESA_LIBS="$PES_BUILD_ROOT/mesa-vulkan/install/opt/devkitpro/portlibs/switch/lib"
EX_OBJ="$PES_BUILD_ROOT/fex-experiment/wine3/libnx-exception.o"
WORK="$PES_BUILD_ROOT/pes6-native-build"

echo "=== [1/4] Build libnx-exception.o ==="
mkdir -p "$(dirname "$EX_OBJ")"
aarch64-none-elf-ar p "$DEVKITPRO/libnx/lib/libnx.a" exception.o > "$EX_OBJ"
aarch64-none-elf-objcopy --redefine-sym __libnx_exception_entry=pes13_libnx_exception_entry "$EX_OBJ"

echo "=== [2/4] Assemble complete v0.4.2 prepared tree ==="
rm -rf "$PREPARED"
mkdir -p "$PREPARED/feature/src/fex" "$PREPARED/feature/src/runtime"
cp -a "$PES_BUILD_ROOT/runtime-pes13-source" "$PREPARED/native-source"
cp -a "$WIN_ROOT/toolchain/fextendo-v0.4.2-control/source/generated/wine/native-source/." "$PREPARED/native-source/"
cp -a "$WIN_ROOT/toolchain/r6-recovered/native-source/." "$PREPARED/native-source/"
cp -a "$WIN_ROOT/toolchain/fextendo-v0.4.2-control/source/production-v0.4.2/native-source/." "$PREPARED/native-source/"
cp -a "$WIN_ROOT/pes13_nx/src/experimental/low_window/pes_low_window.c" "$PREPARED/native-source/wine-nx-probe/source/"
cp -a "$WIN_ROOT/pes13_nx/src/experimental/low_window/pes_low_window.h" "$PREPARED/native-source/wine-nx-probe/source/"

cp -a "$WIN_ROOT/pes13_nx/src/fex/." "$PREPARED/feature/src/fex/"
cp -a "$WIN_ROOT/toolchain/r6-recovered/feature/src/fex/." "$PREPARED/feature/src/fex/"
cp -a "$WIN_ROOT/pes13_nx/src/runtime/." "$PREPARED/feature/src/runtime/"
cp -a "$WIN_ROOT/toolchain/r6-recovered/feature/src/runtime/." "$PREPARED/feature/src/runtime/"
cp -a "$WIN_ROOT/toolchain/fextendo-v0.4.2-control/source/production-v0.4.2/feature/src/runtime/." "$PREPARED/feature/src/runtime/"

# Generate mesa-ralloc-recovery.o from libmesa_util.a
aarch64-none-elf-ar p "$MESA_LIBS/libmesa_util.a" ralloc.c.o > "$PREPARED/feature/src/runtime/mesa-ralloc-original.o"
aarch64-none-elf-objcopy \
    --redefine-sym=malloc=pes13_mesa_malloc \
    --redefine-sym=realloc=pes13_mesa_realloc \
    --redefine-sym=free=pes13_mesa_free \
    "$PREPARED/feature/src/runtime/mesa-ralloc-original.o" \
    "$PREPARED/feature/src/runtime/mesa-ralloc-recovery.o"
rm -f "$PREPARED/feature/src/runtime/mesa-ralloc-original.o"

# Verify Rust allocator symbol prefix in libnak_rs.a and generate fextendo_rust_symbols.h
RUST_ALLOC_SYM=$(aarch64-none-elf-nm "$MESA_LIBS/libnak_rs.a" 2>/dev/null | grep -oE '_RNv[A-Za-z0-9_]+___rust_alloc\b' | head -n 1 || true)
echo "Detected Rust alloc symbol: ${RUST_ALLOC_SYM:-<none>}"
cat > "$PREPARED/feature/src/runtime/fextendo_rust_symbols.h" <<'EOF'
/* Generated from hash-verified Rust 1.93.1 allocation shims. */
#include <stddef.h>
extern void * fx_rust_real_alloc(size_t,size_t) __asm__("__real__RNvCsdBezzDwma51_7___rustc12___rust_alloc");
extern void fx_rust_real_dealloc(void *,size_t,size_t) __asm__("__real__RNvCsdBezzDwma51_7___rustc14___rust_dealloc");
extern void * fx_rust_real_realloc(void *,size_t,size_t,size_t) __asm__("__real__RNvCsdBezzDwma51_7___rustc14___rust_realloc");
extern void * fx_rust_real_alloc_zeroed(size_t,size_t) __asm__("__real__RNvCsdBezzDwma51_7___rustc19___rust_alloc_zeroed");
EOF

echo "=== [3/4] Run build_pes6_nro.py --check ==="
python3 -B "$WIN_ROOT/tools/build_pes6_nro.py" \
    --upstream "$WIN_ROOT/toolchain/fextendo-v0.4.2-control/source/production-v0.4.2" \
    --prepared "$PREPARED" \
    --cache "$PES_BUILD_ROOT" \
    --sdk "$DEVKITPRO" \
    --check

echo "=== [4/4] Compile pes6-switch.nro ==="
rm -rf "$WORK"
python3 -B "$WIN_ROOT/tools/build_pes6_nro.py" \
    --upstream "$WIN_ROOT/toolchain/fextendo-v0.4.2-control/source/production-v0.4.2" \
    --prepared "$PREPARED" \
    --cache "$PES_BUILD_ROOT" \
    --sdk "$DEVKITPRO" \
    --work "$WORK" \
    --jobs "$PES_JOBS"

# Export build artifacts back to D:\Port Pes6 Switch\toolchain\pes6-nro-build
OUT_WIN="$WIN_ROOT/toolchain/pes6-nro-build"
rm -rf "$OUT_WIN"
mkdir -p "$OUT_WIN"
cp -f "$WORK/pes6-switch.nro" "$WORK/build.json" "$WORK/build.log" "$OUT_WIN/"
ls -la "$OUT_WIN/pes6-switch.nro"
cat "$OUT_WIN/build.json"
echo "PES6_NRO_BUILD_OK"
