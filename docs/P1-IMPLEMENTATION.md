# Draw1 P1 implementation and module critique

Scope: extended blend brushes, transforms, canvas size/resolution, fill options and rulers/guides. The attached fluid plan is a separate coordinated subsystem, also in scope. Baseline source is v0.7.0. Each stage needs a tested, usable interface and preservation of older files.

## Existing features to preserve

The source already has a smudge brush, perspective guides and flood fill sampling the active layer or all layers. Verify their behaviour before expanding them. Existing brush IDs, layer blend indices and file rendering must remain compatible.

## Modules and acceptance

1. Brush presets and brush engine: introduce distinct blend/blur presets only with defined pixel semantics, pressure, undo and selection tests. Critique: renaming existing presets or pretending a smudge brush simulates wet bleed would be misleading. Wet bleed belongs to the fluid subsystem.
2. Transform: add independently testable non-destructive preview and undoable commit for skew, distortion and perspective. Critique: avoid unbounded temporary images, invalid quadrilaterals and silent edge clipping; reject invalid geometry before document mutation.
3. Canvas dimensions and resolution: define crop/expand versus resample, anchors, units, undo and save semantics. Critique: resampling layer masks, selections and pixel data inconsistently would damage artwork; check memory budgets and preserve document on failure.
4. Fill: audit current layer/all-layer sampling and add enclosed-area options only with well-defined reference and boundary behaviour. Critique: alpha, selection, gaps and discontiguous regions can cause unexpected fills; protect with tests and undo.
5. Rulers and guides: draw rulers in view coordinates that follow zoom, pan and rotation; keep guide state distinct from artwork pixels. Critique: ensure useful units, contrast and snapping behaviour at extreme zoom; test rotated views and accessibility.
6. Fluid paint: follow the attached detailed plan; no fluid user controls or release claims until wet state, history, persistence, cancellation, memory limits and safe edit ordering work together.

## Execution

For each module write focused failing tests, implement, run relevant checks and the regression suite, then update the ledger. Review compatibility, security, usability, spelling, dependencies, CPU/GPU/RAM and platform limitations. Stage a tested Windows portable folder only after each release is coherent. Preserve v0.7.0 packages and user art. The proposed project folder name is not an implemented v0.8.0 release; retain VERSION 0.7.0 until a real versioned candidate exists.
