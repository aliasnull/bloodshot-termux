#!/bin/sh
# Build a Bloodshot film for android-arm64 (Termux, bionic) using the local toolchain.
# usage: android/build-film.sh <short-name> [entry] [output]
set -eu
PROJ="${BLOODSHOT_PROJECT:-$(cd "$(dirname "$0")/.." && pwd)}"
U="$PROJ/upstream"
TC="${BLOODSHOT_TOOLCHAIN_DIR:-}"
if [ -z "$TC" ] && [ -f "$U/scripts/BLOOD_SHA" ]; then
  BSHA="$(tr -d '[:space:]' < "$U/scripts/BLOOD_SHA")"
  TC="$(ls -d "$U/.toolchain/blood-"*"-${BSHA:0:9}" 2>/dev/null | sort -V | tail -n1 || true)"
fi
if [ -z "$TC" ]; then
  TC="$(ls -d "$U/.toolchain/blood-"* 2>/dev/null | sort -V | tail -n1 || true)"
fi
[ -n "$TC" ] || { echo "build-film.sh: no toolchain under $U/.toolchain (run scripts/setup-termux.sh)" >&2; exit 1; }
export BLOOD_STD_STORE="${BLOOD_STD_STORE:-$TC/bin/std-store}"
export BLOOD_CC="${BLOOD_CC:-$PROJ/android/cc-wrap}"
name="${1:?usage: build-film.sh <short-name> [entry] [output]}"
entry="${2:-bloodshot.${name}.main}"
out="${3:-target/${name}}"
# Films authored under android/films/<name>/ are copied into the Blood package tree
# because the compiler only reads regular files inside the package (no symlinks).
if [ -d "$PROJ/android/films/$name" ]; then
  mkdir -p "$U/src/examples/studies/$name"
  rm -f "$U/src/examples/studies/$name"/*.blood
  cp -f "$PROJ/android/films/$name"/*.blood "$U/src/examples/studies/$name/"
fi
cd "$U"
exec "$TC/bin/blood" build --target android-arm64 "$entry" -o "$out"
