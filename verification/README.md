# Verification artifacts

Saved outputs from running the port on the test device (Nothing/AIN065, Android 16 / SDK 36,
arm64-v8a, Snapdragon 8 Gen 1 / Adreno 730, Termux prefix
`/data/user/0/ai.antigem/files/usr`, clang 21.1.8, Blood 0.0.26 android-arm64). Nothing here is
hand-edited: every file was produced by the built binaries or by `ffprobe` / `sha256sum`.

| Folder | What it proves |
|---|---|
| [`legacy-port/`](legacy-port/README.md) | First end-to-end run of the port: bionic-only ELF proof (`/system/bin/linker64`, no glibc), `celadon` path tracer on CPU and on the Adreno 730 GPU through `android/vkwrap/libvkwrap.so` (vs lavapipe: max diff 6/255), `copper_relay` 2D film with synthesized audio, lint JSON, render logs. |
| [`paper-city/`](paper-city/README.md) | Stress test of the port: a full 120 s 1080p24 procedural film with PBR/HDRI renderer and synthesized soundtrack — film MP4, lint JSON (`clean: true`, 2880 frames, 0 findings, 4070/4096 triangles), audio QA, soundtrack analysis + spectrogram, six key frames, ffprobe, SHA-256 sums. |

Each folder has its own `README.md` with the details and a `SHA256SUMS.txt`.
