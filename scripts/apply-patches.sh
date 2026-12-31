#!/usr/bin/env bash
# Apply the Termux/Bionic port patches to an upstream Bloodshot checkout (idempotent).
# usage: scripts/apply-patches.sh [upstream-dir]
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
U="${1:-$ROOT/upstream}"

# A patch under pkg/ needs the staged Blood package snapshot. On a fresh checkout (CI)
# pkg/ does not exist yet: fetch just pkg/ui/package.blood from Blood at the upstream
# checkout's pinned BLOOD_SHA. On a phone, setup-termux.sh has already staged pkg/.
if [ ! -f "$U/pkg/ui/package.blood" ] && [ -f "$U/scripts/BLOOD_SHA" ]; then
  BLOOD_SHA="$(tr -d '[:space:]' < "$U/scripts/BLOOD_SHA")"
  echo "staging pkg/ui/package.blood from anomalyco/blood@${BLOOD_SHA:0:9}..."
  TMPP="$(mktemp -d "${TMPDIR:-/tmp}/bs-pkg.XXXXXX")"
  curl -fsSL --retry 3 "https://github.com/anomalyco/blood/archive/${BLOOD_SHA}.tar.gz" -o "$TMPP/blood.tar.gz"
  tar -xzf "$TMPP/blood.tar.gz" -C "$TMPP" "blood-${BLOOD_SHA}/pkg/ui/package.blood"
  mkdir -p "$U/pkg/ui"
  cp "$TMPP/blood-${BLOOD_SHA}/pkg/ui/package.blood" "$U/pkg/ui/package.blood"
  rm -rf "$TMPP"
fi

for p in "$ROOT"/patches/*.patch; do
  name="$(basename "$p")"
  if git -C "$U" apply --reverse --check "$p" >/dev/null 2>&1; then
    echo "already applied: $name"
  elif git -C "$U" apply --check "$p" >/dev/null 2>&1; then
    git -C "$U" apply "$p"
    echo "applied: $name"
  else
    echo "apply-patches: $name does not apply cleanly to $U" >&2
    exit 1
  fi
done
