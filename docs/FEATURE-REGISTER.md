# Draw1 v0.7.6 feature register

Status: Windows testing build, 14/12/2026. This register describes the active v0.7.6 source pack. The detailed earlier inventory is in `v0.7.3-feature-inventory.md`; the authoritative development record is `../Draw1Build/draw1_memory.md`.

| Area | v0.7.6 status | Verification |
| --- | --- | --- |
| Raster brush, fill, shapes, layers, undo/redo, editable `.draw1` save | Implemented | Engine CTest and focused UI checks passed; full combined UI suite remains open |
| A3/A2 paper pictures, 300–2400 DPI, PDF print output | Implemented | Nine native-resolution PDF cases verified |
| Picture layout (Horizontal/Vertical) for standard and paper pictures | Implemented | Focused New picture UI test passed |
| Reference image panel and right-click colour sampling | Implemented | Focused UI check passed; toolbar toggles panel |
| Magnetic panel and toolbar placement, preview, reset and persistence | Implemented | Focused docking test passed at wide and narrow sizes; physical multi-monitor movement still needs user testing |
| Wide default Brushes, Reference, puck, Layers and Colour arrangement | Implemented | Screenshot placement and focused workspace UI test passed |
| Responsive panel sizes, selected tool visibility, Brushes opening state | Implemented | Focused workspace UI test passed |
| Opaque Colour surface and Zoom pill, improved colour wheel and swatches | Implemented | Focused six-theme colour-value and appearance checks passed; Karl's visual validation open |
| Vector layers | Removed at Karl's request | Legacy vector files convert to raster when memory permits |
| Mac and iPad native builds | Deferred | Source instructions only; requires Apple hardware and matching Qt kits |

The full combined UI suite has state-dependent failures and stalls. These are open issues; this pack is not a stable release. CPU, GPU and RAM performance has not been benchmarked, so no speed improvement is claimed.
