# Draw1 v0.7.0 Toolbar Redesign — Module Critique

**Project:** Draw1  
**Version:** v0.7.0  
**Review state:** Pre-implementation; source-based critique on 2 December 2026.

## Findings by module

| Module | Current evidence | Main fault/risk | Required control |
|---|---|---|---|
| `qml/TopBar.qml` | Static `Grid` inside a clipped `Flickable`; actions call existing handlers. Current order has extra dividers, Fit before rotation, and no Triangle. | A sequence edit could silently drop Pen mode or break narrow-window/floating-toolbar layouts. Clipped content cannot all stay visible in a narrow window. | Give each control and exactly five boundary dividers a stable object name. Assert order. State that narrow layouts scroll to reach content. Keep Pen after Steady and retain grip/orientation. |
| `qml/IconButton.qml` | Common size, checked state, labels, hover, tooltip, and optional `iconColor` already exist. It is an `Item` with a `MouseArea`. | No explicit Tab focus, keyboard activation, or accessible button name is present. Long labels can elide; colour alone is insufficient. | Add keyboard focus and Enter/Space activation, accessible button role/name, stable object name, and tests. Preserve common dimensions and verify disabled/focus contrast. |
| `IconProvider` | Icons are QPainter paths on a 24-unit grid; output is rendered at requested pixel size. | Thin strokes or poor silhouettes may look soft at non-integer scale; triangle has no icon. | Review every listed toolbar glyph, add clear silhouettes where needed, and capture at multiple device scale factors. |
| `Prefs` | Local INI file, safe-key check, generic value access, explicit `sync()`. | Generic setting values are not schema-validated and writes can fail. | Validate binding data in InputMap before save; use a bounded schema and expose persistence failure. |
| Shortcut routing in `qml/Main.qml` | About 45 fixed `Qt.ApplicationShortcut` entries; current scope reaches floating windows. | The live input surface also has picker Escape, placement Enter/Escape, text editing keys, and Space/Alt temporary behaviour. A map-only conflict check is incomplete. | Inventory defaults and aliases. Preserve local context behaviour, suppress app bindings in text editors/dialogs, and reserve fixed/context keys from reassignment to unrelated actions. Test default and custom bindings. |
| `PointerTracker` / event filter | Application event filter already sees mouse and tablet events across windows, but only records left-button-down state. | XButton delivery is not proven. Duplicate press/release handling could fire twice, steal unassigned input, or fail on unsupported hardware. | Examine `QMouseEvent::button()`; trigger only on XButton press; consume matching release only for mapped/recording events. Test cancellation, pass-through, and main/floating windows. No OS hook. |
| `SettingsDialog.qml` | Two settings pages; General has compact width and scrolling. | A long command list can overflow or make capture inaccessible in small windows. The recorder must not capture unrelated typing. | Third Controls page with a clipped list, accessible record/cancel controls, explicit capture state, focus gating, clear errors, and keyboard focus order. |
| `Session` / `CanvasItem` | Existing line, rect, and ellipse tools share stroke/preview/undo infrastructure. No triangle enum/action found. | Triangle preview and committed pixels could differ, or cancellation could alter pixels. | One shared geometry function; tests for preview, commit, cancel, undo, redo, and save/reopen. |
| `Main.qml` multi-window layout | Application shortcuts and dual-screen/floating panels already exist. | A keymap routed only to the main window would fail when a detached panel is active. | Keep `Qt.ApplicationShortcut` scope; test detached panel focus and display-mode transitions. |
| Build, tests, and version metadata | `VERSION` is 0.7.0; the working folder name says v0.8.0; title and badge say BETA. | Users may launch or report the wrong candidate/version. | Use `ver. 0.7.0` in the toolbar, `Draw1 v0.7.0` in the title, and `Version: v0.7.0` in reports. Verify source path and executable hash. |

## Security, quality, and compatibility review

- **Security/privacy:** bindings are user-local preferences. No network, account, telemetry, secret, imported document, or OS-wide hook is introduced. Treat settings as untrusted input: bound entry count and text length, validate command IDs and key sequences, reject unsupported mouse IDs, and never evaluate stored strings as code.
- **Reliability:** retain defaults when settings are malformed; apply only a completely validated replacement map; report failed persistence; keep the new map active only for that session and the previous disk map as restart fallback; do not disturb open artwork on mapping failure.
- **Performance:** a small local command map should not require a worker. Avoid per-frame polling and large object graphs. Shortcut dispatch should remain an event-driven, constant-time lookup.
- **Usability/accessibility:** use semantic command names, visible recording/cancel states, keyboard navigation and activation for toolbar items, accessible names, conflict text, focus indication, contrast in six themes, scroll reachability, and no dependence on red/green alone.
- **Spelling/localisation:** preserve New Zealand English (`Colour`, `Minimise`) and wrap all visible strings in `qsTr()`.
- **Dependencies:** use current Qt 6.12 and C++20 facilities already in the project. Add no third-party library.
- **Compatibility:** no artwork schema change; `Triangle` generates ordinary raster strokes. Existing version-0.7.0 documents continue through the same reader/writer.
- **Monitor support:** automated topology tests prove simulated geometry only. Physical dual-screen and mouse-button support must be reported separately.

## Recommended improvements (maximum 10)

1. Add stable object names to every toolbar button and divider for reliable order/geometry tests.
2. Keep all default shortcut values in one registry and add an inventory test so future commands cannot silently disappear from customization.
3. Normalize and reject duplicate key sequences before they reach Qt's shortcut dispatcher.
4. Keep the two thumb buttons unassigned by default; let users choose safe actions and avoid surprising edits.
5. Preserve native text-editing keys by suppressing app-wide bindings when a text editor/dialog owns focus; test custom plain-letter shortcuts and standard editor chords, not only existing B/E defaults.
6. Make Record, Cancel, Clear, and Restore Defaults keyboard accessible and screen-reader named.
7. Store a schema version and explicit size limits with custom bindings; preserve unknown future data and fall back safely.
8. Share one triangle geometry helper between preview and commit so they cannot diverge.
9. Use one toolbar grouping component or explicit group metadata so separator widths and spacing remain consistent when controls are added.
10. Keep physical mouse/dual-monitor observations as explicit release checklist items rather than inferring them from synthetic tests.

## Critique outcome

The architecture is bounded and fits existing Qt/QML and local-settings patterns. The main implementation risks are shortcut focus/conflicts, extra-button delivery across windows, and triangle preview/commit parity. They have testable controls above. Design acceptance is pending Karl's review.
