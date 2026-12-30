#!/usr/bin/env bash
# Build and package an unsigned macOS preview. Signing/notarisation is a release gate.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT"

if [[ "$(uname -s)" != "Darwin" ]]; then
    echo "[ERROR] This script must run on macOS." >&2
    exit 1
fi

QT_DIR="${QT_DIR:-${QT_ROOT_DIR:-}}"
if [[ -z "$QT_DIR" || ! -x "$QT_DIR/bin/macdeployqt" ]]; then
    echo "[ERROR] Set QT_DIR or QT_ROOT_DIR to a Qt 6.12+ macOS kit with macdeployqt." >&2
    exit 1
fi

VERSION="$(tr -d '\r\n' < VERSION)"
export QT_DIR
bash "$ROOT/scripts/build-unix.sh" test

APP="$ROOT/build/darwin/Draw1.app"
if [[ ! -d "$APP" ]]; then
    echo "[ERROR] Expected application bundle was not built: $APP" >&2
    exit 1
fi

"$QT_DIR/bin/macdeployqt" "$APP" "-qmldir=$ROOT/qml" -always-overwrite

DIST="$ROOT/dist"
mkdir -p "$DIST"
STAGE="$(mktemp -d "$DIST/.draw1-macos-stage.XXXXXX")"
trap 'rm -rf "$STAGE"' EXIT
ditto "$APP" "$STAGE/Draw1.app"
cp "$ROOT/LICENSE" "$STAGE/LICENSE.txt"
cp "$ROOT/THIRD-PARTY-NOTICES.md" "$STAGE/"
cp "$ROOT/docs/INSTRUCTIONS.md" "$STAGE/USER-GUIDE.md"

ARCH="$(uname -m)"
DMG="$DIST/Draw1-v${VERSION}-macos-${ARCH}.dmg"
hdiutil create -volname "Draw1 ${VERSION}" -srcfolder "$STAGE" -format UDZO -ov "$DMG"
echo "Created unsigned macOS preview: $DMG"
echo "Code signing and notarisation are not configured; do not describe this as a customer release."
