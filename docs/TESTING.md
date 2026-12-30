# Test Draw1 v0.7.0

## Automated checks

Run the dedicated test launcher from the project root:

```bat
test.bat
```

It configures and builds `build\windows-tests` with tests enabled, then adds the Qt and Visual C++ runtime folders and the Windows system font directory before running CTest. The release package build in `build\windows` stays test-free. Set `DRAW1_QT_DIR` to override the default `D:\QT\6.12.0\msvc2022_64` kit.

The tests cover the painting engine, task coordinator, resource/document budgets, selection geometry and clipping, ZIP safety, OpenRaster metadata/PNG primitives and isolated snapshot import, and UI workflows. Clone tests cover immutable sampling, edge modes, selection clipping, cancel, undo/redo, brush-engine routing, library selection and source-marker controls. Unsaved-close tests cover the prompt, Cancel, Save As rejection, successful save/reopen and failed-save retention; recovery tests cover clearing the app-owned autosave. OpenRaster UI tests cover a background import, undoing the imported picture and keeping the current document after a damaged archive. Direct interaction with the import Cancel control, long-running import responsiveness, export and real-world `.ora` round trips still need checks.

## Latest local result

On 05/11/2026, all seven registered CTest suites passed in the Qt 6.12.0/MSVC 2022 Release test build with `DRAW1_DEMO=OFF`. The ZIP test covers stored and deflated entries, byte/count limits, malformed archives, bad CRC, traversal, duplicate names, symlinks, encryption and unsupported compression. The OpenRaster suite covers bounded XML/PNG validation, MIME ordering/type, isolated snapshot import, cancellation and memory refusal. UI coverage now includes Session import, undo and damaged-file preservation. The suite does not yet directly activate the import Cancel button or measure responsiveness during a large import. Other UI coverage includes frameless flags, Minimise/Maximise/Restore/Exit controls, toolbar-grip separation, dirty-close Cancel, Save As rejection, successful save/reopen and failed-save retention. Save is invoked through the Qt Quick button method because the offscreen mouse helper does not hit that button; physical pointer activation remains unverified. A separate Qt 6.11.2 configure attempt failed at the 6.12 minimum-version gate. One platform-specific stylus test is skipped when the required system support is unavailable.

The updated test build produced offscreen screenshots of the main and compact layouts. These show the new window controls after Settings; they do not prove standalone package startup or native OS move/resize behavior. The latest portable candidate was not launched on this computer. No artwork was opened or changed.

## Manual Windows smoke checks still required

1. Launch the labelled candidate in a clean, isolated profile.
2. Create a canvas, draw with mouse and pen, and check undo and redo.
3. Save as `.draw1`, close the document, reopen it and compare layers and pixels.
4. Export PNG, JPG and PDF. Reopen the exported images in another viewer.
5. Add an image layer. Test layer visibility, opacity, reorder, merge and delete.
6. Open a representative `.ora` file. Check layers, opacity, visibility, blend warnings, progress, Cancel, undo and recovery from a damaged archive.
7. Move the toolbar by its grip. Move and close floating panels. Reset the layout and confirm the original positions return.
8. Make a change, then close Draw1. Test Save, Discard and Cancel. For a new document, cancel Save As and confirm the picture stays open. Also test a failed save path.
9. On Windows and macOS, verify Minimise, Maximise/Restore, Exit, top-edge app movement and window-edge/corner resizing. Confirm the dotted grip still moves only the toolbar.
9. Test selection with rectangle and lasso. Confirm paint, erase and delete respect selected pixels. Use Deselect to remove the active mask.
10. In Brush Library, select Clone Brush. Alt-click a source point, clone to another area, and check the source marker, mouse and pen pressure, undo, redo, cancel and aligned mode.
11. Check active-layer versus visible-layer sampling, scale, rotation, edge clamping and selection boundaries on a saved test copy.
12. Restart and check the documented session-restore behaviour.

## Release evidence not yet available

The portable candidate and unsigned installer build exist. All 1,468 portable files passed manifest SHA-256 checks, and the staged executable matches the non-demo Release build. NSIS compilation passed and its script stages the Visual C++ runtime before app files.

`scripts/Smoke-WindowsRelease.ps1 -VerifyOnly` verifies the portable manifest and checksums without launching Draw1 or writing to the registry. The Windows GitHub job is configured to run isolated blank startup, fresh install, same-version reinstall, v0.6.0-to-v0.7.0 upgrade, uninstall and file-association cleanup. That workflow has not yet run.

The latest portable candidate was not launched on this computer: the host policy blocked the isolated shell launch. The existing `C:\Program Files\SarkCore Systems\Draw1` installation is a different executable hash and was left untouched. The full isolated startup/installer workflow has been added to CI but not run. No package save/open smoke, physical pen test, dual-monitor hardware check, macOS build or Clone Brush hardware/performance profile is recorded here. The installer is unsigned. These gates remain open.
