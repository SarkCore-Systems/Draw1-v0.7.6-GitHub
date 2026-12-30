# Draw1 v0.7.0 Toolbar Redesign Test Report

- Date: 02/12/2026
- Status: Toolbar layout and Triangle tool implemented and verified. Keyboard/mouse custom mapping is not included yet.
- Build: Windows x64 Release, Qt 6.12.0, Visual Studio 2022/MSVC, `DRAW1_DEMO=OFF`.
- Build target: `Draw1` and `tst_ui` in `build/windows-tests`.
- CTest result: **10/10 suites passed** on the final run.
- Full UI details: **84 passed, 0 failed, 1 skipped**. The skipped check requires stylus injection support.
- Toolbar-specific checks: order, version label, five dividers, Fit location, Triangle activation/drawing/undo, upright and flat layouts, scroll reachability, and simulated dual-monitor controls passed.
- About screen correction: the unrelated Sketchbook/Autodesk sentence is absent; Qt LGPL and `THIRD-PARTY-NOTICES` text remains. `settingsThemesAndAbout` passed after the correction.
- Candidate: `dist/Draw1-v0.7.0-toolbar-redesign-candidate/Draw1.exe`.
- Candidate type: local test candidate, not a release. It reuses the Qt 6.12 runtime package and does not replace the existing beta package.
- Candidate manifest: `dist/Draw1-v0.7.0-toolbar-redesign-candidate/RELEASE-MANIFEST.json`.
- Screenshots: `screenshots/draw1-labels-flat.png`, `screenshots/draw1-toolbar-right-groups.png`, `screenshots/draw1-toolbar-upright.png`, and `screenshots/draw1-about.png`.
- Mac: no native macOS build or runtime test was performed.
- Physical hardware: no physical second-monitor or two-thumb-button mouse check was performed.
- Outstanding: implement and verify the shared Qt action map and customizable keyboard/mouse settings, including both right-thumb side buttons; test physical dual display and mouse input when available.

The suite was run from the non-demo v0.7.0 build. One earlier CTest run failed in a UI test; the detailed rerun isolated a test issue caused by prior toolbar scroll state. After resetting that state, the final complete CTest run passed all 10 suites.
