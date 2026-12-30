# Draw1 Fluid Paint — Design and Implementation Plan v0.1.0

Date: 11/11/2026  
Baseline: Draw1 v0.7.0, C++20, Qt 6.12, QML  
Copyright: (c) 2025-2026 SarkCore Systems and Karl J. Fox. Draw1-authored materials are shared under the Draw1 Free Community and No-Resale Licence v1.0.

## Status

Source inspection completed. This is a proposed engineering plan, not an implemented or tested release. The supplied VERSION file reads 0.7.0. The source archive omits third_party/zlib-1.3.2 and third_party/minizip-ng-4.2.2, both required by CMakeLists.txt. This environment has g++ but no detected cmake or Qt build tools. A Windows executable cannot be claimed from this inspection.

## Goal

Provide one Fluid Paint brush set with selectable Watercolour / Paper and Liquid Paint / Surface modes. Marks appear immediately and evolve while wet. Preserve pressure input, selections, layer semantics, history and saved artwork. Operate offline.

## Findings from the supplied source

| Location | Observed behaviour | Required change |
|---|---|---|
| src/core/BrushPreset.h and .cpp | Numeric brush parameters, pressure controls, default sets; wc_wash and wc_round use hardness, grain, flow and opacity | Add distinct fluid settings and six presets; preserve existing brush IDs and behaviour |
| src/core/BrushEngine.h and .cpp | Evenly spaced dabs, symmetry, pressure, deferred tails, shape replay | Feed fluid deposits through the same stroke sampling path |
| src/core/Document.cpp: beginStroke/endStroke | Paint uses coverage masks; endStroke commits a PixelsCommand; beginStroke rejects busy documents | Introduce independent wet state without leaving strokeActive set after pen-up |
| src/core/Document.cpp: save/load | Format version 2 writes layer PNGs and masks; loader rejects newer versions | Add validated version 3 wet-state records; keep readers for versions 1 and 2 |
| src/core/DocumentBudget.* | Explicit document memory accounting | Include wet tiles, solver buffers, queued results and history |
| src/ui/Session.* | Brush settings JSON, preset management, history and autosave orchestration | Expose controls, remember settings, coordinate history and simulation |
| src/ui/CanvasItem.cpp | Scene graph renderer, stroke input, updatePolish and updatePaintNode | Upload changed paint regions and schedule bounded work |
| qml/BrushPalette.qml and BrushLibrary.qml | Existing brush controls and library | Add Fluid Paint section using existing styling |
| src/app/ScratchDiskManager.* | Existing asynchronous undo payload storage | Extend payload handling to wet state before enabling spill for fluid commands |

## Approaches

1. Animated blur: simple, but does not model deposited pigment, absorption or pooling. Rejected for realism.
2. Bounded CPU simulation over wet tiles with the existing renderer: recommended first implementation. It fits the CPU image-based document and is easier to validate deterministically.
3. GPU simulation: promising for large wet areas, but introduces texture ownership, readback, saved-state and backend work. Defer until CPU measurements justify it.

These are engineering recommendations. The user approved the two modes and requested thorough design and fluid performance; no achieved performance is asserted.

## User experience

Fluid Paint has six swatches: Soft Watercolour, Wet Wash, Pigment Bloom, Fluid Ink, Liquid Colour and Heavy Pool. Each swatch stores its mode and settings. Mode changes affect new deposits; existing wet paint retains its material settings. Both materials may coexist on one layer; define contact mixing explicitly and test it rather than silently replacing the layer's mode.

Main controls: brush size, paint amount, wetness, spread and drying time. Advanced controls: grain or surface resistance, viscosity, mixing strength, pressure size and pressure paint amount. Reuse existing pressureGamma. Preserve the last settings per brush using Session's settings JSON. Validate finite values and clamp ranges when importing settings.

Starting proposals: size 24 px; wetness 60%; spread 35%; drying 8 seconds. Drying range 0.5–60 seconds. Values require visual tuning on real pen input. Sliders must not claim physical units such as millilitres.

Watercolour: transparent pigment transported by water, uneven paper absorption, subtle granulation and pigment deposition at drying boundaries. Liquid Paint: slower viscous spreading, rounded edges and greater coverage. First release uses a flat surface with no gravity or tilt. Avoid presenting animated blur as either material.

Dry Now targets the active layer and is undoable. Pause Paint freezes simulation document-wide and is a view/session action, not an artwork edit. Show a compact paused indicator. Space and other existing shortcuts remain unchanged.

Pressure controls size and paint amount independently. Speed changes delivery per travelled distance; a stationary pen uses time-based deposition with a saturation cap. Zero pressure and pen-up do not deposit. Mouse input uses a stable default pressure. Never discard committed input samples to meet a frame target.

## Solver and state

Create src/core/FluidPaint.h/.cpp for a pure simulation component. Separate material settings, mutable tile fields and immutable work requests. Proposed interfaces:

- FluidSettings::isValid() const -> bool
- FluidPaint::deposit(const FluidDeposit&) -> FluidResult
- FluidPaint::advance(int fixedSteps, const FluidBoundary&) -> FluidResult
- FluidPaint::dryLayer(int layerId) -> FluidResult
- FluidPaint::snapshot() const -> FluidSnapshot
- FluidPaint::restore(const FluidSnapshot&) -> bool

FluidDeposit contains canvas position, radius, pressure-scaled quantity, colour, material, stroke ID and document generation. A FluidResult contains changed tile records and affected rectangles, never a naked pointer into Document. FluidBoundary provides selection coverage and alpha constraints captured for the transaction.

Start with 128 × 128 simulation tiles, lazily allocated, plus a one-cell halo. Use float fields for water, mobile pigment mass and deposited pigment; liquid mode also needs mobile paint quantity/resistance. Store colours premultiplied consistently and mix in a defined linear colour space. This is an approximation, not a spectral pigment model. Do not claim physical paint accuracy until visual comparisons support it.

Use conservative neighbour transfer with outgoing flux capped by available mass. Small fixed simulation steps, initially 1/120 second; process elapsed time with a bounded accumulator. Drying and deposition are evaluated per step. Never enlarge a step to catch up after a stall. Pause the simulation clock on application suspension; work time while closed or suspended does not dry paint.

Exchange halo data before advancing adjacent tiles. Allocate neighbours before transfer, under budget. Paper texture is deterministic in canvas coordinates. Dry tiles are removed from the active work list while preserving deposited pigment. Keep material coefficients with deposited wet parcels/fields so changing the current brush does not alter old marks.

Spread cannot escape the canvas, selection or eligible alpha boundary. Freeze a stroke's selection mask for its wet deposits. A later selection edit must not unexpectedly release paint across its original boundary. Layer masks affect display; mask painting remains a conventional brush operation in v0.1.0 and fluid controls explain that restriction.

## Concurrency and responsiveness

The GUI owns Document, layer objects and history. One serial simulation worker owns mutable solver buffers. Workers consume immutable requests and return owned results. QImage data exposed to the renderer must never be modified concurrently.

Use stable layer IDs, document generations and monotonically increasing job sequence numbers. Discard results from replaced documents or deleted layers. On undo, document replacement, layer deletion or loading, cancel queued work and increment the generation before accepting more results. Cancellation is bounded between tile batches.

Show an immediate deposit preview from the captured input, then replace it with the authoritative result without double applying paint. Limit outstanding result buffers; aggregate invalidation rectangles, not arbitrary stroke samples. Submit texture updates for changed areas. Inspect the existing scene graph texture path before promising partial upload support; replace whole-image uploads if measurements show they dominate.

Keep a bounded per-frame GUI application budget, initially 2 ms as a measurement target. Swatch previews are cached and simulated only when requested. Wet work outside the viewport still evolves; visibility is not a correctness switch. Under load reduce preview resolution/detail, while final work and simulated time remain consistent. Surface backlog explicitly if the quality mode cannot keep pace.

CPU/GPU/RAM targets are provisional: 60 FPS display on the reference machine, visible mark latency p95 below 30 ms, and no unbounded wet-state or history growth. Record the actual CPU, GPU, RAM, canvas size, brush size and number of wet tiles for every result. The existing full-canvas layer storage remains; do not describe the whole application as tiled merely because wet state is tiled.

## History and edit ordering

One wet painting session on a layer can include multiple strokes that mix. Define a wet-session command holding before/after tile state and a journal of stroke deposits and explicit simulation ticks. Each pen-up creates a user-visible stroke checkpoint; subsequent ticks update the current checkpoint rather than adding hundreds of undo entries. Before a new edit, capture the current checkpoint and order the next edit after it.

Undo freezes scheduling, rejects stale results and restores colour, water, deposited pigment, material data, clock and active tile membership together. Redo restores the recorded state, not a wall-clock rerun. New drawing after undo clears redo normally. Snapshot both participants when a new stroke mixes with previous wet paint.

Dry Now is its own checkpoint. Layer transformations, merges, deletion, flood fill and ordinary painting over wet areas require a coordinated barrier and an explicit state policy. For v0.1.0, settle the worker, bake affected wet paint as part of the same undoable edit and apply the existing operation. Explain that these operations dry the affected layer. Do not silently leave orphan solver tiles.

Existing PixelsCommand and scratch payloads only preserve pixels/masks. Add FluidCommand and a versioned bounded wet payload, with checksum verification and all-or-nothing restore. Do not ship wet simulation with pixel-only undo.

## Saving, recovery and compatibility

At save, establish a worker barrier and capture one consistent document snapshot. Include wet state in autosave, gallery saves and normal .draw1 saves. Resume from saved simulation time after load. Export PNG/JPG uses a consistent flattened snapshot without changing the working document.

Increment native format to 3 only when writer, loader and tests are complete. Preserve load support for v1/v2 as dry documents. Explain that v3 wet documents require the newer Draw1 release. Provide explicit flattened image export for interchange.

For wet records validate tile coordinates, layer references, counts, byte lengths, field ranges, finite floats, duplicate IDs and aggregate allocation budget before publishing a loaded document. A truncated or invalid file must leave the currently open artwork unchanged. Keep decompression and allocation limits ahead of allocations.

## Implementation sequence

For agentic workers: implement inline using superpowers:executing-plans. The feature is one coordinated subsystem; complete each task with its tests before advancing. No application code has been changed by this plan.

### 1. Restore reproducible baseline

- [ ] Restore VERSION as 0.7.0 from the supplied file and provide the pinned third_party directories.
- [ ] Configure using Qt 6.12 from D:\QT\6.12.0\ and the installed MSVC kit.
- [ ] Run the baseline test suite unchanged and record failures before feature work.
- [ ] Preserve a versioned source baseline; prepare the feature in Draw1-v0.8.0-FluidPaint.

### 2. Implement deterministic fluid core

Files: new src/core/FluidPaint.h/.cpp and tests/tst_fluidpaint.cpp; add targets in CMakeLists.txt.

- [ ] Write failing tests for conserved mobile pigment during transfer, finite state, nonnegative fields, fixed-step chunk equivalence and dry inactivity.
- [ ] Cover canvas/selection boundaries, adjacent tile seams, allocation refusal, pressure zero and stationary saturation.
- [ ] Implement the interfaces above with bounded tile allocation and no GUI access.
- [ ] Run the fluid test target; capture max state error tolerances in tests.

### 3. Integrate document and history

Files: Document.h/.cpp, DocumentBudget.h/.cpp, ScratchBlobRef.h, ScratchDiskManager.*, tests/tst_engine.cpp and tst_scratch.cpp.

- [ ] Add failing tests for pen-up followed by continued bleeding, undo after mixing, exact redo restoration and undoable Dry Now.
- [ ] Test delete/merge/transform barriers, lock-alpha, clipped layers, mask mode and selection changes during drying.
- [ ] Add full wet state checkpoints and account for solver, staging and history buffers before allocation.
- [ ] Verify scratch corruption leaves both visible artwork and wet state unchanged.

### 4. Integrate worker and input

Files: BrushEngine.*, CanvasItem.*, Session.*, InAppResourceCoordinator.*; new src/app/FluidPaintController.h/.cpp.

- [ ] Add failing tests for old-generation result rejection, cancellation on new/open, pressure ramps and fast strokes without gaps.
- [ ] Route existing sampled dabs to fluid deposits; preserve symmetry, shape replay and cancellation semantics.
- [ ] Add serial worker scheduling, immediate previews and bounded result application.
- [ ] Verify hidden/offscreen wet tiles advance consistently and document replacement cannot apply old results.

### 5. Add native persistence

Files: Document.cpp, Session.cpp, Gallery.cpp, tests/tst_engine.cpp and format fixtures.

- [ ] Add failing wet save/reopen and autosave recovery tests; verify v1/v2 readers remain supported.
- [ ] Test truncation, duplicate tiles, excessive counts, invalid layer IDs and non-finite fields without destructive load.
- [ ] Implement version 3 records and snapshot barriers across save paths.
- [ ] Verify export preserves current simulation state and produces a consistent image.

### 6. Add presets and QML controls

Files: BrushPreset.*, Session.*, qml/BrushPalette.qml, qml/BrushLibrary.qml and tests/tst_ui.cpp.

- [ ] Add failing tests for per-brush settings persistence, invalid settings, mode change affecting new paint only, and six stable preset IDs.
- [ ] Add main sliders, mode selector, Dry Now and Pause Paint with accessible names and keyboard focus.
- [ ] Use existing Draw1 styling; cache swatches and hide irrelevant advanced controls.
- [ ] Verify existing non-fluid brush settings and default kit remain unchanged.

### 7. Measure and package

- [ ] Run all CTest targets with the actual Qt/MSVC toolchain; include sanitizers where supported.
- [ ] Measure cold/warm canvas interaction, 2048² and 4096² canvases, long scribbles, stationary pools, symmetry and many wet tiles.
- [ ] Record p50/p95/p99 input latency, frame times, peak memory, queue depth and solver throughput.
- [ ] Run a Windows pen test and a 30-minute wet-paint/history/save session; inspect seams and colour behaviour visually.
- [ ] Publish a complete source Starter Pack and separately tested Windows portable build with exact version and limitations.

## Critique and practical improvements

1. Keep both fluid modes inside the existing library, avoiding duplicate brush panels.
2. Use clear paused/wet feedback so continuing movement is understandable.
3. Preserve conventional watercolour presets so old artwork workflows do not change.
4. Add a small live test pad, simulated on demand, before applying unfamiliar settings.
5. Provide independent pressure controls rather than a single compulsory curve.
6. Include a quality mode with explicit performance measurements rather than hardware guesses.
7. Use deterministic texture and tick ordering for repeatable history.
8. Treat wet history and file compatibility as required engine work, not later polish.
9. Test ordinary edits while wet before adding gravity, tilt or rewetting.
10. Tune mixing against artist-reviewed examples; distinguish the approximation from physical pigment simulation.

## Files still required

Upload the project's third_party folder containing zlib-1.3.2 and minizip-ng-4.2.2. Do not send the entire Qt installation or compiled build folders. If third_party was deliberately stored outside the project, provide the intended dependency setup instructions instead. VERSION has now been received separately.


