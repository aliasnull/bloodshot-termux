# Bloodshot for Termux

[![Termux](https://img.shields.io/badge/Termux-android--arm64-000000?logo=android&logoColor=white)](https://termux.dev)
[![libc](https://img.shields.io/badge/libc-bionic-blue)](#how-the-port-works)
[![Blood](https://img.shields.io/badge/Blood-0.0.26-orange)](https://github.com/anomalyco/blood/releases/tag/v0.0.26)
[![Upstream](https://img.shields.io/badge/upstream-anomalyco%2Fbloodshot-8a2be2?logo=github&logoColor=white)](https://github.com/anomalyco/bloodshot)
[![CI](https://github.com/aliasnull/bloodshot-termux/actions/workflows/ci.yml/badge.svg)](https://github.com/aliasnull/bloodshot-termux/actions/workflows/ci.yml)
[![Upstream watcher](https://github.com/aliasnull/bloodshot-termux/actions/workflows/upstream-watch.yml/badge.svg)](https://github.com/aliasnull/bloodshot-termux/actions/workflows/upstream-watch.yml)
[![Release](https://img.shields.io/github/v/release/aliasnull/bloodshot-termux?include_prereleases)](https://github.com/aliasnull/bloodshot-termux/releases)
[![License](https://img.shields.io/badge/license-MIT-green)](LICENSE)

**Native [Termux](https://termux.dev) (android-arm64, bionic libc) port of
[Bloodshot](https://github.com/anomalyco/bloodshot)** — the code-first film studio written in
[Blood](https://github.com/anomalyco/blood). No proot, no glibc-runner, no root: every film
compiles to a native Android ELF (`/system/bin/linker64`, API 28+) and renders on the phone.

> [!WARNING]
> **Bloodshot is early (`0.1.0`) and will change a lot, with no backward compatibility before
> `1.0`.** It targets Blood `0.0.26`. Everything in this warning applies to this port too — it
> is the same software, just built for Termux.

> [!NOTE]
> **This is a port, not a fork.** All credit belongs to
> [Anomaly / Bloodshot](https://github.com/anomalyco/bloodshot) and
> [Blood](https://github.com/anomalyco/blood). This repository tracks upstream and only adds
> the minimal changes Termux/bionic needs (see [How the port works](#how-the-port-works) and
> [`patches/`](patches/README.md)). Release tags have the **same tag as upstream** (`vX.Y.Z`).

## What works on Termux

- **Films as native binaries.** Bloodshot compiles a film into a single android-arm64 ELF —
  no interpreter, no runtime bundle. `celadon` (3D path-traced flagship), `copper_relay`
  (2D short with synthesized audio) and other upstream examples build and run.
- **2D / 2.5D stage and typography.** Shape, layer, text and canvas rendering with
  system fontconfig fonts, titles and motion blur.
- **Audio.** `pkg/audio` synthesis, mastering (BS.1770-4 LUFS / true-peak limiter) and the
  Score / sfx DSL run on-device; FFmpeg (from Termux) muxes H.264 + AAC MP4.
- **Lint / verify.** `--lint --json` (motion, layout, contrast, triangle budget, audio QA)
  runs on-device.
- **3D path tracer.** CPU tracer (`BLOODSHOT_TRACE=cpu`, default) works out of the box; the
  Vulkan GPU tracer (`BLOODSHOT_TRACE=wgpu`) works on Adreno 730 through the bundled
  `libvkwrap.so` shader-optimizer proxy.
- **Upstream watcher.** A GitHub Actions workflow checks upstream release tags, applies
  `patches/`, builds the Termux binaries in a native arm64 Termux container and publishes a
  release under the **same tag as upstream** — see [docs/CI.md](docs/CI.md).

## Install

Requirements: Termux on Android 9+ (API 28+, arm64-v8a), ~1.5 GB free for the toolchain and
workspace, Wi-Fi for the one-time download.

```sh
git clone https://github.com/aliasnull/bloodshot-termux.git
cd bloodshot-termux
bash scripts/setup-termux.sh
```

Then build and run a film:

```sh
bash android/build-film.sh paper_city
bash android/run-film.sh paper_city --lint --json
bash android/run-film.sh paper_city --still work/t30s.png --at 30s
bash android/run-film.sh paper_city -o work/paper_city.mp4 --crf 20 --resume
```

Full instructions, what the setup script does, environment variables and troubleshooting:
**[docs/INSTALL.md](docs/INSTALL.md)**.

Upstream films (`celadon`, `copper_relay`, …) already live in the fetched `upstream/` tree and
build the same way: `bash android/build-film.sh celadon`.

## How the port works

```
 scripts/setup-termux.sh   fetch upstream commit -> stage pkg/ -> bionic Blood 0.0.26
                           -> seal std-store on-device -> apply patches -> wgpu-native -> vkwrap
 android/cc-wrap           BLOOD_CC wrapper: Termux headers/libs, wgpu-29, android_compat shim
 android/android_compat.*  API-28 bionic shims (_GNU_SOURCE, renameat2 via syscall)
 android/vkwrap/           LD_PRELOAD Vulkan proxy: spirv-opt -O on large shaders (Adreno fix)
 android/films/<name>/     films kept in this repo (sources + docs)
 patches/                  minimal diffs against upstream (see patches/README.md)
 upstream/                 upstream Bloodshot checkout + .toolchain (gitignored, fetched)
```

- **Compiler.** Upstream's toolchain installer has no Android host, so the setup script uses
  the unmodified Blood 0.0.26 compiler cross-built for Termux
  ([patelakash007/Blood-Termux](https://github.com/patelakash007/Blood-Termux) `v0.0.26`,
  SHA-256 verified) and **seals `std-store` on the phone** with Termux clang. The stock Linux
  aarch64 bundle is only used by upstream's installer to stage the pinned `pkg/` snapshot,
  then replaced by the bionic compiler.
- **Patches.** Only two changes are needed: `src/package.blood`'s Linux host `Link` block
  must be `common: Link` (Blood reads only `common` for android targets), and the `ui`
  package's Linux sources are merged into its `common: Link` block (`pkg/ui/package.blood`,
  which lives in the staged Blood snapshot, not in Bloodshot's git tree); plus the GPU
  tracer's WGSL tables are read through one flat runtime array so Adreno's compiler does not
  drop trailing member offsets. Diagnostics env vars (`BLOODSHOT_GPU_INFO`,
  `BLOODSHOT_DUMP_WGSL`, `BLOODSHOT_WGSL_OVERRIDE`) were added to the Linux host while
  tracking that down. Everything else is upstream code unchanged.
- **Build.** `blood build --target android-arm64` drives NDK clang via `BLOOD_CC=android/cc-wrap`,
  which adds `$PREFIX` include/lib dirs, the wgpu-native v29.0.1.1 android-aarch64 archive
  (in `deps/wgpu-29/`), the compat shim and an rpath so binaries run straight from Termux.
- **GPU crash workaround.** Adreno 730's driver (`libllvm-qgl`) segfaults compiling naga's
  large unoptimized SPIR-V. `android/vkwrap/libvkwrap.c` intercepts `vkCreateShaderModule`
  and replaces large modules with `spirv-opt -O` output (cached). Verified against lavapipe:
  max pixel diff 6/255, mean 0.006/255.

## Rendering times

Measured on the test device — Nothing/AIN065, Android 16, Snapdragon 8 Gen 1 (Adreno 730):
film build ~1–3 min, lint ~14 s, still ~0.9 s, a full 120 s 1080p24 film with motion blur
**19 min 14 s** (~2.4 fps), soundtrack export ~18 s. Full tables, motion-blur trade-offs and
expectations for other hardware: **[docs/RENDERING.md](docs/RENDERING.md)**.

## Showcase: Paper City

[`android/films/paper_city/`](android/films/paper_city/README.md) is a 120-second procedural
2.5D film written entirely in Blood and used as the port's end-to-end test (stage, PBR
shading with HDRI lighting / soft shadows / ambient occlusion / normal mapping, typography,
synthesized score + foley, motion blur, FFmpeg encode).

![Paper City — 120 s procedural film](verification/paper-city/paper_city-1080p24.mp4)

[![Paper City poster](verification/paper-city/frames/t30s.png)](verification/paper-city/paper_city-1080p24.mp4)

▶ [Open / download the film](verification/paper-city/paper_city-1080p24.mp4) ·
📖 [Paper City README](android/films/paper_city/README.md) ·
✅ [verification artifacts](verification/paper-city/README.md)

## Verification

Device runs, lint JSON, hashes and screenshots live in [`verification/`](verification/README.md):

- [legacy-port](verification/legacy-port/README.md) — bionic-only ELF proof, `celadon` CPU vs
  Adreno GPU vs lavapipe, `copper_relay` film + audio.
- [paper-city](verification/paper-city/README.md) — full film, lint (`clean: true`, 2880
  frames, 0 findings, 4070/4096 triangles, audio QA passed), key frames, soundtrack analysis.

## Limitations

- **Unofficial port, pre-alpha.** Same maturity/instability caveats as upstream Bloodshot
  `0.1.0` (no backward compatibility before `1.0`, crypto/TLS unaudited). Tested on one
  device (Nothing/AIN065, Android 16, Adreno 730); other Android versions/SoCs are untested.
- **Host support is Termux only.** There is no Android GUI app, no macOS/Windows host here;
  interactive `--preview` needs a native window host and is not covered by the scripts.
- **GPU path caveats.** The Vulkan compute tracer works on Adreno 730 with the `libvkwrap.so`
  proxy (`spirv-opt` required); the CPU tracer is default and faster for 1080p 3D stills.
  The proxy is vendor-neutral in design but only Adreno 730 was verified.
- **Custom shader stamps** (`Stage.shader` with custom GLSL) need `glslc` from `shaderc`,
  which was not installed during testing.
- **Upstream test suite** (`./scripts/bloodshot check` / `test`) has not been run on the
  phone; verification is the per-film lint + stills + full render listed above.
- **Packaging.** Installation is from source via the setup script; there is no Termux `.deb`
  package yet. The releases carry the built binaries + patches.
- **Rendering is CPU-bound.** The 2D/2.5D renderer is single-process CPU code; motion blur is
  the main cost. Full video renders are done on-device (CI builds binaries, not videos).
- **Upstream watcher** needs the `ubuntu-24.04-arm` runner and a manual patch refresh when
  upstream refactors the files in `patches/`; the Termux Docker image is used because bionic
  binaries cannot run on glibc runners.
- **Films in this repo** (`android/films/paper_city`) are port test fixtures; their own
  limitations are listed in [the film README](android/films/paper_city/README.md).

## Repository layout

```
README.md              this file
docs/INSTALL.md        Termux install + scripts + troubleshooting
docs/RENDERING.md      build/lint/render timings and benchmarks
docs/CI.md             CI, upstream watcher and release automation
patches/               minimal Termux/bionic diffs against upstream
scripts/               setup-termux.sh, apply-patches.sh
android/               cc-wrap, compat shim, vkwrap, build/run scripts, films/
verification/          saved outputs (legacy-port/, paper-city/)
```

## Credits & license

Bloodshot and Blood are © Anomaly, MIT licensed ([LICENSE](LICENSE)); this port keeps the
upstream license. The bionic Blood compiler comes from
[patelakash007/Blood-Termux](https://github.com/patelakash007/Blood-Termux) (unmodified
upstream Blood 0.0.26 cross-compiled for Termux). Thanks to both projects.
