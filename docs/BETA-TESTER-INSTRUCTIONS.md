# Draw1 v0.7.0 Windows beta test

**Status:** unsigned beta for Windows x64. This is for invited prototype testing, not a public customer release.

## Start Draw1

Use the **Portable Folder ZIP** package. Extract it once with Windows File Explorer to a writable folder, then run `Draw1.exe` from the extracted folder. It does not install Draw1 or write machine-wide registry entries. Keep the extracted folder in place while using the app.

The single-file Portable launcher is not recommended. Testing showed Windows marking it “Not Responding” while it synchronously extracted 1,477 files. The app eventually opened, but that startup experience is unreliable. Use the folder package instead.

The Setup executable is unsigned and its install, upgrade and uninstall flow has not been verified in an isolated Windows environment. Do not use it for this beta round.

The app displays **BETA version only** in its toolbar and window title while this build is a beta.

## Suggested checks

1. Create a new test picture. Save it as `.draw1`, close it, and reopen it.
2. Draw with a mouse or pen. Test brush pressure, eraser, undo and redo.
3. Use the layer visibility controls, including show/hide all. Add a layer and verify its controls.
4. Find Clone Brush in the Brush Library and try its detail controls.
5. Move the floating toolbar with its grip. Try Dual Screen mode with two displays if available.
6. Open Settings and inspect the scratch disk C: and D: locations. Use test artwork only when evaluating undo recovery.
7. Record steps and the exact point where a problem happens. Include Windows version, display setup, pen or mouse, and package type.

Keep a separate copy of any artwork used for testing. Do not rely on a beta build as the only copy of important work.

## Known limits

- Windows x64 only. The Mini Mac build is separate and still needs testing on macOS.
- The Setup and single-file Portable executables are unsigned.
- Physical pressure calibration, vendor driver differences, hover, tilt and pen eraser behaviour have not been fully verified.
