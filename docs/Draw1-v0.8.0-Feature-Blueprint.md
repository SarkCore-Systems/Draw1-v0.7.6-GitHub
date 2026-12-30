# Draw1 v0.8.0 — Feature Blueprint

**Status:** Working blueprint, 12/11/2026  
**Product owner:** Karl  
**Baseline:** Draw1 v0.7.0 Beta; separate P1 development copy  
**Target:** v0.8.0 is a proposed future release, not the version of the current preview.  
**Copyright:** SarkCore Systems © 2025

## 1. Purpose

Draw1 is a local-first drawing and painting app for artists using a mouse or graphics tablet. It should make it easy to sketch, paint, use layers, make precise edits, and save work safely without an internet connection.

This blueprint brings together Karl’s requested P1 drawing tools, fluid paint, rulers, mesh transform and file-format support. It is a working scope and evidence record; it does not claim that every feature is already finished.

## 2. Status key

- **Available:** present in the identified build and supported by stated evidence.
- **Limited:** present in development or with material restrictions; it needs the stated checks before release.
- **Planned:** requested or designed, but not delivered as a usable app feature.
- **Needs verification:** source or dependency may have capability, but the exact user workflow has not been established.

Automated tests, visual inspection and physical tablet testing are different kinds of evidence. A pass in one does not imply a pass in the others.

## 3. Existing foundation

| Area | Status | Evidence or qualification |
|---|---|---|
| Drawing, eraser and pressure | Available in v0.7.0 Beta | Karl reported that light and firm strokes changed width, and the selected Eraser worked with his stylus. His pen has no eraser end, so that hardware feature was not tested. |
| Native artwork | Available in v0.7.0 Beta | Karl reported that the test `.draw1` file reopened with strokes, erased area and layers intact. |
| Brush library | Available | Includes pencil, calligraphy, spray, oil and water-style brushes, textures, patterns, stamps, erasers and clone. The main panel starts with 12 configurable choices. Water-style presets do not establish fluid simulation. |
| Layers, masks and blending | Limited | Raster layers and existing blend modes are present. Confirm exact supported modes and behaviour before claiming a wider list. |
| Perspective guides | Available in baseline; lock limited to development | Guides and snapping exist. The added lock was tested in the development copy; physical use needs checking. |
| Pixel measurement rulers | Limited | Added in the development copy. They show coordinates and remain at the canvas edges. They are separate from the straight-edge ruler. |
| Straight-edge ruler | Limited | Development preview has a movable line with two adjustable ends. Nearby brush strokes snap to it; physical pen and usability checks remain open. |
| Mesh transform | Limited | Development preview has a square 4 × 4 to 31 × 31 point grid, Apply, Cancel and undo. Automated tests cover key paths. It currently refuses active selections, layer masks, alpha lock and canvases over 16,777,216 pixels. Visual quality, pen usability and responsiveness require further testing. |
| Smudge blenders | Limited | Finger Smudge and Painterly Smudge presets use the existing smudge engine; they are not a fluid or realistic pigment system. |
| Fluid paint | Planned for application integration | A separate experimental solver, snapshots and checkpoints exist. They are not connected to the app, its document history, native saving, renderer or brush controls. |

The latest completed development regression passed 10/10 test groups on Windows with the Qt/MSVC toolchain. This is historical evidence for that source snapshot, not a fresh test of future changes.

## 4. v0.8.0 intended feature scope

### 4.1 Painting and brush controls

- Retain existing brush IDs, user presets, pressure handling and normal painting behaviour.
- Complete the requested blender/blur tools: finger smudge, painterly smudge and a genuine blur brush. Describe each by what it actually does.
- Add brush controls for size, flow and opacity, plus relevant fluid settings when fluid paint is ready.
- **Pen tilt:** capture and validate physical tablet tilt where hardware and platform support it; map tilt to supported brush behaviour. Provide a usable fallback for mouse or pens without tilt. Planned; do not infer tilt from pressure.
- **Colour loading:** investigate brush paint capacity and gradual depletion with a refill control. Do not describe existing dry-brush settings as a complete paint-loading system without testing.
- **Palette mixing:** plan a local palette where artists load and mix colours. Save palette data safely and document how mixes are produced.
- **Real colour blend:** research and test an explicitly described pigment approximation. Linear RGB mixing alone is not realistic pigment mixing. Spectral/physical accuracy must not be claimed without evidence.

### 4.2 Rulers and perspective

- Keep measurement scales fixed to the canvas view, independent of floating panels.
- Provide a separate adjustable straight-edge ruler. Its position and angle can be changed; nearby brush strokes can follow it. Give clear on/off feedback.
- Retain one-, two- and three-point perspective guides and optional snapping.
- Keep a visible guide lock: locked handles cannot move accidentally; guides and snapping continue to work. Unlock to adjust.
- Verify guides and ruler through pan, zoom, rotation, changing documents and tablet input.

### 4.3 Mesh and transforms

- Provide a mesh transform for the active raster layer, with a clear preview and draggable points.
- Start with a square mesh from 4 to 31 points per side: 16–961 points. Choose density before starting; Apply or Cancel before choosing a different density.
- Apply must create one undoable change; Cancel must restore the exact original. Invalid or folded geometry must be rejected without changing artwork.
- Clearly communicate current exclusions for selections, masks, alpha lock and very large canvases. Do not silently ignore them.
- Check handling at multiple zoom levels, canvas rotations, transparent edges, dense grids and the edge of the canvas. Measure real drag responsiveness before describing it as smooth.
- Complete the wider P1 transform review: canvas size and resolution, scale, rotate, flips, free transform, skew, distort and perspective. Mark each as available only after its actual behaviour and undo are verified.

### 4.4 Gradients, greyscale and fill

- **Gradient tool:** define start/end colours and an editable on-canvas direction. Preview safely and commit as one undoable edit.
- **Gradient layer:** design editable gradient parameters, layer blending, native saving and fallback rendering. Planned; a colour-picker gradient does not itself provide an artwork gradient layer.
- **Greyscale:** the development preview includes undoable active-layer conversion using an sRGB-weighted approximation. It preserves transparency and refuses active selections and mask editing. It is not a colour-managed greyscale document mode; further visual testing is needed.
- **Fill improvements:** review current editing-layer and sample-all behaviour; specify closed-area, enclose-and-fill and gap handling separately. Protect selections, masks and undo.

### 4.5 Fluid paint and ink

Use the separate fluid-paint design as the detailed reference. Intended artist workflow: choose Watercolour / Paper or Liquid Paint / Surface, apply paint with pressure, watch wet marks evolve, pause or dry the active layer, and save/reopen without losing the wet state.

Required before exposing it as a finished feature:

1. Complete bounded, deterministic colour and water transport, drying, material boundaries and cross-material interaction.
2. Freeze the relevant selection and alpha boundary with each wet deposit; later selection changes must not release old paint.
3. Integrate a serial simulation worker, document-generation checks, bounded queues and cancellation. Never alter image data concurrently with the renderer.
4. Integrate the actual document undo/redo stack. Preserve wet state, colour, material and simulation time together; Dry Now must be undoable.
5. Implement safe native save, reopen, autosave and recovery. Keep v1/v2 readers; introduce a new format version only with completed writer, loader and compatibility tests.
6. Add the six proposed presets and understandable brush settings; keep ordinary brushes unchanged.
7. Test edits, layer deletion, transforms, masks, exports, low memory, interruption and corrupted data while paint is wet.
8. Measure performance and obtain Karl’s visual and tablet feedback. Fluid simulation is an artistic approximation, not a claim of physical accuracy.

## 5. Import and export

| Format | Current evidence | v0.8.0 goal / decision |
|---|---|---|
| `.draw1` | Native layered saving; current writer identifies format v2. Karl tested save/reopen on v0.7.0. | Preserve existing files. Version wet-state data only after compatibility and recovery are proven. |
| PNG | Listed in open/import and explicit flat-image export. | Verify transparency, colour and round trips. |
| JPEG / JPG | Listed in open/import and explicit flattened JPEG export. | Explain that JPEG has no transparency; test white-background export and quality. |
| PDF | Existing one-page flattened export path. | Verify sizing and output on supported platforms. |
| OpenRaster `.ora` | Dedicated layered import and experimental export with limits and warnings. Export refuses masks, clipping and alpha lock. | Test interoperability with other applications; do not claim full compatibility. |
| BMP | Listed in open/import filters; actual reading depends on the deployed Qt image plugin. | Verify import and add an explicitly encoded BMP export if selected. |
| TIFF / TIF | Requested; not in the current listed filters. | Design and test supported bit depths, transparency and colour profiles; document whether output is flat or layered. |
| GIF | Requested; not in the current listed filters. | Define still-image versus animation support, palette and transparency. Do not promise animation without implementation. |
| PSD | Requested; no verified layered PSD implementation identified here. | Investigate a maintained, compatible native library and licensing. Specify supported layers, masks, blending and unsupported-feature warnings. Flattened-only import is not layered PSD compatibility. |

**Format safety issue:** the current image-export implementation writes PNG for suffixes other than JPEG or PDF. Restrict accepted extensions and ensure the encoded format matches the chosen extension before adding new formats. Export must not replace an existing file on failure; verify overwrite behaviour, errors and atomic writes.

## 6. Architecture and operation

- **Stack:** retain the existing C++20, Qt 6.12, QML and CMake/MSVC application. Bundle required Windows runtimes and tested plugins. SQLite is not required merely because it is the default stack; use it only for a defined need.
- **Offline:** editing, artwork storage and exports remain local. No cloud, AI service, account or telemetry is required for these features.
- **Modules:** painting core; document/layers/selection/history; mesh and transform; fluid simulation; image-format adapters; Qt Quick UI; local task/resource coordinator; packaging and tests. Modules communicate through validated, owned data rather than mutable cross-thread pointers.
- **Workers:** use bounded background work for expensive operations where safe. The GUI owns document and history; workers return results tied to a document generation. Prevent stale results from modifying a new or changed document.
- **Memory and performance:** account for raster layers, previews, mesh staging, fluid tiles, history and queued results. Refuse work safely when budgets cannot be met. Record CPU, GPU, RAM, canvas size, active layers and measured timings; do not claim a speedup from architecture alone.
- **Reliability:** stage changes before publishing, use explicit Apply/Cancel and undo, validate untrusted files, preserve open artwork on failed load, and test interruption and recovery. Never overwrite originals or earlier releases while developing.
- **Accessibility:** clear labels and focus, keyboard operation where practical, legible contrast, tooltips, scalable controls and plain NZ-English messages. Do not rely on colour alone to indicate lock, selection or status.

## 7. Delivery sequence and gates

1. **Stabilise current P1 preview:** verify guide lock, window controls, ruler and adjustable mesh with real pen input; resolve visual and usability issues. Preserve the v0.7.0 release.
2. **Complete P1 essentials:** finish and test blur, transform, resolution/canvas and fill requirements. Document exact scope and limits.
3. **File interchange:** correct extension/encoding safety; evaluate and implement the agreed formats with explicit capability tests and third-party notices.
4. **Fluid vertical slice:** complete the solver, worker, document/history, persistence and brush UI together. Do not ship pixel-only undo for wet painting.
5. **Additional requested tools:** plan and implement tilt, gradients, greyscale, brush loading and palette/pigment mixing against clear acceptance criteria. Sequence may change after dependencies and performance measurements.
6. **Release candidate:** version as v0.8.0 only when scope and release gates are met. Build a complete versioned Starter Pack and Windows test folder; provide other platform builds only when actually built and tested.

### Release acceptance

- Build and run the actual packaged executable with bundled dependencies.
- Pass engine, UI, file-format, history, failure/recovery and regression tests on the release candidate.
- Test pen pressure, tilt where available, guides, mesh, save/reopen, undo/redo and fluid workflows on real hardware; record Karl’s observations separately.
- Record named-hardware latency and memory measurements, including large canvases and dense mesh. Set targets before claiming success.
- Publish a user guide, feature-status table, limitations, release notes, source and licence/third-party notices. Provide a directly runnable folder; installer and other platforms require their own validation.

## 8. Critique, risks and decisions still needed

1. **Scope is large.** Fluid history and compatibility are major subsystems. Keep v0.8.0 scope provisional rather than label incomplete work finished.
2. **Fluid responsiveness is unproven.** Prior core-only measurements on a Ryzen 5 2600 and 31.9 GB RAM showed 32 wet tiles at 171.237 ms p95 over the measured 120-tick profile. This is not an app frame-time result; redesign and remeasure before release.
3. **Mesh is a preview.** A single core-only 961-point render on a 1920 × 1080 test image measured 11 ms; this is not full drag latency or a guarantee. Verify seams, clipping, large images and pen use.
4. **Format compatibility varies.** PSD, TIFF and GIF require explicit scope, codec choices, licensing and representative files. Never promise full fidelity without evidence.
5. **Colour science needs research.** Realistic pigment blending and paint loading need defined models and artist evaluation. Do not equate smudge or RGB averaging with physical paint.
6. **Tablet hardware differs.** Karl’s pressure and selected Eraser checks passed; his pen has no eraser end. Tilt remains unverified and requires compatible hardware.
7. **Selection/mask semantics are incomplete for mesh and wet paint.** Reject unsupported combinations clearly until full behaviour and undo are tested.
8. **Cross-platform builds are separate deliverables.** macOS, Linux, Android and iOS are aspirations until built, packaged and tested on those platforms.

**Decision status:** This blueprint records the current requested direction and implementation evidence. It is not a design freeze, acceptance of a new native file format, or evidence that v0.8.0 has been released.
