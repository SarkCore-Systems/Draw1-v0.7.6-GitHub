# Draw1 grid and patchwork — working brief

Status: requirements discovery, 12/11/2026. Awaiting Karl's choice of patch shapes and placement. Product baseline: v0.7.0 P1 development; potential future v0.8.0 feature. Not implemented.

## Purpose
Create a visible grid and/or coloured patchwork as artwork. The artist chooses what is created. Unlike an on-screen guide, the result must appear when the artwork is saved or exported.

## Choices awaiting Karl
- Coloured squares/rectangles, irregular or other shaped pieces, or both.
- An artist-defined area, whole canvas, or both.
- Need to confirm controls for piece size, colour, outlines, variation and whether individual pieces remain independently editable.

## Initial module critique and constraints
- UI: controls and preview should explain clearly what will be painted and allow cancellation.
- Geometry: define exact piece boundaries and deterministic arrangement. Irregular pieces require a precise design and seam rules.
- Colour: do not assume random colours or discard transparency; make the chosen palette explicit.
- Document: make a single undoable operation on a suitable paint layer; protect masks, alpha lock and selections by correctly supporting them or visibly refusing the operation.
- Resources: validate dimensions and work bounds, avoid unbounded tile allocations, and avoid blocking the drawing interface for large jobs.
- Saving: resulting pixels must survive native save and reopen; do not claim independently editable patch shapes if the first implementation paints raster pixels.
- Testing: cover chosen geometry, palette, undo/redo, preview/cancel, limits, save/reopen, and relevant pen interaction. Keep test evidence distinct from Karl's physical use.

## Existing foundation
Draw1 has raster layers, shape and fill tools, selection models, undo commands and asynchronous work infrastructure. These do not themselves provide a configurable painted grid or patchwork generator.

## Karl's choices — 12/11/2026
Provide plain painted grid, rectangular patchwork and shaped patchwork; offer both whole canvas and a user-defined area. Start shaped-patch options with triangles and leave room for additional shapes. Piece width and height, outline width and colour, and a small user-chosen palette must be controllable. A selection mask is the user-defined area, including non-rectangular selection edges. The first deliverable is raster artwork on the selected layer, undoable as one action; individual pieces are not independently editable objects.

## Implementation order and critique
1. Deterministic bounded raster generator: grid lines on transparency; rectangle and triangle pieces using explicit colours; respect the selection mask and preserve original pixels outside it. Avoid per-piece unbounded allocations and enforce pixel and piece-count limits. Edge blending must preserve alpha.
2. Integrate a cancellable worker with conservative resource admission, revision/layer identity checks, a single undo command, and safe refusal of unsupported alpha-lock or mask-edit situations. Do not race document changes or discard user work.
3. Add a clear UI for the pattern, whole canvas versus selection, dimensions, outlines, palette and confirmation/cancellation. Keep actions usable on small displays.
4. Test geometry and bounds, both scopes, alpha/selection, undo/redo, save/reopen, cancellation, stale result and memory refusals, then package a separate preview for Karl's visual and tablet assessment.

Risks: an oversized job could consume RAM; arbitrary selection edges need partial opacity; overlapping line alpha must not build up unexpectedly; patterned paint must not silently overwrite existing pixels outside the requested scope. A visual preview is desirable and should not be confused with committed artwork.

## Side-count extension — 12/11/2026
Karl chose both gapless regular arrangements and more side counts with space between pieces. Provide tessellating triangles, quadrilaterals and hexagons, and separate regular polygons from 3 to 12 sides with an adjustable gap. Limit piece count and canvas size, preserve the selected-area mask, and test that gapless cells cover the canvas without unpainted holes at line width zero. More-sided patterns must retain the underlying artwork in gaps. The UI should distinguish the gapless layout from spaced polygons. Equal-sided polygon sizes use a single diameter to avoid implying that stretched hexagons are regular. All options remain planned until the user-facing workflow is implemented and tested.

## Reference photographs — 13/11/2026
Karl rejected the initial preview and supplied six photographs as examples of the desired artwork. The following are observations, not yet a complete functional specification:

- IMG20261113093716.jpg: alternating shaded and unshaded checks following a curved, widening or narrowing surface.
- IMG20261113093723.jpg: a large checker background around a drawn foreground subject; shaded checks contain gradual tonal changes.
- IMG20261113093648.jpg and IMG20261113093615.jpg: a checker-patterned round form against larger checks, with fine grids or textures inside individual dark squares and shading within squares.
- IMG20261113093632.jpg: small repeating square and diamond-like marks follow distinct enclosed regions of a drawn shape, with light and dark areas.
- IMG20261113093639.jpg: a subtle fine grid/texture appears within a shaded, rounded form; density and shading vary.

The original preview paints a flat, uniformly generated pattern into a raster layer. Karl has said this is not what he wanted; do not present that preview as accepted. The photographs suggest control of curved pattern placement, nested detail, enclosed shapes and hand-shaded values may matter, but the exact workflow and degree of automatic assistance require Karl's answer. Do not alter originals or assume that all photographed details must be automatically generated.

Existing mesh transform could potentially bend pixels, but currently refuses an active selection, masks and alpha lock. It has not been demonstrated to follow the photographed surfaces or make individual pattern cells independently editable. Selections and brush/fill tools exist, but their combination is not evidence of the desired workflow.

## Karl's clarification — 13/11/2026
Karl chose both workflows: draw or shade himself with help staying within shapes, and create a pattern he can bend then shade or change. His six photographs are reference examples; they do not mean he wants an exact copy or that all shading is automatic. Preserve the previous preview as a rejected experiment.

## Revised working design
- Provide an adjustable checker/grid guide with size, position and angle. Its lines do not become artwork until the artist chooses to paint or apply them. Let the artist select individual cells or alternating sets so drawing and shading are confined to them; allow add/remove and clear. Constrain to an existing freehand or rectangular selection where requested.
- Let the artist create a pattern on a separate layer, preview placement and use a deformable mesh to bend it around an object. Keep Cancel and one-step Undo; do not claim real 3D surface fitting. Preserve transparent areas so shading and artwork below can show through.
- Allow the artist to shade individual checks and add a finer grid or texture within chosen checks. Start with manual brush shading; any automatic gradient or texture is explicitly chosen and is not a replacement for the artist's input.
- Support the earlier shape-side choice where meaningful; do not force a checker pattern to use polygons or automatically fill unrelated areas. Pattern density, rotation, line width, colour and transparency should be adjustable.

## Module critique and implementation gates
Selections: the current selection mask can confine brush marks and has undo, but the UI does not yet select checker cells. Generating or modifying a patterned selection must be undoable, respect an existing selection, validate bounds and not alter image pixels.
Pattern generation: the existing generator paints flat pixels; add transparency and explicit application to a new layer without flattening unrelated content. Preview and cancellation must leave the original untouched.
Deformation: current mesh works on raster layers but rejects active selections and masks. It cannot yet promise direct editing of a live patterned selection, per-cell object editing or automatic surface fitting. Treat a separate-layer mesh as the first testable deformation route, with explicit limitations and pen testing.
Brush and shading: retain normal pressure, eraser, colour, mask and undo behaviour; avoid presenting flat colour as hand shading. Test painting across cell edges, nested masks and non-rectangular outlines.
Performance: cap canvas/mask size, check memory and worker cancellation, keep interaction responsive, and never overwrite the working artwork on failure. Tests must cover selection replace/intersect, boundaries, clear/undo, shape mask, pattern layer, transform/cancel/undo and native save/reopen.

## Delivery order
1. Build and test a checker-cell selection stencil that can be combined with an existing selection and used by normal brushes.
2. Provide clear controls for selecting alternating cells or individual cells and for showing/hiding the adjustable guide.
3. Create patterns on a separate layer with transparent portions, then connect a safe mesh adjustment workflow.
4. Add nested cell/detail workflows and evaluate curved, shaded samples against Karl's photographs; keep any limits explicit.

## Karl's correction — 13/11/2026
Karl clarified: he wants just a grid of lines, with no automatic colour filling, because he will paint or fill the spaces himself. This supersedes the assumption that automatic coloured patchwork is the requested primary workflow. The existing generated-pattern preview was rejected.

First correction: a dedicated, simple Draw grid action with adjustable horizontal and vertical spacing, line width, whole canvas or existing selection, and lines in the artist's currently selected colour. It paints only line pixels over the active layer; areas between lines retain their existing pixels, including transparency. One operation is undoable. Do not automatically select alternating cells, paint colours in spaces or create patterns. Retain the underlying experimental components for future reference but do not present them as the default menu entry. A separate layer can be chosen by the artist before drawing the grid. The earlier request to bend grids and choose sides remains relevant for later work, but this straight-grid correction does not claim those functions.

Verify the actual File menu, dialog and Paint action, transparent and pre-painted cell centres, colour, selection, cancellation, undo/redo and native save/reopen. Restrict complex states honestly, reuse the bounded worker and resource checks, and keep previous previews unchanged. The line grid is painted raster content; individual lines are not editable objects.

### Fill edge correction
The existing fill applies a half-opacity rim to all boundary pixels, including fully opaque grid lines on the active layer. That recolours the line when the artist fills a cell. Preserve fully opaque destination pixels in the feathered rim; retain the rim where the destination is transparent or partially transparent so fill can still extend under line art on another layer. Verify same-layer grid fills, separate-layer behaviour and undo; rerun the regression. This only changes the feathered rim, not the selected contiguous fill region.

## Adjustable line-grid preview — 13/11/2026
Karl tested the plain grid and said it is better. He asked to rotate it using a grab handle and put a wave in it like IMG20261113093716.jpg. The spaces remain unfilled, for him to paint. Preserve his artwork and earlier previews.

Purpose: show an adjustable line-only preview over the canvas, with an on-canvas rotation handle and a wave amount control. The photograph is a visual target, not proof that a single regular mathematical wave can reproduce every bend. The first adjustment uses a continuous sinusoidal bend; wave strength and spacing are adjustable. Future freeform bends can be added separately. Use canvas coordinates so zoom and canvas rotation do not change the artwork's intended placement. Restrict drawing to the image bounds and, if chosen, the captured selection. The preview must not modify artwork; Cancel discards it. Apply stages a bounded raster result in the existing worker, confirms document generation, revision, layer and image identity, and adds one undo command. Preserve empty spaces and pre-existing image pixels outside lines.

Modules: geometry maps a rectangular grid through a continuous shear wave and rotation around the canvas centre; raster worker generates one mask, composites line colour once, clips to the optional selection, checks cancellation and admission; QML preview draws the same geometry and supplies a rotate handle and controls. Bound canvas pixels and line/path complexity, avoid allocations per pixel, keep worker off the UI thread. Freeze the options, colour and selection at Apply. When live preview would exceed a safe number of segments, refuse it with an explanation rather than freeze the interface.

Critique: aliased diagonals can break fill boundaries; test filling enclosed cells. Repeated curves must join without holes. Transparent-line alpha must not build up at intersections. Selection edges must not leak. A rotated grid needs coverage outside the original rectangle before clipping to avoid empty corners. Large canvas, tiny spacing and short wavelength must be bounded. Existing active layers, selection and document content must be preserved on cancellation or stale completion. A wave slider is not a freeform mesh: disclose that limit. Physical tablet dragging and visual fit to Karl's photo require his review.

Verification: identity/rotation/wave geometry, pure line interiors, mask clipping, cancellation, validation and work limits, undo/redo, same-layer fill boundaries, native save/reopen, on-canvas handle movement, Apply/Cancel, GUI responsiveness and exact packaged Windows preview. Maintain product version v0.7.0 P1 preview until a warranted release.

## One live grid view — 13/11/2026
Karl tried the wavy-grid preview and requested all controls together while viewing the grid. File > Draw a grid should immediately open a live preview with editable column width, row height and line width in the same panel as wave strength, wave size, the on-canvas rotate handle, Apply and Cancel. Grid dimension changes must redraw immediately. Keep whole-canvas versus existing-selection choice available. Use the current colour as before; never fill the cells. Retain stale-document protection, worker limits, cancellation and one-step undo. Keep the previously released preview untouched.

Critique: a fixed panel can obscure art or become too large on a small screen; keep controls compact and make the panel movable if practical, with accessible labels. Do not let selection choice silently use a missing selection. Live geometry must correspond to the final bounded renderer. A later freeform bend remains separate from the current repeating wave. Test live spacing updates, handle drag, wave changes, cancel and apply, selection, resize, small-window visibility and regression; take a screenshot of the real interface.
