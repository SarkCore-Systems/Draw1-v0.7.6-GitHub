# Draw1 unsaved close protection implementation plan

> **For implementation:** Bob implements each step directly in this session. Do not delegate coding to agents or subagents.

**Goal:** Prevent a close action from losing a modified picture without the artist choosing Discard.

**Architecture:** `Session` reports modified state and owns clearing its autosave file. `Main.qml` intercepts close events, prompts, and coordinates save or Save As. UI tests cover the close flow and recovery state.

**Spec:** `docs/specs/2026-11-05-draw1-unsaved-close-design.md`

## Steps

1. [x] Add UI expectations for modified state and Save/Discard/Cancel controls; the focused check failed before the prompt was implemented.
2. [x] Add a Session `modified` property and safe `discardAutosave()` operation with failure reporting; test recovery removal.
3. [x] Intercept dirty close events in QML; implement Save, Save As, Discard and Cancel with failure/cancel handling.
4. [x] Add focused UI checks for Cancel, Save As rejection, failed-save retention, successful save/reopen and compact-window prompt fit. Qt Quick button actions are invoked directly because the offscreen mouse coordinate helper does not hit the Save button; physical pointer behaviour remains a manual package check.
5. [x] Run `test.bat`; all five Qt 6.12 suites pass. Review the standard and compact prompt captures with Windows system fonts; they do not prove packaged runtime behaviour.
6. [x] Rebuild the Windows portable package and unsigned installer; verify the 1,468-file manifest and checksums; update readiness documentation.

## Review points

- No unsaved document closes unless saved or explicitly discarded.
- Save/Save As errors never close the application.
- Discard clears the app-owned autosave only; project files and original artwork are unchanged.
- No reliance on testing the currently open installed app; all UI checks stay in temporary test profiles.
