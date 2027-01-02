# Bloodshot for Termux

[![Termux](https://img.shields.io/badge/Termux-android--arm64-000000?logo=android&logoColor=white)](https://termux.dev)
[![libc](https://img.shields.io/badge/libc-bionic-blue)](#how-the-port-works)
[![Blood](https://img.shields.io/badge/Blood-0.0.28-orange)](https://github.com/anomalyco/blood/releases/tag/v0.0.28)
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
> `1.0`.** It currently targets Blood `0.0.28` (the setup script resolves the Blood version
> pinned by the upstream commit automatically). This warning applies to this port too — it is
> the same software, just built for Termux.

> [!NOTE]
> **This is a port, not a fork.** All credit belongs to
> [Anomaly / Bloodshot](https://github.com/anomalyco/bloodshot) and
> [Blood](https://github.com/anomalyco/blood). This repository tracks upstream and only adds
> the minimal changes Termux/bionic needs (see [How the port works](#how-the-port-works) and
> [`patches/`](patches/README.md)). Release tags have the **same tag as upstream** (`vX.Y.Z`).

## What works on Termux

- **Films as native binaries.** A film is a Blood program that compiles to a single
  android-arm64 ELF — no interpreter, no runtime bundle. Upstream's `celadon` (3D path-traced
  flagship), `copper_relay` (2D short with synthesized audio) and your own films build and run.
- **2D / 2.5D stage and typography** with system fontconfig fonts, titles, canvas strokes and
  motion blur — the fastest path on a phone.
- **3D path tracing** (`Scene3D` / `Trace3D`): CPU tracer works out of the box; the Vulkan GPU
  tracer works on Adreno 730 through the bundled `libvkwrap.so` shader-optimizer proxy.
- **Audio.** `pkg/audio` synthesis, `audio.Score`, `audio.sfx.Track` and BS.1770-4 mastering
  run on-device; Termux FFmpeg muxes H.264 + AAC MP4.
- **Lint / verify.** `--lint --json` (layout, motion, contrast, triangle budget, audio QA)
  runs on-device.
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

Then build and run any film:

```sh
bash android/build-film.sh copper_relay
bash android/run-film.sh copper_relay --lint --json
bash android/run-film.sh copper_relay --still work/f90.png --at f90
bash android/run-film.sh copper_relay -o work/relay.mp4
```

Full instructions, what the setup script does, environment variables and troubleshooting:
**[docs/INSTALL.md](docs/INSTALL.md)**.

## Make your own film

Bloodshot is code-first: you write a film in Blood (`t_ns -> Frame`, a pure function of time)
instead of editing a timeline. Put your film in `android/films/<short_name>/` (or work from an
upstream example), then build, lint, inspect stills and render:

```sh
bash android/build-film.sh my_film
bash android/run-film.sh my_film --lint --json
bash android/run-film.sh my_film --still work/f30.png --at 30s
bash android/run-film.sh my_film -o work/my_film.mp4 --crf 20 --resume
```

You can make 2D motion graphics and kinetic type, 2.5D films with your own software shading,
3D path-traced scenes, simulations and synthesized scores. Where films live, a minimal film
skeleton, the working loop, budgets and rules: **[docs/FILMS.md](docs/FILMS.md)**. The full
API guides ship with the upstream checkout (`upstream/skills/bloodshot/`, `upstream/docs/`).

## For agents

Bloodshot is built to be driven by coding agents: films are code, the verifier is
deterministic, and the upstream repository ships its own agent rules (`upstream/AGENTS.md`)
and a Bloodshot skill (`upstream/skills/bloodshot/SKILL.md` + `references/`), including a
catalog command to search the API. After `scripts/setup-termux.sh` those files are in
`upstream/`; point your agent at them and at **[docs/AGENTS.md](docs/AGENTS.md)** for the
Termux-specific workflow, commands and constraints.

## How the port works

```
 scripts/setup-termux.sh   fetch upstream commit -> resolve its Blood version -> stage pkg/
                           -> matching bionic Blood -> seal std-store -> apply patches
                           -> wgpu-native -> vkwrap
 android/cc-wrap           BLOOD_CC wrapper: Termux headers/libs, wgpu-29, android_compat shim
 android/android_compat.*  API-28 bionic shims (_GNU_SOURCE, renameat2 via syscall)
 android/vkwrap/           LD_PRELOAD Vulkan proxy: spirv-opt -O on large shaders (Adreno fix)
 android/films/<name>/     films kept in this repo (sources + docs)
 patches/                  minimal diffs against upstream (see patches/README.md)
 upstream/                 upstream Bloodshot checkout + .toolchain (gitignored, fetched)
```

- **Compiler.** Upstream's toolchain installer has no Android host, so the setup script reads
  the Blood version pinned by the upstream checkout (`scripts/BLOOD_SHA` /
  `scripts/install-toolchain.sh`), downloads the matching unmodified compiler cross-built for
  Termux from
  [patelakash007/Blood-Termux](https://github.com/patelakash007/Blood-Termux) (checksums from
  the release's `SHA256SUMS.txt`) and **seals `std-store` on the phone** with Termux clang.
  The stock Linux aarch64 bundle is only used by upstream's installer to stage the pinned
  `pkg/` snapshot, then replaced by the bionic compiler. Currently that is Blood `0.0.28`;
  the upstream watcher detects new versions automatically.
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

## Capabilities & limitations

What a phone can and cannot do (measured on the test device: Nothing/AIN065, Android 16,
Snapdragon 8 Gen 1 / Adreno 730, Termux):

| Capability | On Termux |
|---|---|
| 2D Stage films: shapes, text, kinetic type, diagrams (1080p60) | ✅ fastest path |
| Custom 2.5D software-rendered films (1080p24, 16-tap motion blur) | ✅ ~0.4 s/frame |
| Audio synthesis, mixing, BS.1770-4 mastering; MP4/WebM/GIF encode | ✅ on-device |
| `--lint --json`, `--stills`, `--crop`, `--dump-layout`, `--params`, `--resume` | ✅ |
| 3D path tracing on CPU | ✅ ~17 s per 1080p 8 spp still — stills and short clips only |
| 3D path tracing on GPU (Vulkan) | ✅ Adreno 730 only (verified), via `libvkwrap.so` + `spirv-tools`; slower than CPU at 1080p |
| 4K, high-fps 3D, multi-minute path-traced films | ❌ not practical (heat, memory, hours of render) |
| Interactive `--preview` window | ❌ not covered (needs a desktop window host) |
| Custom GLSL shader stamps (`Stage.shader`) | ❌ needs `glslc` (`shaderc`), not installed in testing |
| macOS-only features (MetalRT, OIDN denoise), hardware encoders | ❌ Linux/Android host path only |
| ProRes / EXR / alpha outputs, WebM/GIF on device | ⚠️ untested here (FFmpeg 9.1 is installed; only H.264+AAC MP4 was verified) |

Other real limitations:

- **Unofficial port, pre-alpha.** Same maturity caveats as upstream Bloodshot `0.1.0` (no
  backward compatibility before `1.0`, crypto/TLS unaudited). Verified on one device; other
  Android versions and SoCs are untested.
- **Rendering is CPU-bound single-process code.** Times scale with single-core speed; motion
  blur is the dominant cost (tap count × frame cost). Full video renders happen on-device —
  CI builds binaries, not videos.
- **Upstream test gate not run on the phone.** `./scripts/bloodshot check` / the full test
  suite were not executed here; verification is per-film `--lint` + stills + full render
  (see [`verification/`](verification/README.md)).
- **Upstream launcher vs this port.** `upstream/scripts/bloodshot` targets desktop hosts; on
  Termux use `android/build-film.sh` and `android/run-film.sh`.
- **Packaging.** Install is from source via `scripts/setup-termux.sh`; there is no Termux
  `.deb` package yet. Releases carry the built binaries + patches.
- **Upstream watcher** needs the `ubuntu-24.04-arm` runner and a manual patch refresh when
  upstream refactors the files in `patches/`; its full container build path has not yet run
  end-to-end at the time of writing.

## Rendering time — by type of video

Measured on the test phone (1920×1080, CPU renderer). Extrapolated rows are simple scalings —
calibrate with a still and a short `--from/--to` range for your own film.

| Video type | Time |
|---|---|
| Film build (incremental; Blood compile + link) | ~1–3 min |
| First full engine build (one time, ~80 C sources) | ~15–20 min |
| 2D Stage film, 1080p60, 1× shutter, 2.5 s (`copper_relay`) | **27 s** measured (~5.4 fps) |
| 2D Stage film, 1080p60, 1× shutter, 30 s / 60 s | ~5–6 min / ~10–12 min (extrapolated) |
| Same 2D film with auto motion blur (up to 16 taps) | up to ~8–16× slower |
| 2.5D film, 1080p24, 16-tap blur, 120 s (Paper City) | **19 min 14 s** measured (~2.4 fps) |
| 2.5D film, 1080p24, 16-tap blur, 30 s / 60 s | ~5 min / ~10 min (extrapolated) |
| 2.5D film, 1080p24, no blur, 120 s | ~3–5 min (extrapolated) |
| 3D path-traced still, 1080p, 8 spp (CPU, `celadon`) | **~17 s** measured |
| 3D path-traced clip, 1080p24, 2 spp / 8 spp, 5 s | ~10–15 min / ~35–40 min (extrapolated) |
| 3D path-traced clip, 1080p24, 8 spp, 30 s | ~3.5–4 h (extrapolated — not practical) |
| Soundtrack synthesis + master, 120 s | **~18 s** measured |
| Stills / crop inspect | ~1 s each |
| Compact re-encode of a 120 s 1080p24 master (CRF 25) | ~2 min measured |

Full per-task commands, motion-blur trade-offs, desktops-vs-phone expectations and the
capability table: **[docs/RENDERING.md](docs/RENDERING.md)**.

## Verification: port test film (Paper City)

[`android/films/paper_city/`](android/films/paper_city/README.md) is **not** the subject of
this repository — it is the end-to-end test fixture we wrote to prove Bloodshot works on
Termux (stage, custom 2.5D renderer with PBR/HDRI/soft shadows/AO/normal mapping, typography,
synthesized score + foley, motion blur, FFmpeg encode). It compiles to a 5.4 MB android-arm64
binary and renders 120 s of 1080p24 in 19 min on the phone, with lint clean.

![Paper City — 120 s procedural test film](verification/paper-city/paper_city-1080p24.mp4)

[![Paper City poster](verification/paper-city/frames/t30s.png)](verification/paper-city/paper_city-1080p24.mp4)

▶ [Open / download the film](verification/paper-city/paper_city-1080p24.mp4) ·
📖 [film README](android/films/paper_city/README.md) ·
✅ [artifacts](verification/paper-city/README.md)

Device runs, lint JSON, hashes and screenshots live in [`verification/`](verification/README.md):
[legacy-port](verification/legacy-port/README.md) (bionic ELF proof, `celadon` CPU vs Adreno
GPU vs lavapipe, `copper_relay`) and [paper-city](verification/paper-city/README.md).

## Repository layout

```
README.md              this file
docs/INSTALL.md        Termux install + scripts + troubleshooting
docs/FILMS.md          make your own film: layout, skeleton, loop, rules
docs/AGENTS.md         using Bloodshot with coding agents on Termux
docs/RENDERING.md      timings, time estimator, phone capabilities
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
upstream Blood 0.0.28 cross-compiled for Termux). Thanks to both projects.
