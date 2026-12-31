# Making your own film

Bloodshot is a **code-first film studio**: you don't drag clips on a timeline, you write a film
in [Blood](https://github.com/anomalyco/blood) and it compiles to a single native binary.
A film is a pure function of time — `t_ns -> Frame` — so every frame can be rendered
independently, in any order, and always comes out the same.

You can build any of Bloodshot's film types on Termux:

| Kind | How it is drawn | Start from |
|---|---|---|
| **2D motion graphics / kinetic type / diagrams** | `Stage` shapes, quads, strokes, text (`Ui`/`Stage`), optional audio | Upstream [`copper_relay`](https://github.com/anomalyco/bloodshot/blob/dev/src/examples/flagship/copper_relay.blood) + the [first-film tutorial](https://github.com/anomalyco/bloodshot/blob/dev/skills/bloodshot/references/first-film.md) |
| **2.5D / custom software renderer** | Your own projection + shading written into `Stage` triangles/canvas (Paper City does this) | `android/films/paper_city/` in this repo |
| **3D (path traced)** | `Mesh3D` / `Scene3D` + `Trace3D` (CPU tracer, or GPU on Adreno 730) | Upstream [`celadon`](https://github.com/anomalyco/bloodshot/blob/dev/src/examples/flagship/celadon.blood) + [first-film Lesson 2](https://github.com/anomalyco/bloodshot/blob/dev/skills/bloodshot/references/first-film.md) |
| **Audio / score / foley** | `audio.Score`, `audio.sfx.Track`, `MixGraph`, mastered once (BS.1770-4) | Upstream [sound reference](https://github.com/anomalyco/bloodshot/blob/dev/skills/bloodshot/references/sound.md) |

## Where a film lives

In this port, put your film in `android/films/<short_name>/`:

```
android/films/my_film/
  main.blood        # namespace bloodshot.my_film; Scene + Painter + run()/main()
  ...               # any sibling *.blood helpers (same namespace)
```

`bash android/build-film.sh my_film` copies `android/films/my_film/*.blood` into
`upstream/src/examples/studies/my_film/` and compiles `bloodshot.my_film.main` for
android-arm64. Film sources are plain Blood; the film's short name must be unique.

## The loop

```sh
# 1. Write / edit the film
# 2. Build (~1-3 min)
bash android/build-film.sh my_film

# 3. Static + frame check (layout, motion, contrast, triangles, audio QA)
bash android/run-film.sh my_film --lint --json

# 4. Look at frames before rendering
bash android/run-film.sh my_film --still work/f30.png --at 30s
bash android/run-film.sh my_film --stills work/pass --at f0,f48,f96

# 5. Full render (resumable, deterministic)
bash android/run-film.sh my_film -o work/my_film.mp4 --crf 20 --resume

# 6. Optional: save/check audio
bash android/run-film.sh my_film --audio-out work/my_film.wav
```

Useful flags: `--from 10s --to 20s` (render a range), `--shutter-samples N` (motion blur
1–16 or `auto`), `--fps`, `--size WxH`, `--preset`, `--no-audio`, `--draft` / `--previs`
(fast low-res animatics), `--params --json` / `--set NAME=VALUE` (expose controls with
`FilmParams`), `--crop x,y,w,h@t --out out.png` (inspect a region), `--dump-layout` (layout
JSON). `bash android/run-film.sh my_film --help` lists everything.

## Minimal film skeleton

```blood
namespace bloodshot.my_film

@derive(Copy)
pub struct Rig { pub pad: f32 }

impl bloodshot.Painter for Rig {
    fn draw(r: Rig, sample: bloodshot.Sample, mut stage: bloodshot.Stage, mut v: ui.View<bloodshot.PreviewMsg>) {
        let t = bloodshot.secs(sample.t_ns)
        // draw shapes/text with `stage` and `v`; must depend only on `t` (pure frame)
        let _ = (r, t)
    }
}

priv fn build_scene() -> bloodshot.Scene<Rig> fails { bloodshot.Error } {
    let seq = bloodshot.Seq.new()
    let _ = seq.beat("Start")
    bloodshot.Scene<Rig> {
        title: "My Film"
        duration_ns: 10u64 * 1_000_000_000u64
        tl: seq.compile_timeline()?
        spec: bloodshot.CanvasSpec.hd1080p60()
        rig: Rig { pad: 0.0 }
        auto_glide: true
        audio: []
    }
}

pub fn run(args: Vec<str>) -> u8 needs {
    std.sys.Fs, std.sys.Process, std.sys.Env, std.sys.Stdio, std.sys.Clock,
    ui.WindowHost, bloodshot.Host, bloodshot.TextHost
} {
    let params = try { bloodshot.FilmParams.parse(args)? } catch { u => return cli.report(u) }
    try {
        params.apply_cli_overrides()?
        let .Some(opts) = params.finish()? else { return 0u8 }
        bloodshot.run_scene_cli(build_scene()?, opts)
    } catch {
        e => { std.sys.Stdio.eprintln("My Film: ${e.detail}"); 1u8 }
    }
}

pub fn main() -> u8 {
    provide { bloodshot.FilmHost } { run(std.os.args()) }
}
```

Dialogue, audio and `Scene` construction follow the same pattern as
[`copper_relay`](https://github.com/anomalyco/bloodshot/blob/dev/src/examples/flagship/copper_relay.blood);
for a bigger pure-Blood 2.5D example read `android/films/paper_city/` (a port test film:
camera, projection, PBR shading, titles and a synthesized score in six files).

## Discover the API

The upstream checkout (created by `scripts/setup-termux.sh` in `upstream/`) ships its full
documentation:

- `upstream/AGENTS.md` — repository rules, layout, cinema craft summary.
- `upstream/skills/bloodshot/SKILL.md` + `upstream/skills/bloodshot/references/*.md` — the
  working guide (graphics, geometry, materials, lighting, simulation, sound, QA, rendering…).
- `upstream/docs/` — films, style, setup, editing.
- `upstream/scripts/bloodshot catalog "<query>" --json` — search recipes, signatures and film
  examples (needs `bash`; run from `upstream/`).

## Rules that keep films working

- **Pure frames.** No wall clock, no unseeded randomness, no cross-frame state in `draw`.
- **Budgets.** 4,096 each of triangles / quads / strokes per frame (the stage increments
  `stage.dropped` and lint fails when exceeded); 256 shader rects.
- **Easing.** Don't use `Smoothstep`/`smoother` on position, scale or camera glides — use the
  engine's ease/spring curves.
- **Sound.** Silence stays silent unless you add sound; master once (fixed target + ceiling);
  no voiceover unless asked for.
- **Verify before rendering.** `--lint --json` must be `clean: true`; look at stills before a
  full render; check the encoded MP4 with `ffprobe`.
- **Motion blur** is per-film (`CanvasSpec.shutter_samples` or `--shutter-samples`); for 2D
  renders auto = 180° shutter, Hann kernel, 1–16 taps.

## Time and limits on a phone

See [RENDERING.md](RENDERING.md) for the measured timings and the per-video-type estimator,
and the Limitations section of the [README](../README.md#limitations) for what a phone can and
cannot do.
