# Draw1 frameless toolbar controls design addendum

Date: 05/11/2026
Status: Approved feature scope; implementation and runtime validation pending.

## Purpose

Remove the operating-system title bar from the Windows and macOS app window. Put Minimise, Maximise/Restore and Exit controls directly after Settings on the toolbar. Keep the toolbar grip and its existing toolbar-only drag behaviour.

## Architecture and modules

- `qml/Main.qml` owns the top-level `ApplicationWindow`, platform-specific frame flag, visibility state and close/save behaviour.
- `qml/TopBar.qml` owns the visible controls and emits intent signals. It does not close or alter the window directly.
- `src/ui/ImageProviders.cpp` owns the vector glyphs for minimise, maximise, restore and close.
- `tests/tst_ui.cpp` verifies window flags, control presence, visibility state and toolbar grip behavior.

## Selected approach

Use `Qt.FramelessWindowHint` on Windows and macOS, leaving Android's window flags unchanged. Add the three controls after Settings and connect signals from `TopBar` to `Main.qml`. Close through `window.close()` so the existing `onClosing` geometry persistence remains active. Toggle maximise/restore through `showMaximized()` and `showNormal()` while respecting full-screen restore state.

The controls stay in the toolbar's existing Flickable, in visual order after Settings. The toolbar grip remains a separate `DragHandle` whose mover is the toolbar. Do not repurpose it as an application-window drag handle.

Give the frameless desktop window a narrow top-edge app-move strip and 6 px edge/corner resize zones. These call Qt 6.12's platform move/resize operations and remain inactive while maximised or full-screen.

## Module critique and risks

- Frameless windows remove native resize borders and app-window dragging on some platforms. The app-move and resize affordances call Qt's system operations; actual platform response still needs Windows and macOS runtime checks. Keep the toolbar grip dedicated to toolbar movement.
- Toolbars can overflow on compact windows. Keep controls in the Flickable content so they remain reachable by scrolling; the default desktop layout should show the complete control group without scrolling.
- Closing must use `close()`, not `Qt.quit()`, so close handlers run.
- Frameless flags can affect platform shadows, snapping and accessibility. Verify Windows and macOS separately before claiming parity.
- Preserve Android behavior and all panel/toolbar floating and repositioning behavior.

## Acceptance checks

1. Windows and macOS top-level windows use frameless flags; Android does not change.
2. Toolbar shows Settings followed by Minimise, Maximise/Restore and Exit.
3. Maximise/Restore reflects actual window state and returns from full-screen correctly.
4. Exit routes through the regular close handler.
5. Existing toolbar grip still moves and turns only the toolbar.
6. At the default 1360 px width, Exit is fully visible; at compact widths all controls are reachable.
7. Build and UI suite pass on Qt 6.12. Windows and macOS runtime checks remain separate release gates.
