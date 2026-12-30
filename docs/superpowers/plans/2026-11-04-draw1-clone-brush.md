# Draw1 Clone Brush Implementation Plan

> **Execution:** Implement inline in this session; no coding agents or subagent delegation.

**Goal:** Add a stable Clone Brush to Brush Library with fine-detail controls.  
**Architecture:** Extend the existing brush stroke/document pipeline. Capture a budgeted immutable sample image once per stroke; keep source point and active alignment state in `Session`. Reuse dab coverage, selection, layer masking, cancellation and undo.  
**Tech Stack:** C++20, Qt 6.12, Qt Test, Qt Quick/QML, CMake.  
**Spec:** `docs/specs/2026-11-04-draw1-clone-brush-design.md`

**Progress:** Clone Brush is implemented in this Starter Pack. The Qt 6.12.0 Windows Release build and all five registered CTest suites pass. The labelled package, real hardware workflows and customer-release checks remain open.

## Global constraints

- Preserve `.draw1` v2 and existing preset compatibility.
- Clone remains in Brush Library; don't add an unrelated toolbar tool.
- No network, GPU readback, coding agents, or worker subprocesses.
- Keep source marker temporary and document-local.
- Reserve clone source memory before the stroke and fail without changing pixels/history.
- Implement with test-first RED → GREEN steps.

## Review focus

1. Overlapping destination dabs must never read the in-progress clone output. Test a source/destination overlap against an immutable expected image.
2. Selection clipping and layer-mask/alpha-lock behavior must match paint. Test boundary pixels and verify untouched pixels byte-for-byte.
3. Snapshot allocation failure must not start a stroke or alter undo history. Inject failure through the existing budget seam.
4. Cancelling a partially drawn clone stroke must restore destination pixels; undo/redo must be one stroke each.
5. Old preset JSON and `.draw1` v2 documents must still load without format changes.

## File map

- Modify `src/core/Types.h` and `src/core/BrushPreset.{h,cpp}` for clone settings and brush kind.
- Modify `src/core/Document.{h,cpp}` for clone sampling, budget reservation and transactional dabs.
- Modify `src/core/BrushEngine.{h,cpp}` for clone source coordinate mapping using the existing dab path.
- Modify `src/ui/Session.{h,cpp}` for source marker, aligned-offset lifecycle and accessors.
- Modify `qml/BrushLibrary.qml`, `qml/Main.qml`, and a focused clone panel component for selection and detail controls.
- Extend `tests/tst_engine.cpp` and `tests/tst_ui.cpp`; update CMake only if a new source/test file is needed.
- Update `docs/INSTRUCTIONS.md`, `docs/IMPLEMENTATION.md`, `docs/TESTING.md`, `docs/REQUIREMENTS-TRACEABILITY.md`, and `CHANGELOG.md` after tests pass.

## Tasks

### Task 1: Core settings and clone pixel transaction

**Interfaces:** Add bounded `CloneSettings` to `BrushPreset`; add `Document::beginCloneStroke(...)` and clone-dab operation that consume a source snapshot and destination coverage. Preserve existing `beginStroke` for Paint/Erase/Smudge.

- [x] Add engine tests for invalid scale and rotation, immutable sampling, edge mode, selection clipping, cancel and undo/redo.
- [x] Confirm the initial missing CloneSettings/Document API produced the expected compile failure.
- [x] Implement bounded settings, conservative memory preflight and a per-stroke destination transaction.
- [x] Run the focused engine suite with deterministic pixel comparisons.
- [ ] Inject physical QImage allocation failure and verify the low-memory path on a controlled allocator.

### Task 2: Brush-engine mapping and Session state

**Interfaces:** Expose source point, set/clear action, current marker visibility, and bounded CloneSettings through Session properties/invokables. BrushEngine maps each existing destination dab to source coordinates using the approved scale/rotation/alignment rules.

- [ ] Add dedicated tests for aligned source movement, reset-per-stroke behaviour, scale/rotation mapping and no-source rejection.
- [x] Implement using the shared BrushEngine pressure and spacing path; standard paint dabs remain unchanged.
- [x] Clear the document-local source on document generation changes and persist detail options in local preferences.
- [x] Run focused engine and UI checks.

### Task 3: Brush Library UI and fine-detail controls

**Interfaces:** Add Clone Brush selection inside Brush Library; expose active-layer/visible-composite sampling, alignment, scale, rotation, edge mode and marker visibility with accessible labels.

- [ ] Add accessibility keyboard/focus checks and no-source message coverage.
- [x] Add UI checks for library placement, detail panel visibility, marker visibility and settings persistence.
- [x] Implement the QML integration in the existing Brushes panel and theme.
- [x] Run focused UI tests; Clone Brush is only in Brush Library.

### Task 4: Release checks and documentation

- [x] Build Qt 6.12.0 Windows Release targets with `DRAW1_DEMO=OFF`.
- [x] Run all five CTest suites; all passed after Clone Brush changes.
- [ ] Launch the latest rebuilt executable in a temporary profile and verify startup visually; earlier screenshot capture timed out.
- [x] Update user instructions, implementation status, test steps, traceability and changelog.
- [x] Record that Mac, physical pen and clone-specific performance are not yet verified.

## Plan self-review

- All design acceptance criteria map to one of Tasks 1–4.
- Document memory, mask, undo and cancellation edges have named tests.
- Current Qt test suite and source seams provide a failure injection route; if no allocation seam exists, Task 1 must add a narrowly scoped test-only seam before implementation.
- macOS, real pen, dual-monitor and comparative performance gates remain outside this feature plan and are still required for the overall customer-readiness objective.
