# Draw1 v0.7.0 beta quality test

**Test date:** 10/11/2026  
**Platform:** Windows x64, Qt 6.12.0, MSVC 2022, Release  
**Build:** `DRAW1_DEMO=OFF`, `DRAW1_BUILD_TESTS=ON`

## Result

**Automated test result: 145/145 test functions passed, with 0 failures and 0 skips.** The clean Release build used Qt 6.12.0, MSVC 2022 and `DRAW1_TEST_STYLUS=ON`. All eight CTest suites passed three consecutive runs (24/24 suite executions). A physical stylus produced drawing marks in the packaged app, and the saved `.draw1` copy reopened. The pressure curve and broader manual workflows are not fully verified. The Portable launcher also became unresponsive during extraction.

## Evidence boundary

| Area | What this pass proves |
|---|---|
| Automated source tests | The registered QtTest functions passed in the clean build. Mouse, touch, and pen input in these tests is simulated. |
| Packaged beta | The Portable launcher eventually opened Draw1, but its extraction window became unresponsive. The visible app was manually used for a short physical stylus sample. |
| Physical tablet and pen | Basic stylus drawing was observed and saved. The saved file shows fine and broad marks. Exact pressure values, pressure curve, and vendor driver behaviour were not measured. |
| Installer and other platforms | Not tested. Setup install/upgrade/uninstall and macOS runtime remain unverified. |

## Checks completed

| Check | Result | Evidence |
|---|---|---|
| Fresh Release build | Pass | New build directory `build/quality-clean-20261110`; Qt 6.12.0 / MSVC 2022; `DRAW1_DEMO=OFF`, `DRAW1_BUILD_TESTS=ON`, `DRAW1_TEST_STYLUS=ON`. |
| Automated CTest suite | Pass: 8/8 on each run | `engine`, `coordinator`, `resources`, `selection`, `scratch`, `ziparchive`, `openraster`, and `ui`; final clean-profile run took 48.30 seconds. |
| Repeat stability run | Pass: 24/24 suite executions | CTest `--repeat until-fail:3`; all eight suites passed three consecutive times in the isolated profile. Total 143.74 seconds. |
| Named QtTest functions | 145 pass, 0 fail, 0 skipped | Function counts were enumerated from all eight test executables. The only `QSKIP` branch is the stylus case when Qt private headers are absent; it was not compiled into this build. |
| Stylus pressure simulation | Pass | `stylusPressureReachesTheBrush` passed in the full UI log. Simulated full pressure produced a 22 px stroke and light pressure produced a 4 px stroke. This uses Qt's platform-event simulation, not physical hardware. |
| UI case-level result | Pass: 56 passed, 0 failed, 0 skipped | Includes QtTest setup and cleanup; log: `build/quality-clean-20261110/ui-cases-source-cwd.txt`. |
| Beta header test | Pass | Updated UI suite passed; it checks that the beta badge is visible and the title contains `BETA version only`. |
| Payload manifest | Pass | All 1,476 recorded files matched their SHA-256 hashes. The packaged app binary matches the Release build. |
| Setup and Portable executable metadata | Pass | Both report product version 0.7.0 and return `NotSigned` from Windows Authenticode inspection. |
| Final executable checksums | Pass | Both values in `dist/Draw1-v0.7.0-Beta-Windows-20261109/SHA256SUMS.txt` match the files. |
| Packaged Portable visible launch | Fail / unstable | Ran the exact Portable beta in isolated `%APPDATA%`, `%LOCALAPPDATA%`, and `%TEMP%` folders. The visible self-extractor repeatedly showed `Not Responding` during extraction. A Draw1 child window eventually opened, but the launcher delay and blocked window make the packaged launch unreliable for tester handoff. |
| Physical stylus drawing and native reopen | Pass for this basic workflow | In a hands-on check of the extracted Portable Folder app, Karl reported that light and firm strokes showed different widths, Draw1's Eraser tool removed a mark, and `tablet-check.draw1` reopened with the strokes, erased area and layers present. This shows visible pressure-to-width response on this tablet; it does not calibrate the pressure curve or establish other driver behaviour. The pen has no eraser end. |
| Portable extraction behaviour | Fail / unstable | The visible self-extractor showed `Not Responding` during extraction in repeated attempts. A Draw1 child window eventually opened, but the delay and blocked launcher are a tester-facing defect. |
| Save destination during manual test | Test handling incident | The app's Save dialog defaulted to `C:\Users\bob\Pictures\Draw1`. I did not successfully redirect it before the save. A test file is present there as `fiyf.draw1`; I left it in place and made a hash-matched copy in `C:\D1QUALITY20261110\ManualPen\Art\physical-pressure.draw1`. The pre-test state of the Pictures folder was not recorded. |
| P0 follow-up save location | Test handling incident | The `tablet-check.draw1` test file saved to `C:\Users\bob\Pictures\Draw1` instead of the requested isolated folder. The original remains there. A hash-matched copy (SHA-256 `054CB8FE09176009A2E454AE24C4122582E5097950F5E501FCF4909BFDDD7867`) is in `I:\Codex Aug\2026-11-10\ha\work\Draw1-P0-20261110\KarlHandsOn\Art`. |

## Automated scenarios exercised

- **Drawing and editing:** simulated mouse strokes, undo/redo, simulated pressure-to-width math, erase, smudge, fill, symmetry, predictive stroke, perspective snapping, layer moves/transforms, clipping/layer masks, selections, Clone Brush sampling/edge modes, and exact undo restoration after scratch spill/restore.
- **User interface:** blank-canvas startup, pointer zoom, touch gestures, shortcuts, colour entry, brush size, panel move/fold/float/resize, layer show/hide colours and show-all, save/reopen/session restore, unsaved-close protection, themes, scratch C:/D: settings persistence, dual-screen mode state, and the beta badge/title.
- **Document and input safety:** damaged native files, version-one file reads, invalid undo payloads, memory-budget refusal, scratch tamper/path/size/quota rejection, unsafe ZIP member names/duplicates/checksums, and OpenRaster DTD/path/size/MIME/PNG/cancellation limits.
- **Workers and resources:** bounded queues, cancellation, stale-generation rejection, duplicate coalescing, priority order, callback thread, memory ticket accounting, and concurrent reservation limits.

## Not tested in this pass

- Setup install, upgrade, launch from Program Files, and uninstall.
- Broader packaged-runtime workflows remain untested. Basic physical stylus drawing, the Draw1 Eraser tool, and `.draw1` save/reopen were confirmed by Karl in the extracted Portable Folder app. Save/open dialog navigation and routine multi-session work were not fully checked. Computer Use could not capture a screenshot, so the results are user-reported.
- Physical pen feel, other vendor drivers, hover, tilt, a pen eraser (the test pen has none), and calibrated pressure response.
- Physical mouse use, dual-monitor placement, scratch spill under sustained memory pressure, and GPU/CPU/RAM benchmarks.
- macOS build and runtime behaviour.

## Additional run note

One earlier detailed UI rerun using the host's default profile failed `panelsCanBeStretched` once (actual layer-panel height 500 px; expected 301 px). It passed in the later isolated-profile UI runs and in all three full repeated CTest runs. The cause of that one-off result is not established, so keep an eye on this case if a tester reports panel-reset issues.

The Portable launcher showed extraction progress and then became unresponsive in repeated attempts. A child app window eventually opened. During recovery, the extracted `Draw1.exe` was also launched directly, resulting in more than one app window; a later `--fresh` launch opened the saved physical-pen document. Treat the packaged startup path as unstable. The Setup executable was not run because an isolated Windows Sandbox/VM was not confirmed for this host.

## Tester guidance

- Prefer the Portable executable for the first closed beta round. It avoids machine-wide install and registry changes.
- Test the Setup executable only on a disposable Windows test machine or isolated VM until install, upgrade, and uninstall are verified there.
- Both executables are unsigned. Windows may show SmartScreen warnings.
- Keep separate copies of artwork used during testing.
