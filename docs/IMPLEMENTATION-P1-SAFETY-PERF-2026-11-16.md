# Draw1 P1 Safety and Performance Implementation Plan — 16 November 2026

> **For agentic workers:** Work only in this isolated P1 copy. Do not overwrite the original or artwork.

**Goal:** Prevent New/Open from silently discarding modified artwork and produce honest Qt 6.12 Windows verification evidence.
**Architecture:** Qt Quick gathers a destructive-action decision, then calls the existing Session save/load/new APIs. Save/Discard/Cancel state is held in Main.qml and tested through the existing offscreen UI harness. Existing P1 performance tools are run unchanged before any tuning claim.
**Tech Stack:** C++20, Qt 6.12, QML, CMake, Visual Studio 2022/MSVC, CTest.
**Spec:** `docs/BLUEPRINT-P1-SAFETY-PERF-2026-11-16.md`

## Global Constraints

- Preserve original project and artwork.
- Use Qt 6.12 from `D:\QT\6.12.0\msvc2022_64` and Visual Studio 2022.
- Do not enable fluid painting in document workflows.
- Keep double-tap deferred.
- Keep `VERSION` 0.7.0 until a verified successor is justified.

## Review Focus

- Cancel with modified image: no pixel/layer/dirty-state change.
- Save As rejection/failure: do not run pending replacement.
- Failed Open: current document remains unchanged.
- Multiple rapid requests: only the latest intentional request may run; no stale callback.
- Benchmark metadata: separate CPU, process RAM, disk I/O and GPU backend facts.

## File responsibilities

- Modify `qml/Main.qml`: pending replacement action, shared prompt, save completion and open/new entry points.
- Modify `qml/NewCanvasDialog.qml`: emit requested dimensions/background instead of replacing the document directly.
- Modify `tests/tst_ui.cpp`: UI regression cases for New/Open Save, Discard and Cancel plus failure retention.
- Modify `docs/MODULE-CRITIQUE.md` and `docs/P1-FLUID-WORK-LEDGER.md`: record findings, evidence and unresolved gates.
- Add `docs/P1-CANDIDATE-TEST-AND-PERFORMANCE-REPORT.md`: exact commands, environment, results, and limitations.

## Steps

- [ ] Capture baseline Release configure/build/CTest and run existing core benchmark targets. Save logs before source edits.
- [ ] Add failing UI checks for New/Open Cancel, Discard, Save and Save-As cancellation; verify they fail against current direct replacement paths.
- [ ] Route all New/Open UI entry points (menu, shortcuts, gallery signals and dialogs) through one replacement request helper.
- [ ] On Save, call `saveCurrent()` when a path exists; otherwise use Save As and run the pending action only after successful completion. On cancellation/failure, clear pending action and preserve the document.
- [ ] Keep direct Session operations available to controlled internal/test paths; inspect outside-open recovery behavior for duplicate prompts.
- [ ] Run focused UI tests, then full Release CTest.
- [ ] Build a non-demo Windows Release candidate from the isolated source. Check dependency deployment, manifest and executable hash.
- [ ] Run repeatable fluid-core and scratch benchmarks; record CPU and process RAM. Report GPU backend and available counters without inferring acceleration.
- [ ] Launch the exact candidate with an isolated profile and run GUI smoke checks using disposable artwork.
- [ ] Reconcile version metadata, ledger, Starter Pack and release status. Keep the current version if requirements remain incomplete.

## Source plan self-review

The original P1 source is not a Git repository and its ledger says the source version stays at 0.7.0 pending verification. The work copy excludes generated build/dist outputs but includes application source, docs, tests and artwork. The test plan explicitly covers failed save/open and has separate automated, runtime and manual evidence. No design freeze or customer-release claim is implied.
