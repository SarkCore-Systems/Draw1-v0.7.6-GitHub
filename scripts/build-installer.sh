#!/usr/bin/env bash
# Draw1 - build the Windows installer on Linux (cross-packaging).
#   ./scripts/build-installer.sh <folder containing Draw1.exe> [output-folder]
# Needs: nsis (sudo apt install nsis)
set -euo pipefail
cd "$(dirname "$0")/.."
SRC="${1:?give the folder that contains Draw1.exe}"
OUT_DIR="${2:-dist}"
VERSION="$(tr -d '\r\n' < VERSION)"
[[ -f "$SRC/Draw1.exe" ]] || { echo "No Draw1.exe in $SRC"; exit 1; }
mkdir -p "$OUT_DIR"
OUT="$(cd "$OUT_DIR" && pwd)/Draw1-v${VERSION}-windows-x64-setup.exe"
ARGS=(-V2 "-DAPP_VERSION=${VERSION}" "-DAPP_NUMERIC_VERSION=${VERSION%[a-z]}" "-DSOURCE_DIR=$(cd "$SRC" && pwd)" "-DOUT_FILE=${OUT}")
# Debian/Ubuntu's NSIS can make a 64-bit installer program; use it when present
if [[ -d /usr/share/nsis/Stubs ]] && ls /usr/share/nsis/Stubs | grep -q amd64-unicode; then ARGS+=(-DX64_STUB); fi
makensis "${ARGS[@]}" installer/Draw1.nsi
echo "Created $OUT"
