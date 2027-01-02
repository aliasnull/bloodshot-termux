#!/usr/bin/env bash
# One-shot, on-device setup for Bloodshot on Termux (android-arm64, bionic).
#
#   bash scripts/setup-termux.sh
#
# What it does:
#   1. Fetches the pinned upstream Bloodshot commit into upstream/.
#   2. Resolves the Blood version that upstream commit pins (scripts/BLOOD_SHA +
#      scripts/install-toolchain.sh) and runs upstream's install-toolchain.sh to stage
#      pkg/ and the stock Linux toolchain for that version.
#   3. Replaces the compiler with the matching bionic Blood build from
#      patelakash007/Blood-Termux (auto-detected from the upstream Blood version),
#      verifies SHA-256 against the release's SHA256SUMS.txt and seals std-store on
#      the phone with Termux clang.
#   4. Applies patches/*.patch (the minimal changes needed for bionic / Termux).
#   5. Downloads wgpu-native v29.0.1.1 for android-aarch64 into deps/wgpu-29.
#   6. Builds the Vulkan shader-optimizer proxy (android/vkwrap/libvkwrap.so).
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
U="$ROOT/upstream"
PREFIX="${PREFIX:-/data/data/com.termux/files/usr}"

UPSTREAM_REPO="${BLOODSHOT_UPSTREAM_REPO:-https://github.com/anomalyco/bloodshot.git}"
UPSTREAM_REF="${BLOODSHOT_UPSTREAM_REF:-9fd005e930794e6c2ebf5377ba3843671902202c}"
UPSTREAM_BRANCH="${BLOODSHOT_UPSTREAM_BRANCH:-chore/bump-blood-0.0.26}"

BLOOD_REPO="${BLOODSHOT_BLOOD_REPO:-https://github.com/anomalyco/blood.git}"
BT_REPO="${BLOODSHOT_BT_REPO:-patelakash007/Blood-Termux}"

WGPU_URL="${BLOODSHOT_WGPU_URL:-https://github.com/gfx-rs/wgpu-native/releases/download/v29.0.1.1/wgpu-android-aarch64-release.zip}"
WGPU_SHA="721741f1b05a20c1738166bedf7a5efb2ba4b382da689526d3fc33de22bdd573"

say() { printf 'setup-termux: %s\n' "$*"; }
die() { printf 'setup-termux: %s\n' "$*" >&2; exit 1; }
sha_of() { sha256sum "$1" | awk '{ print $1 }'; }

[ "$(uname -m)" = "aarch64" ] || die "this setup is for Termux arm64 (aarch64)"
for tool in clang git curl tar unzip sha256sum awk; do
  command -v "$tool" >/dev/null 2>&1 || die "missing '$tool' — run: pkg install clang git curl tar unzip coreutils"
done

mkdir -p "${TMPDIR:-$HOME/.cache}"
TMP="$(mktemp -d "${TMPDIR:-$HOME/.cache}/bs-setup.XXXXXX")"
trap 'rm -rf "$TMP"' EXIT

# 1. Upstream checkout at the pinned commit.
if [ ! -d "$U/.git" ]; then
  say "fetching upstream Bloodshot ($UPSTREAM_REF)..."
  mkdir -p "$U"
  git -C "$U" init -q
  git -C "$U" remote add origin "$UPSTREAM_REPO" 2>/dev/null || true
else
  git -C "$U" remote get-url origin >/dev/null 2>&1 || git -C "$U" remote add origin "$UPSTREAM_REPO"
fi
if [ "$(git -C "$U" rev-parse HEAD 2>/dev/null || true)" != "$UPSTREAM_REF" ]; then
  say "checking out upstream $UPSTREAM_REF..."
  git -C "$U" fetch --depth 1 origin "$UPSTREAM_REF" 2>/dev/null \
    || git -C "$U" fetch --depth 1 origin "$UPSTREAM_BRANCH"
  git -C "$U" checkout -q --detach "$UPSTREAM_REF" 2>/dev/null \
    || git -C "$U" checkout -q --detach FETCH_HEAD
fi

# 1b. Resolve the Blood version pinned by this upstream checkout.
BLOOD_SHA="$(tr -d '[:space:]' < "$U/scripts/BLOOD_SHA" 2>/dev/null || true)"
[ -n "$BLOOD_SHA" ] || die "upstream checkout has no scripts/BLOOD_SHA"
BLOOD_VER="$(sed -n 's/^VER="\([0-9][^"]*\)".*/\1/p' "$U/scripts/install-toolchain.sh" 2>/dev/null | head -n1)"
if [ -z "$BLOOD_VER" ]; then
  say "resolving Blood version for ${BLOOD_SHA:0:9} from Blood tags..."
  BLOOD_VER="$(git ls-remote --tags "$BLOOD_REPO" 'refs/tags/v*' \
    | awk -v sha="$BLOOD_SHA" '{ ref=$2; sub("refs/tags/","",ref); sub(/\^\{\}$/,"",ref); if ($1==sha && ref ~ /^v[0-9]+\.[0-9]+\.[0-9]+$/) { v=ref; sub(/^v/,"",v); print v } }' \
    | sort -V | tail -n1 || true)"
fi
[ -n "$BLOOD_VER" ] || die "could not resolve Blood version for ${BLOOD_SHA:0:9}"
TC="$U/.toolchain/blood-${BLOOD_VER}-${BLOOD_SHA:0:9}"
say "upstream pins Blood ${BLOOD_VER} (${BLOOD_SHA:0:9})"

# 2. Stage pkg/ and the stock Linux toolchain for that Blood version (upstream installer
#    handles the Linux aarch64 bundle + pkg/ snapshot; the compiler is replaced next).
if [ ! -f "$U/pkg/ui/package.blood" ] || [ ! -x "$TC/bin/blood" ]; then
  say "staging upstream pkg/ and Blood ${BLOOD_VER} toolchain (one-time download)..."
  ( cd "$U" && bash scripts/install-toolchain.sh )
fi
if [ ! -d "$TC" ]; then
  TC="$(ls -d "$U/.toolchain/blood-${BLOOD_VER}-"* 2>/dev/null | head -n1 || true)"
fi
[ -n "$TC" ] && [ -d "$TC" ] || die "upstream install-toolchain.sh did not stage a Blood ${BLOOD_VER} toolchain"

# 3. Matching bionic Blood compiler from patelakash007/Blood-Termux + on-phone std-store seal.
BT_TAG="v${BLOOD_VER}"
BT_BASE="https://github.com/${BT_REPO}/releases/download/${BT_TAG}"
mkdir -p "$TMP/bt"
say "fetching ${BT_REPO} ${BT_TAG} checksums..."
curl -fsSL --retry 3 -o "$TMP/bt/SHA256SUMS.txt" "$BT_BASE/SHA256SUMS.txt" \
  || die "no ${BT_REPO} release ${BT_TAG} (bionic Blood ${BLOOD_VER} not published yet?)"
expected_sha() {
  awk -v n="$1" '{ sub(/\r$/, ""); f=$2; sub(/^\*/, "", f); if (f == n) { print $1; exit } }' "$TMP/bt/SHA256SUMS.txt"
}
BLOOD_BIN_SHA="$(expected_sha blood-android-arm64)"
STD_SRC_NAME="blood-std-src-${BT_TAG}.tar.gz"
BLOOD_STD_SRC_SHA="$(expected_sha "$STD_SRC_NAME")"
[ -n "$BLOOD_BIN_SHA" ] || die "SHA256SUMS.txt has no blood-android-arm64 entry"
[ -n "$BLOOD_STD_SRC_SHA" ] || die "SHA256SUMS.txt has no ${STD_SRC_NAME} entry"

mkdir -p "$TC/bin"
if [ "$(sha_of "$TC/bin/blood" 2>/dev/null || true)" != "$BLOOD_BIN_SHA" ]; then
  say "installing Blood ${BLOOD_VER} bionic compiler..."
  curl -fsSL --retry 3 -o "$TMP/blood-android-arm64" "$BT_BASE/blood-android-arm64"
  [ "$(sha_of "$TMP/blood-android-arm64")" = "$BLOOD_BIN_SHA" ] || die "blood-android-arm64 checksum mismatch"
  install -m 755 "$TMP/blood-android-arm64" "$TC/bin/blood"
fi
if [ ! -f "$TC/bin/.bionic-sealed" ]; then
  say "sealing Blood std-store on-device with Termux clang (takes ~1-2 min)..."
  curl -fsSL --retry 3 -o "$TMP/$STD_SRC_NAME" "$BT_BASE/$STD_SRC_NAME"
  [ "$(sha_of "$TMP/$STD_SRC_NAME")" = "$BLOOD_STD_SRC_SHA" ] || die "blood std-src checksum mismatch"
  mkdir -p "$TMP/std-src"
  tar -xzf "$TMP/$STD_SRC_NAME" -C "$TMP/std-src"
  rm -rf "$TC/bin/std-store.new"
  ( cd "$TMP/std-src" && BLOOD_JOBS="${BLOOD_JOBS:-4}" BLOOD_CC="$(command -v clang)" \
      "$TC/bin/blood" build --std-store "$TC/bin/std-store.new" )
  rm -rf "$TC/bin/std-store"
  mv "$TC/bin/std-store.new" "$TC/bin/std-store"
  touch "$TC/bin/.bionic-sealed"
fi

# 4. Port patches.
bash "$ROOT/scripts/apply-patches.sh" "$U"

# 5. wgpu-native v29.0.1.1 (android-aarch64).
if [ ! -f "$ROOT/deps/wgpu-29/include/webgpu/webgpu.h" ]; then
  say "downloading wgpu-native v29.0.1.1 (android-aarch64)..."
  curl -fsSL --retry 3 -o "$TMP/wgpu.zip" "$WGPU_URL"
  [ "$(sha_of "$TMP/wgpu.zip")" = "$WGPU_SHA" ] || die "wgpu-native checksum mismatch"
  mkdir -p "$ROOT/deps/wgpu-29"
  unzip -q -o "$TMP/wgpu.zip" -d "$ROOT/deps/wgpu-29"
fi

# 6. Vulkan shader-optimizer proxy (optional at build time, used by run-film.sh).
if [ ! -f "$ROOT/android/vkwrap/libvkwrap.so" ]; then
  sh "$ROOT/android/vkwrap/build.sh" || say "warning: could not build libvkwrap.so (GPU tracer needs it; CPU works without)"
fi

say "done. Try:"
say "  bash android/build-film.sh paper_city"
say "  bash android/run-film.sh paper_city --lint --json"
say "  bash android/run-film.sh paper_city --still work/t30s.png --at 30s"
