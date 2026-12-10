#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Build and validate a versioned CAMEL GROOVE release on the user's Linux/WSL2 machine.
# This script does not install dependencies, flash a device, sign, push, or deploy.
# Usage: tools/camelxox_release_check.sh 0.1-beta
set -eu
cd "$(dirname "$0")/.."

V="${1:?usage: tools/camelxox_release_check.sh VERSION (for example 0.1-beta)}"
case "$V" in *[!A-Za-z0-9.-]*|"") echo "invalid version string: $V" >&2; exit 2 ;; esac
TC="${JIELI_TOOLCHAIN:-$HOME/.jieli/toolchain}"
SDK="${AC79_SDK:-$HOME/fw-AC79_AIoT_SDK}"
PY="${PYTHON:-python3}"
PKG="build/x0x-$V.fwsc"

fail() { echo "BLOCKED: $*" >&2; exit 2; }
[ "$(uname -s)" = Linux ] || fail "run inside Linux/WSL2, not Windows PowerShell"
[ "$(uname -m)" = x86_64 ] || fail "expected x86_64 Linux"
"$PY" -c 'import PIL' >/dev/null 2>&1 || fail "$PY cannot import Pillow"
[ -x "$TC/pi32v2/bin/clang" ] || fail "JieLi toolchain not found at $TC (existing installation expected; no installation attempted)"
[ -f "$SDK/cpu/wl82/tools/uboot.boot" ] || fail "AC79 SDK not found at $SDK (existing installation expected; no installation attempted)"

echo "CAMEL GROOVE release validation"
echo "  source: $(pwd)"
echo "  version: $V"
echo "  toolchain: $TC"
echo "  SDK: $SDK"
"$TC/pi32v2/bin/clang" --version 2>/dev/null | head -1 || true
echo "  Python: $("$PY" --version 2>&1)"
echo "  Node: $(node --version 2>/dev/null || echo unavailable)"
echo "  Emscripten: $(emcc --version 2>/dev/null | head -1 || echo unavailable)"

# The target build writes shared, unversioned artifacts. Preserve them first, never discard history.
STAMP="$(date +%Y%m%d-%H%M%S)"
mkdir -p build/pre-release-preserved
SAVE="$(mktemp -d "build/pre-release-preserved/$STAMP-XXXXXX")"
for f in build/x0x.bin build/x0x.elf build/x0x.dis build/x0x.fwsc build/loader/ota.bin "$PKG"; do
    if [ -f "$f" ]; then
        mkdir -p "$SAVE/$(dirname "$f")"
        cp -p "$f" "$SAVE/$f"
    fi
done
echo "  previous target artifacts preserved in: $SAVE"

echo
echo "[1/4] Building fresh target firmware and installable package"
JIELI_TOOLCHAIN="$TC" AC79_SDK="$SDK" "$PY" tools/build.py --release "$V"
[ -s "$PKG" ] || fail "target build did not produce $PKG"
# The installer test reads the canonical path; keep the previous canonical file in SAVE above.
cp -p "$PKG" build/x0x.fwsc
[ -s build/x0x.elf ] && [ -s build/x0x.dis ] || fail "target ELF/disassembly missing"

echo
echo "[2/4] Checking target DSP loop budget"
"$PY" tests/target_budget.py build/x0x.dis

echo
echo "[3/4] Checking installer/package protocol"
"$PY" tests/install_test.py

echo
echo "[4/4] Browser emulator"
if command -v emcc >/dev/null 2>&1 && command -v node >/dev/null 2>&1; then
    sh host/build_host.sh
    "$PY" tests/host/make_test_loops.py build/test_loops
    printf 'wav emu_ref.wav\nwait 500\ntapkey b0\ntapkey w0\ntapkey w8\ntap PLAY\nwait 2960\nwavstop\n' > build/host/emu_ref.x0x
    X0X_VERSION="$V" sh web/emu/build.sh
    build/host/x0x_host build/host/emu_ref.x0x build/host >/dev/null
    node tests/host/emu_test.mjs build/emu/x0x.wasm build/host/emu_ref.wav
    node tests/host/emu_slots_test.mjs build/emu/x0x.wasm build/test_loops/loop1.wav
    mkdir -p "build/emu-$V"
    cp -a build/emu/. "build/emu-$V/"
else
    echo "SKIP: Emscripten and/or Node.js is unavailable; target firmware checks above still apply."
fi

echo
echo "Verified artifact checksums:"
sha256sum "$PKG" build/x0x.bin build/loader/ota.bin
if [ -s "build/emu-$V/x0x.wasm" ]; then sha256sum "build/emu-$V/x0x.wasm"; fi
echo
echo "VALIDATION COMPLETE: no device flash, signing, Git push, or deployment was performed."
echo "Review the build report and resource headroom before any FM-1 installation."
