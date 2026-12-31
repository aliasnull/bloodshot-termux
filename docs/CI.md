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

1. **plan** — lists upstream `anomalyco/bloodshot` tags (`vX.Y.Z`), picks the newest one not
   yet released in this repository whose `scripts/BLOOD_SHA` matches the Blood version this
   port bundles (`BLOOD_SHA` in `scripts/setup-termux.sh`), and skips tags built on another
   Blood version (a manual dispatch can still force any tag). Skipped tags are noted in the
   run summary; no issue is opened for them.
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
- Upstream releases `v0.1.0`–`v0.1.2` were built on Blood 0.0.23, while this port bundles
  Blood 0.0.28; the watcher skips those tags by Blood SHA (see the `plan` step). The first
  release of this port uses `v0.1.1` with the ported bump-branch code; upstream tags built on
  Blood 0.0.28 are mirrored automatically with the same tag.

### Limitations of the automation

- If upstream changes the files touched by `patches/`, the watcher stops and opens an issue;
  refreshing the patches is a manual step (`git apply -3`, resolve, regenerate).
- Upstream releases built on a different Blood version than the port's bundled compiler are
  skipped quietly until the port's `BLOOD_SHA`/bionic compiler are bumped to match.
- The container build needs the arm64 runner label (`ubuntu-24.04-arm`, available for public
  repositories). On a private repository without arm64 runners, change `runs-on` to a
  self-hosted Termux runner or to `ubuntu-24.04` with QEMU (`docker/setup-qemu-action`), which
  is much slower.
- Only the binaries and lint output are produced by CI; full video renders (e.g. Paper City)
  are done on a phone with `android/run-film.sh` (see [RENDERING.md](RENDERING.md)).
