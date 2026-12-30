# Bloodshot on Termux — first port verification (2026-12-30)

Device: Nothing/AIN065, Android 16 (SDK 36), arm64-v8a, board `taro` (Snapdragon 8 Gen 1 / Adreno 730).
Environment: Termux prefix `/data/user/0/ai.antigem/files/usr`, clang 21.1.8
(`aarch64-unknown-linux-android24`), Blood 0.0.26 bionic compiler (`#6f5e586c`).
No proot and no glibc-runner are used anywhere.

## Bionic (native Android libc) proof — `bionic-proof.txt`

- `target/celadon` and `target/copper_relay`: ELF aarch64, interpreter
  `/system/bin/linker64`, built by NDK r30, "for Android 24".
- `NEEDED`: `libc.so`, `libm.so`, `libdl.so` (bionic) plus Termux/NDK-built native
  libraries (`libwgpu_native.so`, FFmpeg `libavformat/libavcodec/libavutil/libswscale`,
  Cairo, Pango/HarfBuzz/FreeType/Fontconfig, FriBidi, libexif, GLU, libpng, zlib).
- No `libc.so.6`, no `ld-linux*` in any NEEDED entry.

## Build / correctness

- `lint-celadon.json`: `clean: true`, 120 frames, 0 defects.
- `lint-copper-relay.json`: `clean: true`, 150 frames, 0 defects, `audio_qa.passed: true`.
- `render-celadon-cpu.txt`: CPU path tracer 320x180 1 spp still, 1.47 s wall.
- `render-celadon-gpu.txt`: Adreno 730 GPU path tracer via `android/vkwrap/libvkwrap.so`
  (SPIR-V optimized with `spirv-opt -O`; cached), `trace: wgpu 320x180, 1 spp`,
  3.14 s wall (cache warm).
- `render-celadon-lavapipe.txt`: software Vulkan (llvmpipe) reference through the same proxy.
- `compare-celadon.txt`: **Adreno GPU vs lavapipe max diff 6/255, mean 0.006/255**
  (same shader, same buffer uploads; expected tiny FP rounding difference only).
- `celadon-cpu-320x180.png`, `celadon-gpu-320x180.png`, `celadon-lavapipe-320x180.png`.
- `celadon-cpu-1080p-8spp.png` (16.9 s CPU) and `celadon-gpu-1080p-8spp.png`
  (Adreno GPU via vkwrap; ~117 s, 575 batches) — same picture.
- `copper-relay-f90.png`: 2D still frame f90; `render-copper-relay-still.txt`.
- `copper-relay-2.5s-1080p60.mp4`: full film render, 150 frames 1080p60, H.264 + AAC
  48 kHz stereo, 2.5 s, 27.4 s render time (~5.4 fps); `relay-mp4-ffprobe.txt`.
- `SHA256SUMS.txt`: hashes of all saved images/video.
- `environment.txt`: uname, Android props, compiler and Blood versions.

## Not claimed

- The upstream Bloodshot full test suite (`./scripts/bloodshot check` / `test`) has not
  been run on the phone; only the checks above.
- GPU path verified on Adreno 730 only. The proxy and WGSL fix are vendor-neutral, but
  Mali/PowerVR/Xclipse are untested.
