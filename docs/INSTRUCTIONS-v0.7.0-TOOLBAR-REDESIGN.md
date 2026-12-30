# Draw1 v0.7.0 Toolbar Redesign — Build and Test Instructions

**Project:** Draw1  
**Version:** v0.7.0  
**Status:** For the toolbar redesign candidate after design approval and implementation.

## Build

1. Open a Visual Studio 2022 x64 Developer PowerShell.
2. Set `DRAW1_QT_DIR` to the installed Qt 6.12 MSVC 2022 folder if the scripts do not find it automatically.
3. Build the Release configuration from `Draw1 Open-Source/Draw1-v0.7.0-Community-Source-Pack` after Karl approves the design and implementation is complete.
4. Confirm the executable title reports exactly `Draw1 v0.7.0`. Do not run an older similarly named executable by mistake.

## Automated checks

1. Run the InputMap unit tests for defaults, duplicate detection, invalid and malformed values, reset, and persistence errors.
2. Run focused UI tests for the Controls page, key capture, thumb buttons, toolbar order, divider geometry, version label, and all action routes.
3. Run triangle draw, cancel, undo/redo, and save/reopen tests.
4. Run the full Release CTest suite.
5. Save command output and the exact candidate executable's SHA-256 to `docs/verification/Draw1-v0.7.0-toolbar-redesign/`.

## Visual checks

Use a disposable document and isolated preferences. Check:

- toolbar flat and upright;
- small and large windows;
- dark and light themes;
- 100%, 150%, and 200% display scaling;
- five separators, group order, Fit placement, button alignment, focus/hover/checked/disabled states;
- no overlap or lost hit targets; in a narrow window, scroll to reach Settings, the version label, and each divider;
- keyboard Tab order follows button order; accessible names exist; Enter and Space activate focused toolbar buttons;
- text inputs and text-entry dialogs do not trigger default or custom app shortcuts;
- shortcuts work when a floating panel is active;
- each right-thumb side button (XButton1/XButton2 when reported) triggers once when assigned and does not paint or pan; unassigned side buttons pass through;
- Dual Monitor keeps its label while checked styling and the tooltip show its state.

Inspect screenshots and record visual review separately from automated results.

## Device and display checks

- If a mouse with two right-thumb side buttons is available, test each button in Draw1 and confirm the selected action fires once. Otherwise mark physical right-thumb side-button verification **not performed**.
- If two physical displays are available, test Dual Monitor, return to single-monitor mode, and record the display arrangement. Automated simulated screen tests do not count as physical verification.
- Do not use personal artwork. Use temporary documents and do not overwrite existing beta packages or user preferences.

## Report format

Every result file must start with `Project: Draw1` and `Version: v0.7.0`, then state the candidate executable path, build configuration, test command, pass/fail totals, visual/device checks, and unresolved issues.
