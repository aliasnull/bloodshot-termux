#!/bin/sh
# Run a built Bloodshot film on Termux.
#   - LD_PRELOADs android/vkwrap/libvkwrap.so so wgpu's Vulkan shaders are run
#     through `spirv-opt -O` before reaching the driver (fixes the Adreno
#     libllvm-qgl crash on the path tracer; harmless on other GPUs).
#   - Defaults to BLOODSHOT_TRACE=cpu, which is faster for the flagship 3D scene
#     on this phone. Use BLOODSHOT_TRACE=wgpu (or auto) to run the GPU compute
#     path (requires `pkg install spirv-tools` for spirv-opt).
# usage: android/run-film.sh <short-name> [film flags...]
set -eu
PROJ="${BLOODSHOT_PROJECT:-$(cd "$(dirname "$0")/.." && pwd)}"
name="${1:?usage: run-film.sh <short-name> [flags...]}"
shift
bin="$PROJ/upstream/target/$name"
[ -x "$bin" ] || { echo "run-film.sh: $bin not built (run android/build-film.sh $name)" >&2; exit 1; }
vkwrap="$PROJ/android/vkwrap/libvkwrap.so"
if [ -f "$vkwrap" ]; then
  export LD_PRELOAD="$vkwrap${LD_PRELOAD:+:$LD_PRELOAD}"
fi
export BLOODSHOT_TRACE="${BLOODSHOT_TRACE:-cpu}"
exec "$bin" "$@"
