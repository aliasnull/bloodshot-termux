#!/usr/bin/env bash
# Apply the Termux/Bionic port patches to an upstream Bloodshot checkout (idempotent).
# usage: scripts/apply-patches.sh [upstream-dir]
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
U="${1:-$ROOT/upstream}"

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
