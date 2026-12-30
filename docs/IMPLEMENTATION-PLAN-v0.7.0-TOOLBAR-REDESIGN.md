# Draw1 v0.7.0 Toolbar Redesign — Implementation Plan

**Project:** Draw1  
**Version:** v0.7.0  
**Design:** `docs/specs/2026-12-02-draw1-v0.7.0-toolbar-and-input-layout-design.md`  
**Status:** Toolbar layout and Triangle tool implemented; input mapping is still pending. Draw1 v0.7.0 Release build and all 10 CTest suites passed on 02/12/2026.

## 1. Baseline and version guard

- After design acceptance, work only in `Draw1 Open-Source/Draw1-v0.7.0-Community-Source-Pack`.
- Before editing, verify `VERSION`, CMake project version, `DRAW1_VERSION`, and the current worktree/source snapshot agree on `0.7.0`.
- Preserve the canonical sibling and existing `dist` outputs.
- Record the initial source state and build configuration in `docs/verification/Draw1-v0.7.0-toolbar-redesign/`.

## 2. Input action map

- Add an `InputMap` QObject under `src/ui` with stable command IDs, labels, default sequences, user assignments, and a `commandTriggered(id)` signal.
- Load/save a bounded schema-versioned JSON map using a status-reporting `Prefs` path. Limit it to 128 commands, 64 characters per key string, and 16 KiB serialized data. Reject duplicates and invalid sequences before activation. Preserve defaults on corrupt entries; leave unknown future schemas untouched. On write failure, keep the edited map active only for this session and show “Not saved”.
- Register the map in `AppSetup`; route Qt `ApplicationShortcut` instances to it in `Main.qml`.
- Convert the current hard-coded application-wide shortcut list into action definitions without changing command semantics or contexts. Preserve all aliases by default; a custom binding replaces all aliases for that command.
- Reserve Space, Alt, Escape, Enter, Return, Tab, Delete, and standard text-editor keys from conflicting bindings. Keep context-local dialog and placement behaviour. Suppress app bindings while text editors, text-entry dialogs, or the active recording field own keyboard focus.
- Add app-wide routing for the two right-thumb mouse side buttons through a Qt event filter, using XButton1/XButton2 where reported. A mapped press fires once and its matching release is consumed; unassigned events pass through. During recording, capture and consume one press/release pair. Do not intercept primary left/right/middle drawing, pen, or tablet input.
- Add Settings > Controls with action search/grouping, current key, Record/Clear, thumb-button assignment, duplicate messages, and Restore Defaults.
- Make toolbar buttons keyboard focusable, accessible as buttons, and operable with Enter/Space. Give every ordered button and separator a stable object name.
- Keep all controls reachable by scrolling in narrow windows. Keep the Dual Monitor label constant; use checked styling and the tooltip to communicate state.

## 3. Triangle operation

- Append `Session::Triangle` to preserve existing enum values; add it to the existing tool radial menu without reordering earlier entries.
- Use one geometry helper to compute the triangle from drag endpoints, including an equilateral Shift constraint, preview and final path.
- Commit through the existing paint/undo path as a single action. Cancel must discard the preview and leave pixels unchanged.
- Update the toolbar and tool puck/menu only where needed to expose the new tool consistently; do not otherwise redesign the pucks.

## 4. Toolbar and icon update

- Update `TopBar.qml` to the approved 6-group order with exactly five separators at group boundaries. Keep Pen mode after Steady; move Fit to between Minimise and Full.
- Replace the runtime badge with `ver. 0.7.0` and title suffix with `Draw1 v0.7.0`.
- Use five stronger, consistently sized, theme-aware dividers. Confirm horizontal scrolling and upright layout. Narrow layouts must keep controls reachable by scrolling, not show every control simultaneously.
- Add a triangle icon and refine the reviewed toolbar symbols in `IconProvider`. Use high-DPI rendering and consistent stroke weights.
- Apply red to Undo, Redo, Eraser, Fill; green to the existing Save control in the File menu. Preserve checked and disabled states. Keep Dual Monitor label constant in both modes.
- Use `Mirror Z` label with the current `symmetryY` behaviour and a tooltip that says top/bottom.

## 5. Tests

- Add unit tests for the complete default/alias inventory, portable key parsing, reserved inputs, conflicts, malformed/oversized/future-schema data, partial recovery, reset, and write failure.
- Add UI tests for accessible toolbar focus/activation, recording/cancel, key and thumb assignment, focus-safe text editing, action routing, and shortcut behavior in floating windows.
- Add toolbar order, exact-five-divider, state-label/version tests and screenshot capture for flat/upright, narrow/wide, dark/light, and 100/150/200 percent scaling.
- Verify each action dispatches once across aliases and custom bindings.
- Add triangle geometry/draw/preview/cancel/undo/redo/save-reopen tests.
- Ensure Group 1 uses the exact `Picker` label (not the current shorter `Pick` label).
- Run targeted tests first, then the full Release suite using the project's Qt 6.12/MSVC 2022 configuration.
- Run `git diff --check` or the repository's equivalent. Inspect every generated screenshot. Record failures as failures, not passes.

## 6. Candidate build and evidence

- Build Release with the configured Qt 6.12 and Visual Studio 2022/MSVC toolchain.
- Use the exact version label `Draw1 v0.7.0` in report headers and the candidate folder name.
- Keep test profiles, candidate output, logs, and screenshots under the task-specific verification folder. Do not copy over existing beta/preview packages.
- Record source hash/revision status, compiler/toolchain, dependency versions, CTest totals, GUI observations, executable SHA-256, and open physical-device checks.
- Do not call the result a new release; product version remains v0.7.0.
