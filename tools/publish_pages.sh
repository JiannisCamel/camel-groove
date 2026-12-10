#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Build a local CAMEL GROOVE static release site for Netlify review.
# This script NEVER pushes to GitHub Pages and NEVER deploys to production.
#   tools/publish_pages.sh VERSION [OUTPUT_DIR]
# After review, create a Netlify draft deploy manually with:
#   netlify deploy --dir=OUTPUT_DIR
set -eu
cd "$(dirname "$0")/.."
V="${1:?usage: tools/publish_pages.sh VERSION [OUTPUT_DIR]}"
OUT="${2:-build/pages}"
PKG="build/x0x-$V.fwsc"
[ -f "$PKG" ] || { echo "no $PKG: run ./build.sh --release $V first" >&2; exit 1; }
command -v emcc >/dev/null 2>&1 || { echo "emcc is required; install/activate Emscripten before building the browser emulator" >&2; exit 1; }
# Build the matching browser emulator, then assemble the static site around this exact package.
X0X_VERSION="$V" sh web/emu/build.sh
[ -s build/emu/x0x.wasm ] || { echo "browser emulator build did not produce build/emu/x0x.wasm" >&2; exit 1; }
python3 tools/make_pages.py "$PKG" "$V" "$OUT"
[ -s "$OUT/index.html" ] && [ -s "$OUT/firmware/x0x-$V.fwsc" ] && [ -s "$OUT/emu/x0x.wasm" ] || {
    echo "publication output is incomplete: $OUT" >&2
    exit 1
}
printf '\nLocal publication bundle ready: %s\n' "$OUT"
printf 'No Git push or Netlify deployment was performed.\n'
printf 'After reviewing the output, create a Netlify draft deploy with:\n  netlify deploy --dir="%s"\n' "$OUT"
