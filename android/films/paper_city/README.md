# Paper City

A 120-second procedural 2.5D paper-diorama film — **written, folded and synthesized in Blood**,
built and rendered on a phone with [Bloodshot on Termux](../../../../README.md). Paper City is the
port's end-to-end test film: it exercises the 2D/2.5D canvas, text, audio synthesis and FFmpeg encode
paths end to end on android-arm64. There are no image, texture, model, sample or voiceover assets.

![Paper City — key frame](../../../../verification/paper-city/frames/t30s.png)

## The film

| | |
|---|---|
| Duration / format | 120.0 s, 24 fps, 1920x1080, H.264 + AAC 48 kHz stereo |
| Takes | Five long takes with hard cuts: morning desk (0–20 s), city day (20–46.7 s), golden hour (46.7–66.7 s), night (66.7–93.3 s), dawn pull-back (93.3–120 s) |
| Sources | `main.blood`, `engine.blood`, `city.blood`, `desk.blood`, `crane.blood`, `score.blood` |
| Motion blur | Auto 180° shutter, Hann kernel, 16 sub-frame samples per frame |
| Triangle budget | 4070 / 4096 per frame (`Stage.tri_limit()`), 0 dropped |

The camera drifts over a paper city built on a desk: houses, clock tower, river, bridge, roads,
trees, lamp posts, bunting, a hanging mobile and an origami crane that circles the town. A desk
lamp warms the scene from outside the frame; the light palette moves from morning through day,
golden hour and moonlit night back to dawn.

## Renderer — five features, zero extra triangles

`engine.blood` is a software 2.5D painter's renderer (perspective projection, layer/depth
sorting, per-vertex shading into linear corner colours). The five requested shading upgrades all
run inside that existing per-vertex pass, so the triangle budget did not move:

| Feature | Implementation |
|---|---|
| **HDRI lighting** | `hdri_env` / `hdri_irr`: a procedural lat-long sky dome (zenith, horizon band, ground, sun disc + halo). Cosine-weighted diffuse irradiance plus a roughness-filtered environment reflection with Schlick Fresnel; sun/lamp lobes are scaled by daylight so night stays night. |
| **PBR materials** | `shade_pbr`: GGX/Cook-Torrance direct specular with Smith visibility, Schlick Fresnel, Lambert diffuse, HDRI ambient. 13 presets (`mat_paper`, `mat_plaster`, `mat_brick`, `mat_siding`, `mat_roof`, `mat_water`, `mat_foliage`, `mat_asphalt`, `mat_metal`, `mat_brass`, `mat_glass`, `mat_wood`, `mat_stone`) threaded through every primitive and object. |
| **Normal mapping** | `nmap_h` / `nmap_eval`: per-material procedural height fields (brick courses, clapboard siding, scalloped roof shingles, wood grain, plaster, cut stone, foliage, brushed metal, wavy glass, animated water ripples) sampled by finite differences on a tangent frame per vertex. |
| **Ambient occlusion** | Per-vertex base + eave AO (`ao_bot` / `ao_top`), normal-map cavity AO and contact occlusion, modulating diffuse and specular. |
| **Soft shadows** | Cast shadows use a contact-hardening penumbra (per-vertex alpha gradient that widens with cast distance); blob and crane shadows use a radial falloff. |

## Soundtrack (no voiceover)

`score.blood` builds the whole 120 s mix in Blood's `pkg/audio` — no samples:

- **Music**: `audio.Score`, 72 BPM, D major, 36 bars = 120 s. Glass FM plucks, blooming glass pads
  (`Chord.open_studio`), warm analog sub bass and a soft brushed kick/hat/rim pulse. The
  arrangement follows the takes: sparse morning → city pulse → fuller golden hour → sparse night
  → dawn without drums, ending on the tonic with a tail fade.
- **Foley**: `audio.sfx.Track` — paper page flips, title chimes, soft whooshes on the four take
  changes, clock-tower ticks, crane paper flutters, gentle stereo breeze sweeps, night
  lamp/moon twinkles, end-title chimes.
- **Master**: edges shaped in-track, single `Track.master_clean(-18.0, -1.5)` pass.

Measured by Bloodshot's audio QA: **−18.0 LUFS** integrated, **−2.68 dBTP** true peak, 0 clicks,
0 clipped samples, 48 kHz stereo, 120.000 s.

## Build and render

From the repository root (after [installing the port](../../../../docs/INSTALL.md)):

```sh
bash android/build-film.sh paper_city          # ~1-3 min -> upstream/target/paper_city
bash android/run-film.sh paper_city --lint --json
bash android/run-film.sh paper_city --still work/pc/t30s.png --at 30s
bash android/run-film.sh paper_city --audio-out work/pc/paper_city.wav
bash android/run-film.sh paper_city -o work/pc/paper_city.mp4 --crf 20 --resume
```

Timings on the test device are in [docs/RENDERING.md](../../../../docs/RENDERING.md); the short
version: lint ~14 s (+ ~17 s audio synthesis), stills < 1 s, full film 1153.7 s (~2.4 fps,
45 894 sub-frames).

## Verification

Artifacts from the final render are saved in
[`verification/paper-city/`](../../../../verification/paper-city/README.md):

- `paper_city-1080p24.mp4` — the film (30.8 MB compact copy).
- `lint.json` — `clean: true`, 2880 frames, 0 findings, peak 4070/4096 triangles,
  `audio_qa.passed: true`.
- `frames/t6s.png`, `t30s.png`, `t54s.png`, `t70s.png`, `t78s.png`, `t112s.png`.
- `soundtrack-analysis.txt`, `soundtrack-spectrum.png`, `paper-city-mp4-ffprobe.txt`,
  `SHA256SUMS.txt`.

## Limitations

- Software 2.5D renderer only: no path tracer, no real 3D geometry, no skeletal characters.
- The 4096-triangle stage budget is the hard cap; new objects replace or merge into existing
  quads instead of adding geometry.
- Motion blur is expensive (16 sub-frame samples per frame); render time scales with shutter
  samples.
- Titles use the device's system fonts (the same families upstream uses); layout was tuned on
  Termux's font set.
- The score is algorithmically composed; there is no vocals, no recorded instruments and no
  adaptive mixing beyond the section arrangement.
