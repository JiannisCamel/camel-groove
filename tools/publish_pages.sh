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
# make_pages.py fail-closes on any version mismatch (package identity, wasm version string,
# visible emulator version, manuals, what's-new), so a stale build cannot be relabelled.
X0X_VERSION="$V" sh web/emu/build.sh
[ -s build/emu/x0x.wasm ] || { echo "browser emulator build did not produce build/emu/x0x.wasm" >&2; exit 1; }
python3 tools/make_pages.py "$PKG" "$V" "$OUT"
# Manual PDFs are generated here, from this site's manual HTML, never copied from an
# older build. WeasyPrint must be available: CAMEL_PDF_PYTHON, else python3, else a
# sibling .venv-pdf (the working tree's PDF venv). No WeasyPrint = no bundle (fail-closed),
# because the manual selector links the PDFs.
PDF_PY=""
for cand in "${CAMEL_PDF_PYTHON:-}" python3 ../.venv-pdf/bin/python; do
    [ -n "$cand" ] || continue
    if "$cand" -c 'import weasyprint' >/dev/null 2>&1; then PDF_PY="$cand"; break; fi
done
[ -n "$PDF_PY" ] || {
    echo "WeasyPrint is required for the manual PDFs: install it, or set CAMEL_PDF_PYTHON" >&2
    echo "to a python that has it. The bundle is NOT ready without the PDFs it links." >&2
    exit 1
}
"$PDF_PY" tools/make_pdfs.py "$OUT" "$V"
# Local links, PDFs, versions and junk, checked offline before anyone deploys this.
python3 tools/check_site_links.py "$OUT" "$V"
[ -s "$OUT/index.html" ] && [ -s "$OUT/firmware/camel-groove-$V.fwsc" ] && [ -s "$OUT/emu/x0x.wasm" ] \
    && [ -s "$OUT/manual/en/CAMEL-GROOVE_English_Beta_User_Guide.pdf" ] \
    && [ -s "$OUT/manual/el/CAMEL-GROOVE_Greek_Beta_User_Guide.pdf" ] || {
    echo "publication output is incomplete: $OUT" >&2
    exit 1
}
printf '\nLocal publication bundle ready: %s\n' "$OUT"
printf 'No Git push or Netlify deployment was performed.\n'
printf 'After reviewing the output, create a Netlify draft deploy with:\n  netlify deploy --dir="%s"\n' "$OUT"
