# Draw1 Clone Brush design

**Status:** Implemented in the v0.7.0 development Starter Pack; customer release gates remain.  
**Owner:** Karl.  
**Product:** Draw1 v0.7.0, Windows first; macOS remains a required release target.

## Purpose

Add a Clone Brush for artists who need to copy pixels from one part of the canvas to another while keeping the existing brush stroke feel. The tool must appear in the Brush Library, as Karl requested. Fine-detail controls should support careful retouching without making normal brush use slower.

## Agreed decisions

- Place Clone Brush in the existing Brush Library and keep it within the brush workflow.
- Keep `.draw1` v2 as the native format. Clone source points and active stroke state are temporary and are not saved into artwork files.
- Preserve the app's offline, local-only design. Do not use coding agents, remote workers, or GPU readback for clone sampling.
- Use the existing C++ painting engine, document undo path, selection clipping and QML library. Do not make a second independent painting pipeline.

## Approaches considered

1. **Extend the existing brush/document stroke pipeline — selected.** Reuse spacing, pressure, brush-tip coverage, selection clipping, undo and cancellation. Capture an immutable source image at stroke start, so newly cloned pixels cannot feed back into later samples. This best matches the existing architecture and stable mouse/pen behaviour.
2. **Add clone-only dab rasterisation in the UI.** Rejected because it would duplicate pressure, masking, undo and document rules and could disagree with normal brushes.
3. **Sample from GPU textures.** Rejected because texture readback can stall the UI and differs by graphics backend. CPU-side document snapshots are deterministic and testable.

## Behaviour and controls

- Alt-click on the canvas sets a visible clone source marker while Clone Brush is selected. The marker belongs to the current document session only.
- The first destination point establishes the source-to-destination offset. **Aligned** keeps that offset across strokes. With Aligned off, each stroke starts from the source marker.
- The brush reuses normal size, opacity, flow, hardness, spacing, tip shape and pressure response.
- Fine-detail options: sample active layer or visible composite; aligned or reset-per-stroke source; source scale (0.10–4.00); rotation (-180° to +180°); source marker visibility; and transparent or edge-clamped sampling beyond the canvas.
- Scale and rotation are centred on each clone dab. The clone brush inherits the existing selection mask and layer mask, alpha lock, clipping and undo rules.
- If no source is set, a clone stroke is rejected and the UI explains how to set one. Changing documents, closing the document or starting a new picture clears the source marker.
- Clone source snapshots are taken once per stroke. Failure to allocate the snapshot prevents the stroke from starting and leaves pixels and undo history unchanged.
- Cancelling a stroke restores its destination pixels. Committing produces one undo step.

## Module design

| Module | Responsibility | Critical checks |
|---|---|---|
| `BrushPreset` and `Session` settings | Provide the Clone Brush library preset and bounded detail settings; keep detail choices in local app preferences | Clamp/reject non-finite values; old presets continue loading with defaults |
| `Document` | Capture source pixels, apply clone dab coverage and commit one undoable edit | Immutable sample source; selection/layer mask/alpha-lock; snapshot allocation failure; cancel/undo |
| `BrushEngine` | Convert pointer position and pressure into destination dabs and mapped source points | Scale/rotation math, no impact on ordinary brush dabs, mouse/pen equivalence |
| `Session` | Own temporary source marker, aligned destination offset and document-reset lifecycle | Clear stale source on new/open/close; block unset source; no saved-artwork mutation |
| `BrushLibrary.qml` and clone settings panel | Let users choose Clone Brush and adjust fine-detail options | Accessible names/focus, validation messages, no clone in unrelated toolbar groups |
| `tst_engine` and `tst_ui` | Pin pixel math, safety and user workflow | Deterministic fixtures, no platform-only colour assumptions |

## Failure, security and performance rules

- Source sampling is read-only and stays within the current document image. No file paths or archive data enter this feature.
- Worker threads do not touch live `Document`, QML or scene-graph objects. The immutable image snapshot may be shared through Qt implicit sharing; its physical bytes count against the document memory budget.
- Reject settings outside the stated ranges and all NaN/infinite inputs.
- A conservative source-plus-destination memory preflight is checked before a stroke begins. The application cannot reserve physical system memory; allocation failure must still fail closed.
- Keep source sampling on the CPU and process only the affected dab rectangle. It must not add more than 10% latency to ordinary brush strokes; clone performance must be benchmarked on the reference canvas before release.

## Acceptance criteria

1. Clone Brush is available from Brush Library and not added as an unrelated top-level tool.
2. A stable source sample is used throughout a stroke, including where destination dabs overlap the sampled region.
3. Scale, rotation, alignment, source scope and canvas-edge modes match deterministic pixel fixtures.
4. Selection clipping, layer masks, alpha lock, undo, redo and cancellation preserve existing document semantics.
5. Invalid settings, missing source and budget refusal leave document pixels and undo history unchanged.
6. Old brush preset JSON and `.draw1` v2 files remain readable and unchanged in format.
7. Qt 6.12 Windows Release build and all tests pass; macOS runtime still requires separate target verification.

## Module critique and corrections

- **Document:** A live source pointer would create feedback artefacts. Use a per-stroke immutable snapshot and reservation.
- **Brush engine:** Separate clone dab spacing would drift from standard brush feel. Reuse the current spacing/pressure path and change only pixel sourcing.
- **Preset storage:** Serialising source coordinates would leak document state into a reusable brush. Persist settings only; keep anchors in `Session`.
- **UI:** A missing-source stroke could silently paint nothing. Show the marker state and a short actionable message; include keyboard focus and accessible names.
- **Undo and cancel:** Direct per-dab writes could create many undo entries or leave partial pixels. Use the existing single-stroke transaction and add explicit cancel/undo tests.
- **Memory:** A full composite copy could exceed the budget. Preflight the estimated source and destination footprint, then fail closed if the QImage snapshot allocation fails. This is not a physical RAM reservation; peak memory remains to be profiled.

## Ranked improvements (feature-specific)

1. Snapshot source once per stroke and never sample from in-progress destination pixels.
2. Reserve image snapshot memory before accepting the stroke.
3. Route clone coverage through existing selection and layer-mask rules.
4. Make cancellation restore destination pixels exactly.
5. Keep source state document-local and temporary.
6. Validate settings and legacy preset loading.
7. Keep the source marker visible and accessible.
8. Measure large-canvas clone latency and ordinary-brush regression.

## Acceptance record

The user has already approved Clone Brush with fine-detail options, its Brush Library placement and the existing `.draw1` native format. This document records implementation decisions within that approved scope. Feature status stays **Planned** until the implementation and acceptance tests pass.
