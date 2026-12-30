# Draw1 v0.8.0 — Feature Blueprint

Status: Draft for Karl's review. Chat label: Draw1 v7 b. The software version remains separate from the chat title.

## Purpose

Add physical pen tilt, rulers and perspective guides, artwork gradients, mesh transforms, paint loading, palette mixing, greyscale, pigment mixing, smudge and layer blending, and flowing watercolour and ink. Preserve existing artwork and offline use.

## Delivery order

1. Pen tilt and guides; gradient tool and editable gradient layer; greyscale conversion.
2. Mesh transform, expanded smudge and layer blend modes.
3. Brush paint load and a local mixing palette; pigment mixing research and implementation.
4. Bounded fluid paint and ink simulation.

Each stage needs its own design details, implementation plan, verification and versioned test build. Version numbers follow the scope and state of each release; v0.8.0 is the proposed next feature line.

## Architecture and modules

- **Tablet input:** pass real tilt values from Qt tablet events through stroke samples to brush rendering. Handle devices without tilt and test actual hardware; pressure and tilt are independent.
- **Guides:** extend existing perspective guides; add a ruler with visible units and optional snapping. Guides must not alter artwork pixels.
- **Gradients:** support editable colour stops and linear/radial artwork gradients. A gradient layer retains its settings and can be rasterised explicitly. Save and reopen must preserve parameters.
- **Greyscale:** offer an undoable conversion on a copy or selected layer; evaluate document-wide colour mode separately to avoid unexpected loss of colour.
- **Mesh transform:** preview a grid-based warp with cancel, apply and undo. Bound memory and reject operations safely when resources are insufficient.
- **Brush paint load:** expose paint load, depletion rate and reload controls; keep the stroke predictable and reversible.
- **Palette and mixing:** a local palette stores swatches and mixed paint. Provide normal digital blending and a separately identified pigment model; define colour-space behaviour and compare examples before claiming physical accuracy.
- **Smudge and layer blends:** review existing smudge and blend modes, fill actual gaps and retain old document appearance.
- **Fluid paint:** a local, bounded simulation on an isolated layer or preview. Provide controls for wetness, flow and drying; cancellation and undo must restore artwork. Limit resolution, time and memory, with a CPU path and an optional GPU path only when supported.

## Data and safety

Version the native document format when new persistent layer types require it. Keep a copy of existing v0.7.0 files and test reading them. Warn clearly when older versions cannot open new features. Save atomically and keep the last good file after failure. Never silently flatten editable data. Keep all operations local.

## Import and export formats

Add import and export for TIFF (.tif/.tiff), Photoshop (.psd), BMP (.bmp) and GIF (.gif), alongside the existing native .draw1, PNG, JPEG and limited OpenRaster support. Complete the usable OpenRaster export flow. Confirm actual capabilities and dependencies before committing to precise format support.

- **Native .draw1:** preserve Draw1's editable document data; compatibility with existing files is required.
- **PSD and TIFF:** aim to preserve compatible layers, transparency and colour data. PSD effects, masks, blend modes and other specialised features require a compatibility assessment. Warn about unsupported data and whether an export is flattened. Do not claim complete Photoshop interoperability until verified with representative files.
- **BMP:** import and export flattened images. Explain transparency and colour limitations for the chosen BMP encoding.
- **GIF:** support still-image import and export with clear warnings about its limited palette and transparency. Investigate animated GIF import and export as a separate capability; avoid silently discarding frames.
- **PNG and JPEG:** retain flattened import/export and explain that JPEG has no transparency. Review alpha handling and quality settings.
- **OpenRaster (.ora):** improve existing limited import and add a connected export flow; disclose unsupported groups, masks and blend modes.

Use bounded decoders, image dimension and memory limits, cancellation for large operations, and safe temporary-file replacement. Keep the open artwork intact after a failed import or export. Test colour, transparency, large files, malformed files, representative third-party files, round trips and recovery from write failures. Review library licences, offline use and Windows/macOS compatibility before selecting dependencies.

## Critique and risks

- Tilt depends on real tablet and driver support; simulated input alone is insufficient.
- Pigment behaviour depends on the chosen model and colour data; realistic results require reference images and artist review.
- Fluid simulation can consume substantial CPU, GPU and RAM; caps and cancellation are required.
- Mesh transforms and gradient layers can increase undo and save-file size; account for scratch storage and resource limits.
- Existing brushes, blend modes and guide controls must be preserved; source presence alone does not prove their runtime behaviour.
- Print-oriented greyscale conversion needs explicit colour-profile decisions and should not silently discard colour.

## Verification and release

Use disposable documents. Verify v0.7.0 file compatibility, save/reopen, undo/redo, cancellation, resource failure and responsive UI for each stage. Test real tilt on a supported tablet with Karl. Compare fluid and pigment results with agreed visual references. Run a clean Windows package check; macOS and other platforms require their own builds and device checks. Preserve the previous v0.7.0 packages and artwork.

## Open design decisions

- Which brushes should respond to tilt and how should tilt affect them?
- Whether pigment mixing should target a specific paint medium or offer adjustable behaviour.
- How fluid paint should dry and whether it remains editable after saving.
- Exact ruler units, gradient editing interaction, mesh controls and performance limits.
