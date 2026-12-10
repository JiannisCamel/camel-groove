#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Install the official Emscripten SDK in the user's home directory for browser-emulator builds.
# This is separate from the JieLi/AC79 firmware toolchain and does not modify shell startup files.
set -eu

DEST="${EMSDK_DIR:-$HOME/emsdk}"
usage() {
    cat <<USAGE
Usage: tools/setup_emsdk.sh [--check]

  (no option)  Clone the official emsdk if needed, install/activate latest,
               and verify emcc + Node.js in this shell.
  --check      Check the current PATH / $DEST without downloading anything.

Override the install location with EMSDK_DIR=/path/to/emsdk.
After installation, activate it in each WSL terminal with:
  . "$DEST/emsdk_env.sh"
USAGE
}

case "${1:-}" in
    --help|-h) usage; exit 0 ;;
    --check) CHECK_ONLY=1 ;;
    "") CHECK_ONLY=0 ;;
    *) usage >&2; exit 2 ;;
esac

if [ -f "$DEST/emsdk_env.sh" ]; then
    # Load an existing local SDK for this process only; no shell startup files are changed.
    . "$DEST/emsdk_env.sh"
fi

if command -v emcc >/dev/null 2>&1 && command -v node >/dev/null 2>&1; then
    echo "Emscripten: $(emcc --version | head -1)"
    echo "Node.js: $(node --version)"
    if [ "$CHECK_ONLY" -eq 1 ]; then exit 0; fi
    echo "The web toolchain is already available; no installation was needed."
    exit 0
fi

if [ "$CHECK_ONLY" -eq 1 ]; then
    echo "Emscripten (emcc) and/or Node.js are not available in this shell." >&2
    exit 1
fi

command -v git >/dev/null 2>&1 || { echo "git is required to obtain the official emsdk." >&2; exit 1; }
command -v python3 >/dev/null 2>&1 || { echo "python3 is required by emsdk." >&2; exit 1; }

if [ -e "$DEST" ]; then
    if [ ! -d "$DEST" ] || [ ! -x "$DEST/emsdk" ] || [ ! -d "$DEST/.git" ]; then
        echo "Refusing to overwrite the existing non-emsdk path: $DEST" >&2
        exit 1
    fi
else
    git clone https://github.com/emscripten-core/emsdk.git "$DEST"
fi

cd "$DEST"
./emsdk install latest
./emsdk activate latest
. ./emsdk_env.sh

command -v emcc >/dev/null 2>&1 || { echo "emcc was not placed on PATH by emsdk." >&2; exit 1; }
command -v node >/dev/null 2>&1 || { echo "Node.js was not placed on PATH by emsdk." >&2; exit 1; }
echo "Emscripten: $(emcc --version | head -1)"
echo "Node.js: $(node --version)"
echo "Installed in: $DEST"
echo "For each new WSL terminal, run: . \"$DEST/emsdk_env.sh\""
