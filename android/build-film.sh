#!/bin/sh
# Build a Bloodshot film for android-arm64 (Termux, bionic) using the local toolchain.
# usage: android/build-film.sh <short-name> [entry] [output]
set -eu
PROJ="${BLOODSHOT_PROJECT:-$(cd "$(dirname "$0")/.." && pwd)}"
U="$PROJ/upstream"
TC="$U/.toolchain/blood-0.0.26-5e39bf1df"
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
