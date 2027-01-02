# CI, upstream watcher and releases

Two GitHub Actions workflows live in `.github/workflows/`.

## `ci.yml` — every push / pull request

Runs on `ubuntu-24.04` (x86-64, ~1 min):

- Shell syntax check of `android/cc-wrap`, `android/*.sh`, `android/vkwrap/build.sh`,
  `scripts/setup-termux.sh`, `scripts/apply-patches.sh`.
- Fetches the pinned upstream Bloodshot commit (the SHA in `scripts/setup-termux.sh`) and
  verifies `patches/*.patch` apply cleanly — twice, to prove idempotency.

## `upstream-watch.yml` — daily (and manual)

Keeps the Termux port in step with upstream Bloodshot releases:

1. **plan** — lists upstream `anomalyco/bloodshot` tags (`vX.Y.Z`), ignores tags at or before
   the baseline (`v0.1.2`, built on Blood 0.0.23) and tags already released here, and picks
   the newest remaining tag. It resolves the Blood version that tag pins
   (`scripts/install-toolchain.sh` `VER`, falling back to `scripts/BLOOD_SHA`) and checks
   that `patelakash007/Blood-Termux` publishes a matching bionic release; if not yet
   published it skips quietly and retries on the next run. `scripts/setup-termux.sh`
   downloads that matching compiler automatically, so no manual Blood bump is needed
   unless the new source breaks `patches/`. A manual dispatch can force a specific tag.
2. **patch-check** — checks out that upstream tag and runs `scripts/apply-patches.sh`. If a
   patch no longer applies (upstream refactored the touched code), it opens/updates an issue
   instead of continuing.
3. **build-termux** — on `ubuntu-24.04-arm` (native arm64 runner), starts
   `termux/termux-docker:aarch64` (the official Termux Docker image, with bionic libc and
   linker), copies the repository in, runs the same `scripts/setup-termux.sh` +
   `android/build-film.sh` a phone uses, builds `celadon`, `copper_relay` and `paper_city`,
   runs `paper_city --lint --json`, and uploads the binaries as artifacts. If the build fails,
   it opens/updates an issue.
4. **release** — bumps the pinned upstream commit in `scripts/setup-termux.sh`, commits to
   `main`, tags the commit with **the same tag as upstream** (`vX.Y.Z`) and publishes a GitHub
   Release with that tag containing:
   - `celadon`, `copper_relay`, `paper_city` — android-arm64 ELF binaries (`/system/bin/linker64`),
   - `lint-paper-city.json`, `binary-info.txt`, `SHA256SUMS.txt`,
   - the `patches/*.patch` bundle.

Release titles say "Termux (android-arm64, bionic)" and the notes state that this is an
unofficial port (not a fork) of the upstream tag, with the exact upstream commit SHA.

### Why the container?

Termux binaries are bionic ELF (`/system/bin/linker64`) and cannot run on a glibc CI runner.
`termux/termux-docker:aarch64` supplies a bionic environment, and the `ubuntu-24.04-arm`
runner is native arm64, so the build is the same as on a phone — just without the device
render step. The watcher therefore publishes **binaries**, not rendered videos.

### Pinned values in this repository

- Upstream commit: `9fd005e930794e6c2ebf5377ba3843671902202c` (`chore/bump-blood-0.0.26`,
  upstream PR #532: Bloodshot on Blood 0.0.28) — set in `scripts/setup-termux.sh`.
- Upstream releases `v0.1.0`–`v0.1.2` were built on Blood 0.0.23, for which no bionic
  compiler exists; they are skipped by design (baseline `SKIP_THROUGH_TAG: v0.1.2` in the
  watcher). The first release of this port uses `v0.1.1` with the ported bump-branch code;
  `v0.1.2` is intentionally skipped, and later upstream tags are mirrored automatically with
  the same tag, using the Blood version that tag pins.

### Limitations of the automation

- If upstream changes the files touched by `patches/`, the watcher stops and opens an issue;
  refreshing the patches is a manual step (`git apply -3`, resolve, regenerate).
- `scripts/setup-termux.sh` and `android/build-film.sh` resolve the Blood version from the
  upstream checkout (`scripts/BLOOD_SHA` / `scripts/install-toolchain.sh`), and the watcher
  downloads the matching bionic compiler from Blood-Termux automatically. If Blood-Termux
  has not published that version yet, the watcher skips the tag and retries later.
- Blood API changes in a new upstream tag can still require a refresh of `patches/` or
  `android/android_compat.h`; the watcher then fails at patch-check/build and opens an issue
  for the manual fix.
- The container build needs the arm64 runner label (`ubuntu-24.04-arm`, available for public
  repositories). On a private repository without arm64 runners, change `runs-on` to a
  self-hosted Termux runner or to `ubuntu-24.04` with QEMU (`docker/setup-qemu-action`), which
  is much slower.
- Only the binaries and lint output are produced by CI; full video renders (e.g. Paper City)
  are done on a phone with `android/run-film.sh` (see [RENDERING.md](RENDERING.md)).
