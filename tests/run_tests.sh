#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# X0X host tests: the maths, the sequencer + TB-3PO (against the pinned schwung-tb3po excerpt), each engine
# against its reference implementation, and the whole firmware app in the simulator
# (tests/scenarios/*.x0x: UI, patterns, persistence, MIDI clock), with screenshots and
# audio in build/scenarios/. Needs the reference sources (see tests/host/run_*.sh).
#   tests/run_tests.sh
set -u
cd "$(dirname "$0")/.."
CC="${CC:-cc}"
# Prefer the pinned reference checkouts bundled with this working tree.
NINEW9_DIR="${NINEW9_DIR:-build/refs/schwung-9W9}"
EIGHTW8_DIR="${EIGHTW8_DIR:-build/refs/schwung-8W8}"
SCHWUNG303="${SCHWUNG303:-build/refs/schwung-303}"
export NINEW9_DIR EIGHTW8_DIR SCHWUNG303
FAIL=0
OUT=build/host
mkdir -p "$OUT" build/scenarios
run() {
    name="$1"; shift
    if "$@" > "$OUT/$name.log" 2>&1; then
        echo "  ok   $name"
    else
        echo "  FAIL $name (see $OUT/$name.log)"
        tail -15 "$OUT/$name.log" | sed 's/^/       /'
        FAIL=1
    fi
}
W="-O2 -ffp-contract=off -Wall -Wextra -Wdouble-promotion -Werror"
run fastmath sh -c "$CC -O2 -ffp-contract=off -Wall -Wextra -Werror -o $OUT/fastmath_test tests/host/fastmath_test.c -lm && $OUT/fastmath_test"   # its reference is double on purpose
run site-output-safety python3 tests/test_make_pages_safety.py
run emsdk-setup-syntax sh -n tools/setup_emsdk.sh
TB3PO_REF="${TB3PO_REF:-tests/refs/schwung_tb3po_generator_reference.c}"
seq_test() {
    if [ -f "$TB3PO_REF" ]; then
        ref="$(cd "$(dirname "$TB3PO_REF")" && pwd)/$(basename "$TB3PO_REF")"
        $CC -O2 -ffp-contract=off -Wall -Wextra "-DREF_TB3PO=\"$ref\"" -Ifirmware/src -o $OUT/seq_test tests/host/seq_test.c \
            firmware/src/seq/sequencer.c firmware/src/seq/tb3po.c firmware/src/seq/pattern.c || return 1
    else
        echo "(no schwung-tb3po reference at $TB3PO_REF: the TB-3PO comparison is skipped)"
        $CC -O2 -ffp-contract=off -Wall -Wextra -Ifirmware/src -o $OUT/seq_test tests/host/seq_test.c \
            firmware/src/seq/sequencer.c firmware/src/seq/tb3po.c firmware/src/seq/pattern.c || return 1
    fi
    $OUT/seq_test
}
run sequencer seq_test
run pattern-generator sh -c "$CC -std=c99 -O2 -Wall -Wextra -Werror -Ifirmware/src -o $OUT/pattern_generator_test tests/host/pattern_generator_test.c firmware/src/seq/pattern.c firmware/src/seq/tb3po.c && $OUT/pattern_generator_test"
run drum-pattern-generator sh -c "$CC -std=c99 -O2 -Wall -Wextra -Werror -Ifirmware/src -o $OUT/drum_pattern_generator_test tests/host/drum_pattern_generator_test.c firmware/src/seq/pattern.c firmware/src/seq/tb3po.c && $OUT/drum_pattern_generator_test"
run synthva sh -c "$CC -std=c99 -O2 -Wall -Wextra -Werror -I. -Ifirmware/src/dsp -o $OUT/synthva_test tests/host/synthva_test.c firmware/src/dsp/synthva.c && $OUT/synthva_test"
run synthfm sh -c "$CC -std=c99 -O2 -Wall -Wextra -Werror -I. -Ifirmware/src/dsp -o $OUT/synthfm_test tests/host/synthfm_test.c firmware/src/dsp/synthfm.c && $OUT/synthfm_test"
run pluck sh -c "$CC -std=c99 -O2 -ffp-contract=off -Wall -Wextra -Werror -I. -Ifirmware/src/dsp -o $OUT/pluck_test tests/host/pluck_test.c firmware/src/dsp/pluck.c -lm && $OUT/pluck_test"
run kompania sh -c "$CC -std=c99 -O2 -ffp-contract=off -Wall -Wextra -Werror -I. -Ifirmware/src/dsp -o $OUT/kompania_test tests/host/kompania_test.c firmware/src/dsp/kompania.c -lm && $OUT/kompania_test"
run synth-pair sh -c "$CC -std=c99 -O2 -Wall -Wextra -Werror -I. -Ifirmware/src/dsp -o $OUT/synth_pair_test tests/host/synth_pair_test.c firmware/src/dsp/synthva.c firmware/src/dsp/synthfm.c -lm && $OUT/synth_pair_test"
run synth-preset-bank sh -c "$CC -std=c99 -O2 -Wall -Wextra -Werror -I. -Ifirmware/src/dsp -o $OUT/synth_preset_bank_test tests/host/synth_preset_bank_test.c firmware/src/dsp/synthva.c firmware/src/dsp/synthfm.c -lm && $OUT/synth_preset_bank_test"
run synth-independence sh -c "$CC -std=c99 -O2 -Wall -Wextra -Werror -I. -Ifirmware/src/dsp -o $OUT/synth_independence_test tests/host/synth_independence_test.c firmware/src/dsp/synthva.c firmware/src/dsp/synthfm.c -lm && $OUT/synth_independence_test"
run encoder sh -c "$CC -O2 -w -Ifirmware/hal -o $OUT/encoder_test tests/host/encoder_test.c && $OUT/encoder_test"
run bass303_lite sh -c "$CC -std=c99 -O2 -ffp-contract=off -w -Ifirmware/src/dsp -Ifirmware/src -o $OUT/bass303_lite_test tests/host/bass303_lite_test.c firmware/src/dsp/bass303.c -lm && $OUT/bass303_lite_test"
run uac sh -c "$CC -O2 -w -Ifirmware/src -Ifirmware/hal -o $OUT/uac_test tests/host/uac_test.c -lm && $OUT/uac_test"
run trs sh -c "$CC -O2 -w -Ifirmware/src -Ifirmware/hal -o $OUT/trs_test tests/host/trs_test.c && $OUT/trs_test"
run usb-midi-out sh -c "$CC -O2 -w -ffunction-sections -fdata-sections -Wl,--gc-sections -Ifirmware/src -Ifirmware/hal -o $OUT/usb_midi_out_test tests/host/usb_midi_out_test.c && $OUT/usb_midi_out_test"
run undo sh -c "$CC -O2 -Wall -Wextra -Wno-unused-function -o $OUT/undo_test tests/host/undo_test.c && $OUT/undo_test"
run lz sh -c "$CC $W -o $OUT/lz_test tests/host/lz_test.c && $OUT/lz_test"
run mirror sh -c "$CC -std=c99 -O2 -Wall -Wextra -Werror -o $OUT/mirror_test tests/host/mirror_test.c && $OUT/mirror_test"   # screen mirroring (mirror.c) vs a reference viewer
run motion sh -c "$CC $W -o $OUT/motion_test tests/host/motion_test.c firmware/src/seq/motion.c && $OUT/motion_test"
# the drum tables the DSP tests below include (build/gen, as the host build makes them): a fresh checkout has none yet
[ -f build/gen/x0x_drum_tables.h ] || { mkdir -p build/gen && python3 tools/gen_drum_samples.py build/gen/x0x_drum_samples.h >/dev/null; }
run drum-pan sh -c "$CC -O2 -ffp-contract=off -w -Ifirmware/src/dsp -Ifirmware/src -Ibuild/gen -o $OUT/drum_pan_test tests/host/drum_pan_test.c firmware/src/dsp/drum909.c firmware/src/dsp/drum808.c -lm && $OUT/drum_pan_test"
# the 303, 909 and 808 bit for bit as their golden renders (tests/host/dsp_hash.golden): a speed-up changes no sample
run dsp-hash sh -c "$CC $W -Ifirmware/src/dsp -Ifirmware/src -Ibuild/gen -o $OUT/dsp_hash_test tests/host/dsp_hash_test.c firmware/src/dsp/bass303.c firmware/src/dsp/drum909.c firmware/src/dsp/drum808.c -lm && $OUT/dsp_hash_test tests/host/dsp_hash.golden"
run drum808-bank sh -c "$CC $W -Ifirmware/src/dsp -Ifirmware/src -Ibuild/gen -o $OUT/drum808_bank_test tests/host/drum808_bank_test.c && $OUT/drum808_bank_test"
run stereo sh -c "$CC -O2 -ffp-contract=off -w -Ifirmware/src/dsp -Ifirmware/src -Ibuild/gen -o $OUT/stereo_test tests/host/stereo_test.c firmware/src/dsp/master.c firmware/src/dsp/fxbus.c -lm && $OUT/stereo_test"
run reverb sh -c "$CC $W -Wno-double-promotion -Ifirmware/src/dsp -Ifirmware/src -Ibuild/gen -o $OUT/reverb_test tests/host/reverb_test.c -lm && $OUT/reverb_test"
run master sh -c "$CC $W -Wno-double-promotion -o $OUT/master_test tests/host/master_test.c firmware/src/dsp/master.c -lm && $OUT/master_test"
for t in drum909 drum808 bass303 breaks; do
    case "$t" in
        drum909) [ -f "$NINEW9_DIR/src/dsp/er99_engine.c" ] || { echo "  skip drum909 (missing 9W9 reference; set NINEW9_DIR)"; continue; } ;;
        drum808) [ -f "$EIGHTW8_DIR/src/dsp/sc808_engine.cpp" ] || { echo "  skip drum808 (missing 8W8 reference; set EIGHTW8_DIR)"; continue; } ;;
        bass303) [ -f "$SCHWUNG303/src/dsp/open303/rosic_Open303.cpp" ] || { echo "  skip bass303 (missing schwung-303 reference; set SCHWUNG303)"; continue; } ;;
    esac
    [ -f "tests/host/run_$t.sh" ] && run "$t" sh "tests/host/run_$t.sh"
done
run storage sh -c "$CC -O2 -o $OUT/storage_test tests/storage_test.c && $OUT/storage_test"
run flash-ok sh -c "$CC -std=c99 -Wall -Wextra -Werror -o $OUT/flash_ok_test tests/host/flash_ok_test.c && $OUT/flash_ok_test"   # firmware/hal/fm1_flash_ok.h: the flash parts the storage may use
# backup and restore over USB (firmware/src/backup.c) on storage.c over a simulated flash: the stream's frames, a
# restore refused, cut or damaged changing nothing, SEL restoring it all, a power cut at each write: the old project
# or the new, whole. Then tools/x0x_backup.py against a simulated X0X, on that image
run backup sh -c "$CC -std=c99 -Wall -Wextra -Werror -Wno-unused-function -O2 -o $OUT/backup_test tests/backup_test.c && $OUT/backup_test $OUT/backup.x0b"
run x0x-backup python3 tests/x0x_backup_test.py $OUT/backup.x0b
# the web backup page (web/backup/index.html): the same bytes as x0x_backup.py's on that conversation, replayed;
# then a simulated X0X: a backup and a restore byte for byte, STOP FIRST, HOME, a damaged or another firmware's file
# not sent
if command -v node >/dev/null 2>&1; then
    run backup-page sh -c "python3 tests/x0x_backup_record.py $OUT/backup.x0b $OUT/backup_transcript.json && \
        node tests/host/backup_page_test.mjs $OUT/backup_transcript.json"
    # the web installer's handshake (web/fm1ota.js): an X0X that answers M-UPGRADE 3.11's query short and its whole
    # identity to the one with 01, older builds, M-VAVE's firmware, the loader
    run installer-hs node tests/host/installer_hs_test.mjs
fi

# Browser emulator: project transfer integrity and non-destructive first visit.
if command -v node >/dev/null 2>&1; then
    run emu-project-transfer node tests/host/emu_project_transfer_test.mjs
    run emu-first-visit node tests/host/emu_first_visit_test.mjs
fi

# the M-UPGRADE handshake (firmware/src/ota.c): a release's identity cut to NAME_ and three digits for the plain
# query (M-UPGRADE 3.11), the whole one for the query with body 01; a dev build's; the update loader's, whole
for m in long short loader; do
    case $m in long) f="" ;; short) f="-DTEST_ID='\"FM-1_900\"'" ;; loader) f="-DFELUCCA_LOADER=1" ;; esac
    run "ota-hs-$m" sh -c "$CC -std=c11 -O1 -Wall -Wextra -Werror -Wno-unused-function $f -o $OUT/ota_hs_$m tests/ota_hs_test.c && $OUT/ota_hs_$m"
done
# the update path, against the firmware package (Felucca's tests; needs ./build.sh)
if [ -f build/x0x.fwsc ]; then
    run ota-entry sh -c "$CC -o $OUT/ota_test tests/ota_test.c && $OUT/ota_test build/x0x.fwsc"
    if [ -z "${AC79_SDK:-}" ]; then
        echo "  skip update-loader (needs AC79_SDK, as the build)"
    else
    run update-loader sh -c "head -c 200000 build/x0x.bin > $OUT/old_app.bin && \
        python3 tools/fm1pkg_make.py $OUT/old_app.bin build/loader/ota.bin $OUT/old.fwsc >/dev/null && \
        $CC -o $OUT/ldr_test tests/ldr_test.c && $OUT/ldr_test $OUT/old.fwsc build/x0x.fwsc"
    fi
    run installer python3 tests/install_test.py
else
    echo "  skip update-path tests (no build/x0x.fwsc: run ./build.sh)"
fi
# Target-side DSP loop cost: only trust a disassembly newer than all firmware sources.
if [ -f build/x0x.dis ]; then
    if find firmware/src -type f \( -name '*.c' -o -name '*.h' -o -name '*.S' \) -newer build/x0x.dis -print -quit | grep -q .; then
        echo "  skip target-budget (build/x0x.dis is older than firmware sources; run ./build.sh)"
    else
        run target-budget python3 tests/target_budget.py build/x0x.dis
    fi
else
    echo "  skip target-budget (no build/x0x.dis: run ./build.sh)"
fi
run upload-images sh -c "python3 tests/host/make_test_loops.py build/test_loops && \
    python3 tools/upload_breaks.py --dry-run build/test_upload build/test_loops/loop*.wav"
command -v node >/dev/null 2>&1 && run breaks-web node web/test_breaks.mjs   # the browser uploader: upload_breaks.py's bytes
run host-build sh host/build_host.sh
# the MIDI CC map (engine.c): the drum voices' pots by name, every CC its pot's own (or an alias), a value out and
# back in unchanged (after the host build: the engine needs its generated tables)
ENG_U="$(echo firmware/src/dsp/shared_tables.c firmware/src/dsp/drum808.c firmware/src/dsp/bass303.c firmware/src/dsp/breaks.c \
    firmware/src/dsp/fxbus.c firmware/src/dsp/master.c firmware/src/seq/sequencer.c firmware/src/seq/tb3po.c \
    firmware/src/seq/pattern.c firmware/src/seq/motion.c firmware/src/dsp/synthva.c firmware/src/dsp/synthfm.c firmware/src/dsp/pluck.c firmware/src/dsp/kompania.c firmware/src/app/engine.c)"
run midicc sh -c "$CC -O2 -ffp-contract=off -std=c99 -Wall -Wextra -Wno-unused-function -Wno-unused-parameter -DX0X_HOST -DX0X_SHARED_TABLES_EXTERNAL \
    -Ifirmware/src -Ifirmware/src/dsp -Ibuild/gen -o $OUT/midicc_test tests/host/midicc_test.c $ENG_U -lm && $OUT/midicc_test"
if command -v emcc >/dev/null 2>&1 && command -v node >/dev/null 2>&1; then   # the browser build, when it can be built
    printf 'wav emu_ref.wav\nwait 500\ntapkey b0\ntapkey w0\ntapkey w8\ntap PLAY\nwait 2960\nwavstop\n' > build/host/emu_ref.x0x
    run emu sh -c "sh web/emu/build.sh >/dev/null 2>&1 && build/host/x0x_host build/host/emu_ref.x0x build/host >/dev/null && \
        node tests/host/emu_test.mjs build/emu/x0x.wasm build/host/emu_ref.wav"
    run emu-slots node tests/host/emu_slots_test.mjs build/emu/x0x.wasm build/test_loops/loop1.wav
fi
# the legacy-format fixtures are binary store images, so they are committed as
# base64 text (tests/fixtures/*.bin.b64) and decoded here when the .bin is missing
for b in v1_store v0102_store; do
    if [ ! -f "tests/fixtures/$b.bin" ] && [ -f "tests/fixtures/$b.bin.b64" ]; then
        python3 -c "import base64; open('tests/fixtures/$b.bin','wb').write(base64.b64decode(open('tests/fixtures/$b.bin.b64').read()))"
    fi
done
for s in tests/scenarios/*.x0x; do
    n=$(basename "$s" .x0x)
    mkdir -p "build/scenarios/$n"
    run "scenario-$n" build/host/x0x_host "$s" "build/scenarios/$n"
done
[ $FAIL -eq 0 ] && echo "all tests passed" || echo "TESTS FAILED"
exit $FAIL
