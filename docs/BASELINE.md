# v0.6 baseline evidence

Source: `E:/new try outs/Draw1/Draw1-v0.6.0` (read-only). Build and tests ran only on temporary copy `I:/Codex Aug/2026-10-15/c/work/draw1-v060-baseline`.

## Environment

- Windows x64; Visual Studio 2022 Community, MSVC 19.44.35207, Windows SDK 10.0.26100.0.
- CMake 4.4.4; Git 2.55.0.
- Qt 6.11.2 MSVC 2022. Suitable for v0.6 comparison, but not the approved v0.7 Qt 6.12 release gate.
- v0.6 configures as C++17 and requests Qt 6.4 or newer.

## Build and tests

- Release build: passed on the temporary copy.
- Engine test: passed (4.61 seconds in the successful rerun).
- UI test: failed after 26.60 seconds in offscreen mode; an initial attempt lacked the Qt DLL path and both tests exited with 0xc0000135. The second UI failure cause remains under investigation.
- Existing MSVC warnings include shadowed local names in StrokeShaper, CanvasItem, ColorWheelItem, GuideOverlay and a test.
- No comparable frame-time, brush latency, texture-upload or peak-working-set baseline is measured yet.

## Limits

Evidence is from one machine and Qt 6.11.2. It does not establish a Qt 6.12 build, interactive GPU rendering, pen input, platform compatibility or release readiness.
