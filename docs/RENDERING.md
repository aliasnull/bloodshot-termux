# Rendering & timings

Everything renders on-device with `android/run-film.sh` (CPU renderer by default; no GPU
needed for 2D/2.5D films). Numbers below are measured on the test device — Nothing/AIN065,
Android 16, Snapdragon 8 Gen 1 (Adreno 730), 8 cores, Termux, Bloodshot 0.1.x (Blood 0.0.26,
bionic). Times vary with device, thermals and how much is cached.

## Quick reference

| Task | Command | Time on test device |
|---|---|---|
| Build one film (incremental) | `bash android/build-film.sh <film>` | **~1–3 min** |
| First full engine build (all C sources) | `bash android/build-film.sh celadon` | ~15–20 min (one time) |
| Lint 120 s film (2880 frames) | `run-film.sh paper_city --lint --json` | **~14 s** (+ ~17 s if audio is synthesized) |
| Single still, 1 sample | `run-film.sh paper_city --still out.png --at 30s` | **~0.9 s** |
| Still with 4 shutter samples | `... --still out.png --at 30s --shutter-samples 4` | ~1.0 s |
| Export soundtrack WAV (120 s) | `run-film.sh paper_city --audio-out mix.wav` | **~18 s** (includes synth + master) |
| Full film 1080p24, motion blur auto | `run-film.sh paper_city -o paper_city.mp4 --crf 20 --resume` | **1153.7 s (~19 min 14 s, ~2.4 fps)** |
| Compact re-encode (CRF 25, audio copy) | `ffmpeg -i master.mp4 -c:v libx264 -preset medium -crf 25 -c:a copy compact.mp4` | ~2 min |
| 2D film 1080p60 short (`copper_relay`, 150 frames) | `run-film.sh copper_relay -o relay.mp4` | 27.4 s (~5.4 fps) |
| 3D path tracer still 1080p 8 spp (CPU, `celadon`) | `BLOODSHOT_TRACE=cpu BLOODSHOT_SPP=8 run-film.sh celadon --still cup.png --at f57` | ~16.9 s |
| 3D path tracer still 1080p 8 spp (Adreno GPU, `celadon`) | `BLOODSHOT_TRACE=wgpu BLOODSHOT_SPP=8 ...` | ~117 s (575 batches) |
| 3D path tracer still 320x180 1 spp (CPU vs Adreno GPU) | as above with `--size 320x180` | 1.47 s CPU / 3.14 s GPU (cold shader cache adds ~30–50 s once) |

## Time estimator — by type of video

Everything below is 1920×1080 on the test phone. Rows marked **measured** come from runs on
this device; **extrapolated** rows are simple scalings of the per-frame cost and can be off by
±30–50% depending on scene complexity, thermals and encoder settings. Always render one still
and a short `--from/--to` range first to calibrate your own film.

| Video type | Frames | Measured / estimate | Basis |
|---|---|---|---|
| 2D Stage film, 60 fps, 1× shutter, 2.5 s | 150 | **measured 27 s** (`copper_relay`, ~5.4 fps) | 0.18 s/frame |
| 2D Stage film, 60 fps, 1× shutter, 30 s | 1,800 | ~5–6 min (extrapolated) | 0.18 s/frame |
| 2D Stage film, 60 fps, 1× shutter, 60 s | 3,600 | ~10–12 min (extrapolated) | 0.18 s/frame |
| Same 2D film with auto motion blur (up to 16 taps) | — | multiply by up to **~8–16×** | blur taps dominate |
| 2.5D software-rendered film, 24 fps, auto blur (16 taps), 120 s | 2,880 | **measured 19 min 14 s** (`paper_city`, ~2.4 fps) | ~0.40 s/frame |
| 2.5D film, 24 fps, 16-tap blur, 30 s / 60 s | 720 / 1,440 | ~5 min / ~10 min (extrapolated) | ~0.40 s/frame |
| 2.5D film, 24 fps, 1× shutter, 120 s | 2,880 | ~3–5 min (extrapolated) | ~1/16 of blur cost + per-frame overhead |
| 2.5D film, 24 fps, 4-tap blur, 120 s | 2,880 | ~5–7 min (extrapolated) | ~4/16 of blur cost |
| 3D path-traced still, 1080p, 8 spp (CPU) | 1 | **measured ~17 s** (`celadon`) | — |
| 3D path-traced short clip, 1080p, 24 fps, 2 spp, 5 s | 120 | ~10–15 min (extrapolated) | ~5–7 s/frame |
| 3D path-traced short clip, 1080p, 24 fps, 8 spp, 5 s | 120 | ~35–40 min (extrapolated) | ~17–20 s/frame |
| 3D path-traced clip, 1080p, 8 spp, 30 s | 720 | ~3.5–4 h (extrapolated — not practical on a phone) | ~17–20 s/frame |
| 3D path-traced still, 320×180, 1 spp | 1 | **measured 1.47 s CPU / 3.14 s GPU** | GPU cold cache +30–50 s once |
| Soundtrack synthesis + master, 120 s film | — | **measured ~18 s** | Score + foley + `master_clean` |
| Compact re-encode of a 120 s 1080p24 master (CRF 25) | — | **measured ~2 min** | ffmpeg libx264 medium |
| Film build (incremental) | — | **measured ~1–3 min** | Blood compile + link |
| First full engine build | — | measured ~15–20 min (one time) | ~80 C host files with clang |

Rules of thumb: **2D is seconds per frame, 2.5D is fractions of a second per frame, 3D path
tracing is seconds to tens of seconds per frame.** Motion blur multiplies 2D/2.5D time by the
tap count; audio synth and encoding are small next to picture.

## What a phone can and cannot do

| Capability | On Termux (test phone) |
|---|---|
| 2D Stage films: shapes, quads, strokes, text, kinetic type, diagrams | **Yes** — fastest path; 1080p60 fine |
| Custom 2.5D software renderers written in Blood (Paper City style) | **Yes** — ~0.4 s/frame with 16-tap blur at 1080p24 |
| Audio: `audio.Score`, `audio.sfx.Track`, `MixGraph`, BS.1770-4 master | **Yes** — on-device, no samples needed |
| Encode H.264 + AAC MP4 / WebM / GIF via Termux FFmpeg | **Yes** — 1080p; CRF 20 ≈ 3 Mbps on detailed 2.5D |
| `--lint --json`, stills, `--stills`, `--crop`, `--dump-layout`, `--params` | **Yes** |
| 3D path tracing (CPU tracer) | **Yes** — stills ~17 s at 1080p 8 spp; short clips only |
| 3D path tracing on GPU (Vulkan, `BLOODSHOT_TRACE=wgpu`) | **Yes on Adreno 730** via `libvkwrap.so` + `spirv-tools`; ~117 s for 1080p 8 spp (slower than CPU here). Other GPUs untested |
| 4K / high-fps 3D / multi-minute path-traced films | **Not practical** — memory, heat and hours of render time |
| Interactive `--preview` window | **Not covered** — needs a desktop window host |
| Custom GLSL shader stamps (`Stage.shader`) | **Not without `glslc`** (`pkg install shaderc` was not done in testing) |
| macOS-only features (MetalRT, OIDN denoise, ProRes/EXR optimisations) | **No** — Linux/Android host path only; ProRes/EXR/alpha outputs are untested here |
| Hardware encoders (VAAPI/NVENC/VideoToolbox) | **No** — software x264 via FFmpeg |
| Upstream full repo test gate (`./scripts/bloodshot check`) | **Not run** on the phone; per-film lint + stills + full render are the verification |

## Full film benchmark — Paper City (120 s, 2880 frames, 1080p24)

Render line from the on-device log:

```
rendered: paper_city.mp4 (1920x1080 @ 24fps, 2880 frames in 1153657 ms, ~2.4 fps;
0 dedup; resumed 0/2880; blur auto/hann 180deg (subframes 45894, avg 15.9x); verify 17141 ms)
```

- **Motion blur** is the dominant cost: auto shutter uses a 180° shutter with up to 16 sub-frame
  samples per frame (45,894 sub-frames total, 15.9× average), i.e. ~0.4 s per frame at 16
  samples. With `--shutter-samples 1` the same film should finish in roughly 3–5 min; with 4
  samples roughly 5–7 min (extrapolated from the per-sample cost, not separately timed).
- **Verify** runs before rendering (CPU lint + audio QA) and took 17.1 s.
- **Audio** is synthesized once at the start (~18 s) and muxed by FFmpeg during the render.
- **Output size** at CRF 20 is 48.3 MB (3.2 Mbps); CRF 25 gives 30.8 MB (2.05 Mbps).
- `--resume` restarts an interrupted render from the last completed staged frame; render is
  deterministic, so frames are identical across runs.

To trade time for blur quality:

```sh
bash android/run-film.sh paper_city -o work/paper_city_fast.mp4 --crf 20 --shutter-samples 4   # ~4x faster
bash android/run-film.sh paper_city -o work/paper_city.mp4 --crf 20                            # auto = 16 samples
bash android/run-film.sh paper_city -o work/paper_city.mp4 --crf 20 --shutter-samples 1        # sharp, no blur
```

## What to expect on other hardware

The renderer is single-process CPU code (C + Blood), so time scales roughly with single-core
speed and little else:

- Desktop x86-64 / Apple silicon: expect roughly **3–8× faster** than the phone for the same
  film (a Paper City-like 120 s film in a few minutes), and full engine builds in a couple of
  minutes.
- Mid-range phones: expect **1.5–3× slower** than the numbers above.
- The 3D path tracer (`celadon`) is the only GPU-accelerated path; the GPU proxy in
  `android/vkwrap` is specific to Vulkan on Android and is not needed for 2D/2.5D work.

## Notes

- First build of the engine compiles ~80 C sources with clang; later film builds only compile
  the Blood sources (~1–3 min).
- Lint time scales with film length (2880 frames for Paper City) and is independent of motion
  blur samples.
- A still (`--still`) renders one frame and is a fast way to check look changes before a full
  render; `--stills dir --at f0,f24,...` renders several frames in one bake.
