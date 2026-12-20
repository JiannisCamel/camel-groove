#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Build the X0X host simulator (the whole app on this machine) into build/host/x0x_host.
# Same sources as the firmware, -ffp-contract=off like the device (no fused multiply-add).
set -e
# Hybrid code is unconditional production code from 0.2.65; refuse
# stale X0X_HYBRID_* draft defs (they no longer switch anything).
case "${X0X_HOST_DEFS:-}" in
*X0X_HYBRID*)
    echo "host build: REFUSED: stale X0X_HYBRID_* draft defs in X0X_HOST_DEFS: hybrid code is unconditional from 0.2.65; unset them" >&2; exit 1 ;;
esac
cd "$(dirname "$0")/.."
CC="${CC:-cc}"
mkdir -p build/gen build/host
# Generated headers (build/gen/*.h) are committed in the repository and
# included in full backup archives; when present they are used as-is, so a
# checkout/archive without the binary inputs (Barlow TTFs, 909 WAVs) still
# builds the simulator with the release font. The fallbacks
# below only fire when a header AND its inputs are both absent, and they are
# host-simulator-only: a device build (tools/build.py) never uses them.
HOST_FONT_FLAGS=""
if [ ! -f build/gen/felucca_font.h ]; then
    if [ -z "${X0X_FONTSET:-}" ] && [ ! -f assets/fonts/BarlowSemiCondensed-SemiBold.ttf ]; then
        # No generated header and no Barlow TTFs: use the bundled Terminus
        # bitmap face for host-only simulation.
        export X0X_FONTSET=terminus
        echo "host: no font header or Barlow TTFs; using bundled Terminus font (simulator only)"
    fi
    python3 tools/gen_font.py build/gen/felucca_font.h >/dev/null
elif [ -z "${X0X_FONTSET:-}" ] && [ -f assets/fonts/BarlowSemiCondensed-SemiBold.ttf ] && grep -q 'font set terminus' build/gen/felucca_font.h; then
    # A Terminus fallback header left over from an earlier source-only run,
    # but the release inputs are back: regenerate the release font.
    python3 tools/gen_font.py build/gen/felucca_font.h >/dev/null
    echo "host: regenerated release font header (Barlow TTFs present again)"
fi
if grep -q 'font set terminus' build/gen/felucca_font.h; then
    HOST_FONT_FLAGS="-DX0X_HOST_FONT_FALLBACK"
fi
# The active app links only the nonlinear tables, not the legacy 909 sample
# engine, so the tables can be generated without the 909 WAV inputs.
[ -f build/gen/x0x_drum_tables.h ] || python3 tools/gen_drum_samples.py --tables-only build/gen/x0x_drum_samples.h >/dev/null
python3 tools/gen_words.py firmware/words.tsv web/words build/gen/ann_words.h >/dev/null
U="firmware/src/dsp/shared_tables.c firmware/src/dsp/drum808.c firmware/src/dsp/bass303.c firmware/src/dsp/synth3.c firmware/src/dsp/synthva.c firmware/src/dsp/synthfm.c firmware/src/dsp/pluck.c firmware/src/dsp/kompania.c firmware/src/dsp/oneshot.c
   firmware/src/dsp/fxbus.c firmware/src/dsp/master.c firmware/src/seq/sequencer.c firmware/src/seq/tb3po.c
   firmware/src/seq/pattern.c firmware/src/seq/motion.c firmware/src/app/engine.c"
# shellcheck disable=SC2086
$CC -O2 -ffp-contract=off -std=c99 -D_DEFAULT_SOURCE -Wall -Wextra -Wno-unused-function -Wno-unused-parameter \
    -DX0X_HOST -DX0X_SHARED_TABLES_EXTERNAL ${HOST_FONT_FLAGS:-} ${X0X_HOST_DEFS:-} -Ifirmware/src -Ifirmware/src/dsp -Ibuild/gen -o ${X0X_HOST_OUT:-build/host/x0x_host} host/x0x_host.c $U -lm
echo "host: build/host/x0x_host"
