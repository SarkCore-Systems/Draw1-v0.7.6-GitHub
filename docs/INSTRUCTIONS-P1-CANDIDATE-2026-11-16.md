# Draw1 P1 Candidate Verification Instructions — 16 November 2026

**Copyright:** SarkCore Systems © 2025

## Run checks

1. Open a Visual Studio 2022 x64 developer PowerShell.
2. Set `DRAW1_QT_DIR` to `D:\QT\6.12.0\msvc2022_64` if the build script does not find Qt.
3. Build the Release candidate from this work folder.
4. Run CTest with the Release configuration and the Qt DLL path available.
5. Launch only the candidate executable using the isolated profile path recorded in the test report.

## GUI safety check

Use a disposable picture. Make a visible mark, then try New and Open:
- Cancel must keep the same picture and unsaved mark.
- Discard must replace it only after you choose Discard.
- Save must save the old picture first, then continue.
- Cancel Save As, choose a read-only target, or open a bad file; the current picture must stay open.

Check basic drawing, undo/redo, native save/reopen and the close prompt. Do not use personal artwork for these checks.

## Evidence

Save build, CTest, benchmark and GUI logs under `docs/verification/`. Record the executable SHA-256 and whether each check was automated, observed visually or tested with physical hardware. Report unavailable GPU counters as unavailable. Do not report unrun tablet, scratch-failure or macOS checks as passed.
