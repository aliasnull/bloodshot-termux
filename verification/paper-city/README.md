# Paper City — verification artifacts

Outputs from building and rendering the showcase film
[`android/films/paper_city`](../../android/films/paper_city/README.md) on the test device
(Termux, android-arm64, bionic, Blood 0.0.26). The film's own documentation — features,
soundtrack, build commands, limitations — lives in the film README.

| File | What it is |
|---|---|
| `paper_city-1080p24.mp4` | Full film: 1920x1080, 24 fps, 2880 frames, 120.000 s, H.264 + AAC 48 kHz stereo, 30.8 MB (compact CRF 25 copy; on-device master at CRF 20 is 48.3 MB). |
| `paper-city-mp4-ffprobe.txt` | `ffprobe` stream/format output for the MP4. |
| `lint.json` | `--lint --json`: `clean: true`, 2880 frames, 0 findings, peak 4070/4096 triangles, 0 dropped, `audio_qa.passed: true` (−18.0 LUFS, −2.68 dBTP, 0 clicks, 0 clipped). |
| `frames/t*.png` | Six key frames extracted from the final MP4 (6, 30, 54, 70, 78, 112 s). |
| `soundtrack-analysis.txt` | Per-10 s RMS and spectral centroid of the exported 48 kHz stereo WAV. |
| `soundtrack-spectrum.png` | Log spectrogram of the soundtrack (arrangement sections visible). |
| `SHA256SUMS.txt` | SHA-256 hashes of the artifacts in this folder. |

Master render log facts: 2880 frames in 1153.7 s (~2.4 fps, 45 894 sub-frames, auto 180° shutter
/ Hann, 0 dedup, verify 17.1 s). See [docs/RENDERING.md](../../docs/RENDERING.md) for the full
timing table.
