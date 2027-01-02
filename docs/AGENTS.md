# For coding agents

Bloodshot is built to be driven by agents: films are code, the verifier is deterministic, and
the repository ships its own agent instructions and skill. This page explains how to set up
and work in the Termux port.

## What the agent reads first

After `bash scripts/setup-termux.sh`, the upstream checkout is in `upstream/`:

| File | Why |
|---|---|
| `upstream/AGENTS.md` | Repository rules: DAG, file limits, lint gate, style, film placement, cinema craft summary. |
| `upstream/skills/bloodshot/SKILL.md` | The Bloodshot skill (`name`/`description` frontmatter + workflow: discover → write & verify → check look → render & check). |
| `upstream/skills/bloodshot/references/*.md` | Topic guides (graphics, geometry, materials, lighting, camera, simulation, sound, QA, rendering, iteration, first-film, engine). |
| `upstream/docs/` | Films, setup, style, glossary, editing. |
| `android/films/paper_city/` | A worked pure-Blood 2.5D film + score (port test fixture) to copy patterns from. |
| `docs/FILMS.md` | How films are laid out, built, verified and rendered **in this port**. |

If your agent supports skills (Claude Code, etc.), point it at
`upstream/skills/bloodshot/SKILL.md` — it already has skill frontmatter. Otherwise give the
agent `upstream/AGENTS.md` and `upstream/skills/bloodshot/SKILL.md` as its first reads.

## Commands on Termux

Upstream's launcher (`./scripts/bloodshot …`) targets macOS/Linux desktops; on a phone use
the port's scripts in the repo root:

```sh
bash scripts/setup-termux.sh                     # once
bash android/build-film.sh <film>                # compile android-arm64 binary
bash android/run-film.sh <film> --lint --json    # CPU lint / verify (must be clean)
bash android/run-film.sh <film> --still out.png --at 30s
bash android/run-film.sh <film> --stills dir --at f0,f48,f96
bash android/run-film.sh <film> -o out.mp4 --crf 20 --resume
```

`android/build-film.sh` compiles bloodshot's `bloodshot.<name>.main` entry; the film's
sources live in `android/films/<name>/` or already in `upstream/src/examples/…`.

The upstream `./scripts/bloodshot catalog "<query>" --json` search and `probe` still work on
Termux (they run on the host Blood binary), run them from `upstream/`.

## Agent workflow that works here

1. **Discover.** Search `upstream/scripts/bloodshot catalog` or read the reference guide for
   the feature you need; read the `///` contract at the cited source file. Don't guess APIs.
2. **Write small, verify often.** Keep the film a pure function `t_ns -> Frame`; build, run
   `--lint --json` until `clean: true`, then look at stills (`--still` / `--stills`) before
   rendering. A full Paper-City-size render takes ~19 min on the test phone — stills are
   ~1 s, so iterate on stills.
3. **Respect the invariants.** Pure frames (no wall clock / unseeded randomness / cross-frame
   state); 4,096 triangle/quad/stroke budget per frame; no `Smoothstep` on position/scale/camera
   glides; sound rules from `SKILL.md` (silence by default, master once, no voiceover unless
   asked); verify the encoded file with `ffprobe` and report what was actually checked.
4. **Report honestly.** State lint results, render time, and anything not reviewed or not
   tested (e.g. `--preview` is not available on the phone).

## Capabilities and constraints specific to this port

- **Build/run is native Android ELF** (`/system/bin/linker64`, API 28+); there is no proot or
  glibc. `scripts/setup-termux.sh` pins upstream Bloodshot, resolves its Blood version and
  downloads the matching bionic compiler from Blood-Termux, then applies `patches/`.
- **2D/2.5D and audio** are fast enough for interactive iteration (build ~1–3 min, still ~1 s,
  lint seconds). See [RENDERING.md](RENDERING.md) for the time estimator.
- **3D path tracing** works on CPU out of the box (`BLOODSHOT_TRACE=cpu`, default). The Vulkan
  GPU tracer (`BLOODSHOT_TRACE=wgpu`) works on Adreno 730 through `android/vkwrap/libvkwrap.so`
  and needs `pkg install spirv-tools`; the first shader compile takes ~30–50 s and is cached.
  On the test phone the CPU tracer is faster for 1080p 3D stills.
- **Not available / untested:** interactive `--preview` (needs a desktop window host), custom
  GLSL shader stamps (`glslc`/`shaderc` not installed), macOS-only features (MetalRT, OIDN
  denoise), and the upstream full repo test gate (`./scripts/bloodshot check`) has not been
  run on the phone. Per-film `--lint`, stills and full renders are the verification used here.
- **Do not edit `upstream/pkg/`** — it is a staged snapshot of Blood packages; changes belong
  in `patches/` (applied by `scripts/apply-patches.sh`) or upstream. Port changes to the
  upstream tree are kept as minimal diffs in `patches/`.

## CI and upstream updates

`ci.yml` verifies patches on every push. `upstream-watch.yml` mirrors new upstream release
tags: it applies `patches/`, builds the Termux binaries in a native arm64 Termux container,
and publishes a release with the same tag as upstream (or opens an issue if a patch needs
refreshing). See [CI.md](CI.md). An agent asked to port a new upstream version should start
by running `bash scripts/apply-patches.sh upstream` on that tag and fixing the failing hunk,
then regenerate the patch (`git -C upstream diff > patches/0001-termux-bionic-port.patch`).
