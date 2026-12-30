#!/bin/sh
# Build libvkwrap.so (LD_PRELOAD Vulkan proxy that runs spirv-opt -O on large
# shaders before they reach the Android GPU driver).
set -eu
DIR="$(cd "$(dirname "$0")" && pwd)"
PREFIX="${PREFIX:-/data/data/com.termux/files/usr}"
CC="${BLOODSHOT_REAL_CC:-$PREFIX/bin/clang}"
"$CC" -shared -fPIC -O2 -std=c23 -I"$PREFIX/include" -o "$DIR/libvkwrap.so" "$DIR/libvkwrap.c"
echo "built $DIR/libvkwrap.so"
