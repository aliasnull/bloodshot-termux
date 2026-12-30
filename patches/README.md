# Termux / bionic patches

Minimal changes needed to build and run upstream Bloodshot natively on Termux
(android-arm64, bionic libc, API 28+). Nothing here changes film behaviour on upstream's
macOS/Linux targets.

| Patch | Target | What and why |
|---|---|---|
| `0001-termux-bionic-port.patch` | upstream `src/` | `src/package.blood`: move the Linux host `Link` block to `common`, because Blood only reads `common` for `android-arm64`. `src/linux/compute.c`, `src/linux/trace/gpu/dispatch.c`: opt-in diagnostics via `BLOODSHOT_GPU_INFO`, `BLOODSHOT_DUMP_WGSL`, `BLOODSHOT_WGSL_OVERRIDE`. `src/linux/trace/gpu/{film,closure}.wgsl.inc`: read the Sobol + GGX energy tables through one flat runtime array (`tables.words`) so Adreno's compiler does not drop the trailing member offsets (fixes a GPU tracer crash/wrong output on Adreno 730). |
| `0002-pkg-ui-android-link.patch` | upstream `pkg/ui/package.blood` (staged from Blood `5e39bf1d`, gitignored) | Same `linux: Link` → `common: Link` change for the `ui` package's native sources, which `pkg/` is copied from Blood without our edits. |

Apply them to an upstream checkout with:

```sh
bash scripts/apply-patches.sh upstream
```

The script is idempotent and exits non-zero if a patch no longer applies (for example after
an upstream refactor). Everything else — `android/cc-wrap`, `android/android_compat.{c,h}`,
`android/vkwrap/libvkwrap.c`, the build scripts and the films — lives in this repository and
does not touch upstream files.
