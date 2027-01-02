# Install on Termux

Native Termux (android-arm64, bionic libc, Android 9 / API 28+) build of Bloodshot.
No proot, no glibc-runner, no root, no `su`/`adb`/Shizuku.

Tested on: Nothing/AIN065, Android 16 (SDK 36), arm64-v8a, Termux prefix
`/data/user/0/ai.antigem/files/usr`, clang 21.1.8, Blood 0.0.28 bionic compiler (setup
resolves the Blood version from the pinned upstream commit automatically).

## 1. Packages

```sh
pkg update
pkg install clang git curl tar unzip coreutils ffmpeg \
  libpng zlib freetype harfbuzz fontconfig libcairo fribidi libicu libexif \
  vulkan-loader vulkan-headers vulkan-icd spirv-tools
pkg install x11-repo
pkg install glu
```

Required for building: `clang`, `git`, `curl`, `tar`, `unzip`, `coreutils` and the native
libraries above (headers come from `$PREFIX/include`). `spirv-tools` is only needed for the
GPU compute tracer (`BLOODSHOT_TRACE=wgpu`); the CPU tracer and all 2D/2.5D rendering work
without it. `ffmpeg` is used for video/audio encode.

## 2. Clone and run the setup script

```sh
git clone https://github.com/aliasnull/bloodshot-termux.git
cd bloodshot-termux
bash scripts/setup-termux.sh
```

`scripts/setup-termux.sh` does everything on the phone:

1. Fetches the pinned upstream Bloodshot commit (`9fd005e`, the Blood 0.0.28 branch) into
   `upstream/`.
2. Resolves the Blood version that upstream commit pins (`scripts/BLOOD_SHA` +
   `scripts/install-toolchain.sh`) and runs upstream's `scripts/install-toolchain.sh` to
   stage the workspace `pkg/` snapshot and the stock Blood 0.0.28 bundle (it supports Linux
   aarch64; the compiler is replaced next).
3. Downloads the matching **bionic** Blood compiler from
   [patelakash007/Blood-Termux](https://github.com/patelakash007/Blood-Termux) (currently
   `v0.0.28`; version and SHA-256 are read from that release's `SHA256SUMS.txt`) and **seals
   `std-store` on-device** with Termux clang:
   `blood build --std-store <dir>` over the release's `blood-std-src` (~1–2 min).
4. Applies [`patches/`](../patches/README.md) to `upstream/` (the `linux: Link` →
   `common: Link` switch, Adreno WGSL table fix, GPU diagnostics).
5. Downloads wgpu-native v29.0.1.1 `wgpu-android-aarch64-release.zip` (SHA-256 verified) into
   `deps/wgpu-29/`.
6. Builds `android/vkwrap/libvkwrap.so` (Vulkan shader-optimizer proxy).

Total download is roughly 130 MB; the one-time setup takes a few minutes on Wi-Fi.

## 3. Build and run a film

```sh
# build (copies android/films/<name>/ into upstream/src/examples/studies/<name>/ and compiles)
bash android/build-film.sh paper_city        # -> upstream/target/paper_city  (~1-2 min)

# check (CPU lint: motion, layout, contrast, triangles, audio QA)
bash android/run-film.sh paper_city --lint --json

# still frame
bash android/run-film.sh paper_city --still work/t30s.png --at 30s

# full film (H.264 + AAC) with resume support
bash android/run-film.sh paper_city -o work/paper_city.mp4 --crf 20 --resume
```

Any upstream film works the same way, e.g. `bash android/build-film.sh copper_relay` or
`bash android/build-film.sh celadon`. For a film that is already part of the upstream
checkout (`src/examples/...`), just build it by its short name.

## Next steps

- Make your own film: **[FILMS.md](FILMS.md)**.
- Using Bloodshot from a coding agent: **[AGENTS.md](AGENTS.md)**.
- Timings and what a phone can/cannot do: **[RENDERING.md](RENDERING.md)**.
- Upstream release automation: **[CI.md](CI.md)**.

## What the scripts do

| File | Role |
|---|---|
| `scripts/setup-termux.sh` | one-time device setup (above). |
| `scripts/apply-patches.sh` | applies `patches/*.patch` to `upstream/`; idempotent. |
| `android/build-film.sh <name>` | sets `BLOOD_CC=android/cc-wrap`, `BLOOD_STD_STORE`, copies the film sources into the package tree, runs `blood build --target android-arm64`. |
| `android/run-film.sh <name> [flags]` | `LD_PRELOAD`s `android/vkwrap/libvkwrap.so` if built and sets `BLOODSHOT_TRACE=cpu` by default, then runs `upstream/target/<name>`. |
| `android/cc-wrap` | `BLOOD_CC` wrapper: adds `$PREFIX/include` subdirs and wgpu headers, `-L$PREFIX/lib -L deps/wgpu-29/lib` with rpaths, force-includes `android_compat.h`, compiles `android_compat.c` on demand and links `android_compat.o`. |
| `android/android_compat.{c,h}` | API-28 shims: `_GNU_SOURCE`, `renameat2` via `syscall(__NR_renameat2)`. |
| `android/vkwrap/libvkwrap.c` | `LD_PRELOAD` Vulkan proxy: intercepts `vkCreateShaderModule` and replaces large SPIR-V with `spirv-opt -O` output (cached), fixing the Adreno 730 `libllvm-qgl` crash in the GPU tracer. |

Environment overrides: `BLOODSHOT_PROJECT` (repo root), `BLOODSHOT_ANDROID_DIR`,
`BLOODSHOT_WGPU_HOME`, `BLOODSHOT_REAL_CC`, `BLOODSHOT_TRACE` (`cpu` default / `wgpu`),
`BLOODSHOT_SPP`, `BLOODSHOT_GPU_INFO=1`, `BLOODSHOT_DUMP_WGSL`, `BLOODSHOT_WGSL_OVERRIDE`.

## GPU compute path (optional)

The 2D/2.5D films (Paper City, Copper Relay) render entirely on the CPU. The 3D path tracer
(`celadon`) can use the phone's Vulkan GPU:

```sh
BLOODSHOT_TRACE=wgpu bash android/run-film.sh celadon --still work/cup.png --at f57
```

`libvkwrap.so` must exist (`sh android/vkwrap/build.sh`) and `pkg install spirv-tools` must
have been done (`spirv-opt`). The first shader compile takes ~30–50 s on the phone and is
cached under `$HOME/.cache/bloodshot/spv-opt/`. On Adreno 730 the CPU tracer is actually
faster for the 1080p 8 spp still (see [RENDERING.md](RENDERING.md)), so `run-film.sh` keeps
`BLOODSHOT_TRACE=cpu` as the default.

## Troubleshooting

| Symptom | Fix |
|---|---|
| `setup-termux.sh: missing 'clang'` | `pkg install clang` (plus the package list above). |
| `blood-android-arm64 checksum mismatch` | Download was corrupted/truncated; re-run the script on a stable connection. |
| `apply-patches: ... does not apply cleanly` | The upstream commit changed; see [CI.md](CI.md) — the upstream watcher handles this on GitHub, or update the patches. |
| `run-film.sh: ... not built` | Run `bash android/build-film.sh <name>` first. |
| GPU tracer crashes in `libllvm-qgl.so` | Install `spirv-tools` and make sure `android/vkwrap/libvkwrap.so` is built (`sh android/vkwrap/build.sh`). |
| Text renders as boxes / wrong font | Install Termux's font packages (`pkg install fontconfig freetype`); Bloodshot uses the system fontconfig set. |
| `cc-wrap` can't find headers | `PREFIX` must point at the Termux prefix (it is exported by Termux; default fallback `/data/data/com.termux/files/usr`). |
