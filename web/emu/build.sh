#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# X0X in the browser: the host simulator compiled to WebAssembly (Emscripten), plus its page.
#   [X0X_VERSION=0.2.30-beta] web/emu/build.sh
#     ->  build/emu/{index.html, worklet.js, words.js, audio-visual.js,
#   project-transfer.js, fm1-blue.webp, x0x.wasm}
#   X0X_VERSION defaults to DEV when unset; release/draft builds set it
#   explicitly (the version string is baked into the WASM). A reader/
#   directory is added too when ../fm1-reader/web is present (below).
# Same sources and flags as host/build_host.sh (-ffp-contract=off, like the device).
set -e
# Hybrid code is unconditional production code from 0.2.65; the old
# X0X_HYBRID_* draft defs no longer exist. Refuse them loudly so a
# stale environment cannot silently mean something else.
case "${X0X_EXTRA_DEFS:-}" in
*X0X_HYBRID*)
    echo "emu build: REFUSED: stale X0X_HYBRID_* draft defs in X0X_EXTRA_DEFS: hybrid code is unconditional from 0.2.65; unset them" >&2; exit 1 ;;
esac
cd "$(dirname "$0")/../.."
mkdir -p build/gen build/emu
[ -f build/gen/felucca_font.h ] || python3 tools/gen_font.py build/gen/felucca_font.h >/dev/null
[ -f build/gen/x0x_drum_samples.h ] || python3 tools/gen_drum_samples.py build/gen/x0x_drum_samples.h >/dev/null
python3 tools/gen_words.py firmware/words.tsv web/words build/gen/ann_words.h >/dev/null
U="firmware/src/dsp/shared_tables.c firmware/src/dsp/drum808.c firmware/src/dsp/bass303.c firmware/src/dsp/synth3.c
   firmware/src/dsp/synthva.c firmware/src/dsp/synthfm.c firmware/src/dsp/pluck.c firmware/src/dsp/kompania.c firmware/src/dsp/oneshot.c firmware/src/dsp/fxbus.c firmware/src/dsp/master.c firmware/src/seq/sequencer.c firmware/src/seq/tb3po.c
   firmware/src/seq/pattern.c firmware/src/seq/motion.c firmware/src/app/engine.c"
# shellcheck disable=SC2086
emcc -O2 -ffp-contract=off -std=gnu99 -Wall -Wno-unused-function -Wno-unused-parameter -Wno-unused-variable \
    -DX0X_HOST -DX0X_SHARED_TABLES_EXTERNAL -DX0X_WEB ${X0X_EXTRA_DEFS:-} "-DX0X_VERSION=\"$(printf %s "${X0X_VERSION:-DEV}" | tr a-z A-Z)\"" -Ifirmware/src -Ifirmware/src/dsp -Ibuild/gen \
    --no-entry -sSTANDALONE_WASM -sSTACK_SIZE=1048576 -sINITIAL_MEMORY=33554432 -sFILESYSTEM=0 \
    -o build/emu/x0x.wasm web/emu/x0x_web.c $U
cp web/emu/worklet.js web/emu/export.js web/emu/words.js web/emu/audio-visual.js web/emu/project-transfer.js web/emu/midi-sync.js web/emu/fm1-blue.webp web/emu/manifest.webmanifest web/emu/apple-touch-icon.png web/emu/icon-192.png web/emu/icon-512.png web/emu/icon-maskable-512.png web/emu/favicon-camel-groove-v2.png web/emu/apple-touch-icon-camel-groove-v2.png web/emu/icon-192-camel-groove-v2.png web/emu/icon-512-camel-groove-v2.png web/emu/icon-maskable-512-camel-groove-v2.png build/emu/
# the visible version on the page is the same X0X_VERSION baked into the wasm above
sed "s/__VERSION__/${X0X_VERSION:-DEV}/g" web/emu/index.html > build/emu/index.html
# the PWA service worker cache name carries the same version, so a new
# release drops the old emulator shell cache on activate
sed "s/__VERSION__/${X0X_VERSION:-DEV}/g" web/emu/sw.js > build/emu/sw.js
# the screen reader's voice (the "This page's voice" choice): fm1-reader's tts.js and eSpeak NG, beside X0X
R=../fm1-reader/web
if [ -f "$R/tts.js" ]; then
    rm -rf build/emu/reader && mkdir -p build/emu/reader
    cp "$R/tts.js" "$R/tts_worker.js" build/emu/reader/
    cp -R "$R/espeak" build/emu/reader/espeak
    tail -n +4 web/emu/words.js > build/emu/.words_check
    tail -n +2 "$R/words.js" | cmp -s - build/emu/.words_check || \
        echo "note: web/emu/words.js differs from $R/words.js: copy it again (keep its first three lines)"
    rm -f build/emu/.words_check
else
    echo "note: no $R: the emulator is built without the page's voice (the screen reader still works)"
fi
echo "emu: build/emu ($(wc -c < build/emu/x0x.wasm) B wasm)"
