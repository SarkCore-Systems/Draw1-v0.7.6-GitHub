# Mesh transform blueprint and instructions

## Purpose
Allow an artist to reshape the visible pixels of the active raster layer by dragging a grid of control points. The existing layer transform is affine and does not provide this.

## Modules and choices
- Mesh geometry and rasterisation: fixed 3 x 3 cells, 4 x 4 handles. Each cell is two triangles mapped from the original image, with bounded coordinates and rejected degenerate or inverted triangles. Rendering always starts from the original pixels.
- Document transaction: reuse the placement lifecycle and original layer snapshot. Apply makes one undoable edit; Cancel restores the original. Hidden, locked, masked and selected content require explicit validation. No partial destructive edit on failure.
- Interface: a separate Mesh button for the active layer; on-canvas draggable handles; Apply and Cancel. Handles follow canvas zoom and rotation. The existing transform remains available.
- Performance: bounded grid; coalesce drag renders; measure large images and prevent unbounded memory use. Large images must fail safely if the allocation budget cannot be met.

## Critique and implementation sequence
1. Confirm existing placement, selection, mask, lock, document budget and history invariants; reject unsupported cases with an explanation.
2. Implement and test a bounded, deterministic mesh rasteriser, identity, deformations, transparency, invalid points, folds and seams.
3. Add a transaction, budget checks, apply/cancel and exact undo/redo tests.
4. Add handle overlay and accessible controls, then test interactions under zoom and rotation.
5. Run engine and interface regression, inspect real preview, and record timing and limitations before distributing a build.

## Improvements and limits
Start with fixed grid to keep control and resource usage bounded. Add adjustable density, selection-aware deformation, mask movement, smooth interpolation, live GPU rendering and perspective meshes only after correctness and benchmarks. Do not market the feature as complete until the transaction and interface are connected and tested.

## Adjustable density - 12/11/2026
Purpose: choose a square mesh from 4 x 4 (16 points) to 31 x 31 (961 points), before starting a mesh. Dense grids cannot be resized during an active transform, avoiding loss of edits. Core accepts 3 through 30 cells per axis, validates point counts and folds before changing pixels, and retains the existing undo/cancel and memory boundaries. UI draws and addresses points using the selected grid size; dense points may require zoom for precise selection. Measure a 961-point drag on the reference computer; if too slow, leave it clearly experimental and improve scheduling before release. Verify dense rendering, invalid sizes, no-op, undo, cancel, control selection and dragging. Older files and previous releases remain unchanged.
