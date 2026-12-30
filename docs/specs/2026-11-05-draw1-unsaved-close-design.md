# Draw1 unsaved close protection design

Date: 05/11/2026
Status: Implemented in source; Qt 6.12 automated checks pass; packaged and native OS behaviour remain unverified.

## Purpose

Prevent Exit, the operating-system close shortcut and window close from silently closing a modified picture.

## Modules

- `src/ui/Session.h/.cpp`: expose the document's modified state to QML and provide a narrowly scoped action to clear the autosave for an explicit Discard.
- `qml/Main.qml`: intercept close events, present Save/Discard/Cancel, and manage the asynchronous Save As picker when the document has no saved path.
- `tests/tst_ui.cpp`: prove a dirty document is retained by Cancel and Save As cancellation, and add coverage for autosave clearing on Discard.

## Selected behavior

- Clean documents close immediately and persist geometry as before.
- A modified document blocks closing and opens a modal Save/Discard/Cancel prompt.
- Save overwrites a known `.draw1` path only if the save succeeds. A new document opens Save As; successful Save As closes, while failure or picker cancellation leaves Draw1 open and the close prompt available.
- Cancel keeps the app and picture open.
- Discard removes the current autosave recovery file and prevents the `aboutToQuit` hook from recreating it. If the recovery file cannot be cleared, keep the app open and report the error.
- All close sources use the same path, including the toolbar Exit control.

## Module critique and risks

- QML owns dialog state; Session owns document and autosave state. Keep disk removal inside Session.
- Save As is asynchronous. Keep a `closeAfterSave` state only during the picker and clear it on both accept and reject.
- Failed saves must not accept the close event.
- Discard intentionally deletes only the app's own `autosave.draw1`, not the original artwork or saved `.draw1`.
- Keep prompt keyboard focus and explicit buttons usable at compact window sizes.

## Acceptance checks

1. Modified state is exposed and updates when document dirty/clean state changes.
2. Closing a dirty document through any path shows Save/Discard/Cancel and keeps the window open.
3. Cancel and cancelled/failed Save As preserve the open picture.
4. Successful Save and Save As close only after the document is clean.
5. Discard clears stale autosave state and closes; a filesystem failure leaves the app open.
6. Clean close still saves geometry without a prompt.
7. All five CTest suites pass on the Qt 6.12 Windows kit.
