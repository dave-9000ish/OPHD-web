#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
BIN="$SCRIPT_DIR/.build/Linux/x86_64/Release/appOPHD/ophd"

if [[ ! -x "$BIN" ]]; then
    echo "OutpostHD Release binary not found at: $BIN" >&2
    echo "Build it first with:" >&2
    echo "  make -C \"$SCRIPT_DIR\" --jobs \"$(nproc)\" Toolchain=gcc CONFIG=Release ophd" >&2
    exit 1
fi

cd "$SCRIPT_DIR"
exec "$BIN" "$@"
