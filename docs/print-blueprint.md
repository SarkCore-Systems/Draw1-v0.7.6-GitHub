# Draw1 v0.7.2 paper pictures
Karl selected native paper coordinates for A3 and A2. Bob (Codex) is implementing the feature.
The existing raster document needs full-size layers, a composite and a stroke mask. A2 at 2400 DPI exceeds the signed 32-bit pixel count and would require over 8 GiB for each RGBA image.
Use a paper workspace with opaque round ink strokes. Store native pixel coordinates and index stroke segments by 512 px tile. Replay only occupied tiles for print. Render the visible page at viewport resolution. Persist marks, ink, sheet and DPI with bounded input checks and atomic replacement.
Review points: validate dimensions before file allocation, keep page-edge dots and pressure-independent widths consistent, prevent silent data loss at close, keep old document handling intact, and test physical page size independently from pixel resolution.
