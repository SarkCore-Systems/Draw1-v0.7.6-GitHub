#!/usr/bin/env bash
# Draw1 - build on Linux or macOS. Needs Qt 6.12+ (Quick, Quick Controls), CMake, and a C++20 compiler.
#   ./scripts/build-unix.sh            build
#   ./scripts/build-unix.sh test       build and run the automated tests
#   ./scripts/build-unix.sh run        build and start Draw1
# Point at Qt 6.12.0 with: QT_DIR=~/Qt/6.12.0/gcc_64 ./scripts/build-unix.sh
set -euo pipefail
cd "$(dirname "$0")/.."
BUILD_DIR="build/$(uname -s | tr '[:upper:]' '[:lower:]')"
ARGS=(-S . -B "$BUILD_DIR" -DCMAKE_BUILD_TYPE=Release -DDRAW1_DEMO=OFF -DDRAW1_BUILD_TESTS=ON)
if [[ -n "${QT_DIR:-}" ]]; then ARGS+=("-DCMAKE_PREFIX_PATH=$QT_DIR"); fi
if command -v ninja >/dev/null 2>&1; then ARGS+=(-G Ninja); fi
cmake "${ARGS[@]}"
cmake --build "$BUILD_DIR" --parallel
case "${1:-}" in
    test) QT_QPA_PLATFORM=offscreen QT_QUICK_BACKEND=software ctest --test-dir "$BUILD_DIR" --output-on-failure ;;
    run)  if [[ -d "$BUILD_DIR/Draw1.app" ]]; then open "$BUILD_DIR/Draw1.app"; else "$BUILD_DIR/Draw1"; fi ;;
    *)    echo "Built: $BUILD_DIR/Draw1" ;;
esac
