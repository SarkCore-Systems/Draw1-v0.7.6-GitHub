# Draw1 changelog

Notable changes to Draw1 are recorded here.

## [0.7.6] - Picture layout, reference panel and colours

- Refined workspace docking for movable panels and the toolbar, with a visible snap outline, overlap avoidance, smaller-window bounds and saved positions. Reset workspace layout restores the supplied wide-window panel and puck arrangement.
- Made the selected tool easier to spot, opened Brushes with Tip and feel collapsed, made Colour and the centred Zoom pill opaque, strengthened colour swatch outlines and increased colour wheel gradient resolution without changing selected colour numbers.
- Removed the duplicate Paper Layout dropdown; Picture layout now controls orientation for both standard and paper pictures.

- Removed vector layer creation, path editing and vector input from the retained v0.7.6 working build at Karl's request. Older v3 vector layers convert to raster on open when memory allows. Keep the original file and save a new copy.

- Added Horizontal and Vertical choices to standard and paper New picture setup.
- The toolbar Reference button now shows or hides the panel; Open inside the panel selects an image.
- Brightened the built-in Colour panel swatches while retaining custom colours and saved artwork.

## [0.7.5] - Radial guide visibility

- Changed radial spokes from faint orange to more visible blue, with stronger opacity and 1.5 px width. Matched the unlocked centre pin outline. Drawing behaviour is unchanged.

## [0.7.3] - Workspace and colour controls

- Updated tool order, reference access and cursor, panel resizing, CMYK mixing and one-use tool behaviour. See docs/v0.7.3-instructions.md.

- Renamed Move to Mesh, cleared mesh overlays on completion and document replacement, and preserved layered document print density across save and reopen. Oversized raster imports report the editor limit.

## [0.7.2] - Paper pictures

- Start an A3 or A2 paper picture with 300, 600, 1200 or 2400 DPI.
- Draw using round ink, zoom to native pixels, undo and redo, save editable strokes, and produce an actual-size print PDF.

## [0.7.1a] - Colour workspace trial

- Added an optional Colour panel editor, custom palette tabs, and reference image swatches.
- Added a quick colour wheel at the pointer with Shift+C. Pin the wheel to keep it open and drag its header to position it.
- Added **Custom colour workspace** in Settings → General. Turning it off restores the standard Colour panel and keeps your saved custom setup available.
- Added a separate reference viewer. Open a local image from File or Colour, zoom with the mouse wheel, and drag to pan.
- Right-click a colour in the reference viewer to use it as the active brush colour, including after zooming or panning.

## [0.7.0] - Unreleased

### Improved

- In Dual Monitor mode, Brushes, Colour and Layers line up at the right edge of the left display when the drawing window is on the right display. They move to the opposite display when the drawing window changes displays.
- Reorganised the toolbar into the requested six groups with five high-contrast separators, a `ver. 0.7.0` label, fixed Fit placement, red action icons and a constant Dual Monitor label. Added an outline Triangle tool using the existing paint and undo path. The test candidate is separate from the existing Windows package. Custom keyboard and mouse mappings remain pending.
- Removed the unrelated Sketchbook/Autodesk non-affiliation sentence from the About dialog; retained Qt LGPL and third-party notices.
- Added magnetic 8 px spacing for aligned Brush, Colour and Layers panels when their edges come within 20 px. Raised the puck cluster above these panels while keeping modal overlays above it. Added UI coverage; Windows Release build and all 10 CTest suites pass. Created a separate Windows x64 test candidate with a verified 1,469-file manifest.
- Enforced the Qt 6.12 minimum version at CMake configuration time.
- Made the UI test validate both demonstration and non-demonstration builds.
- Updated Windows build and verification notes for the Qt 6.12.0 result.
- Added Clone Brush to the Brush Library, with pressure-aware shared brush spacing, a temporary source marker, aligned sampling, active-layer or visible-layer sampling, scale, rotation and edge handling.
- Added an immutable per-stroke sample snapshot, bounded memory preflight, selection-aware dab coverage and transactional undo/cancel behaviour.
- Added a bounded ZIP reader on a seekable `QIODevice`; it avoids an in-memory archive copy and rejects oversized, duplicate, unsafe, encrypted, linked, multi-disk and unsupported entries.
- Added bounded OpenRaster archive reading into an isolated `DocumentSnapshot`, with stored-first MIME validation, safe XML metadata parsing, bounded PNG decode, cancellation/progress callbacks and conservative staging-memory checks.
- Added OpenRaster tests for XML structure, malicious DTDs, path checks, MIME rules, PNG dimensions/decode limits, snapshot import, cancellation and memory refusal. Session export and real-world round trips remain planned.
- Added safe document snapshots and an undoable document-state replacement with validation and a prospective memory cap; failed or over-budget replacements leave the current document untouched.
- Connected `.ora` Open through the in-app worker and resource coordinators. The UI reports progress, drops results after document edits or replacement, and commits valid snapshots as one undoable change. UI tests cover successful import/undo and damaged-archive preservation.
- Added OpenRaster to the Open dialog with progress and Cancel controls, and documented import limitations. OpenRaster export and warning review remain planned.
- Added a small all-layers visibility toggle beside Clipping Mask. It shows all layers when any are hidden and hides all when they are all visible. Row eye buttons are green for visible layers and red for hidden layers; bulk visibility changes recomposite once.
- Replaced the toolbar's Maximise/Restore control with a Dual screen mode toggle. It moves the panels to the other display and can bring them back while restoring the main window's previous maximised or windowed state.
- Added a persistent red "BETA version only" badge to the toolbar and matching window-title text until a non-beta release is prepared; the toolbar grip remains independent.
- Added a per-user scratch store for pixel/mask undo records, with checksummed atomic blobs, C:/D: fallback on Windows, the macOS cache path, background spill/load tasks and Settings controls. Active canvas pixels remain in RAM; macOS runtime validation remains outstanding.
- Corrected `build-windows.bat` to force a non-demo Release build and exclude test executables from the portable package.
- Repaired `test.bat` so it creates an isolated Qt 6.12 test build, loads the Qt and Visual C++ runtimes, and runs all registered suites.
- Removed MSVC variable-shadowing warnings in the stroke shaper, canvas, colour wheel, guide overlay and engine tests.
- Added a portable launcher, packaged user guide, SHA-256 manifest generator and NSIS installer build wrapper.
- Added a self-extracting, single-file portable beta launcher alongside the standard installer.

### Verification

- Qt 6.12.0/MSVC 2022 Release build completed with `DRAW1_DEMO=OFF`.
- On 05/11/2026 the Windows Qt 6.12.0/MSVC 2022 Release build completed; all eight registered CTest suites passed. The scratch UI settings test, blob integrity checks and pixel undo round-trip passed.
- The repaired `test.bat` configured and built `build\windows-tests`; all five suites registered at that time passed on 04/11/2026 with no compiler shadowing warnings in the rebuilt sources.
- Clone-specific engine routing and Brush Library UI checks pass. The full UI suite reports 44 passed, 0 failed, 1 skipped.
- All 1,468 portable package files passed SHA-256 manifest verification; packaged executable matches the Release build.
- NSIS produced an unsigned 0.7.0 installer. This proves compilation only, not installation, upgrade or uninstall behaviour.
- On 10/11/2026, rebuilt the Windows x64 Release app with the beta header and compiled the unsigned Setup and self-extracting Portable executables. The installer was not run and the portable app was not launched in this packaging pass.
- A temporary-profile launch opened `Untitled - Draw1 0.7.0`; screenshot capture timed out, so visual startup inspection remains incomplete.

### Still planned

- OpenRaster import/export.
- Signed Windows candidate, package save/open, installer install/upgrade/uninstall, recovery, physical pen, two-monitor and performance verification.
- Native macOS build and runtime verification on the Mini Mac.

## [0.6.0]

See the preserved v0.6.0 source and release notes. They remain unchanged.

### Draw1 P1 candidate work (16/11/2026)

- Added Save/Discard/Cancel protection before modified pictures are replaced by New or Open. Save As cancellation, failed Open and Cancel keep the current document.
- Corrected optional secondary scratch-root configuration: Windows now uses the Qt user cache as its primary root and accepts an explicit `DRAW1_SCRATCH_ROOT`, without guessing a `D:/Users/...` profile.
- Added New/Open regression coverage and a repeatable scratch benchmark runner.
- Verified the Qt 6.12 / Visual Studio 2022 Release build, all 10 CTest suites, a 1,468-file portable manifest and matching executable hash. The unsigned installer compiled.
- Measured fluid core, worker, scratch I/O, process CPU/RAM, and idle GPU counters. Fluid remains experimental and too slow for interactive integration.
- Candidate evidence: `docs/P1-CANDIDATE-TEST-AND-PERFORMANCE-REPORT.md`. `VERSION` stays 0.7.0 and release status remains NO-GO.

## Draw1 v0.7.0 Community Source Pack (02/12/2026)

- Added the owner-authorized Draw1 Free Community and No-Resale Licence v1.0 for this separate source pack.
- Allowed artists to sell original artwork they create using Draw1.
- Prepared Windows and macOS build and contribution documentation.
- No drawing behaviour or product version change was made.
## [0.7.4] - First vector layer (development)

- Added editable vector paths for freehand drawing, line, box, triangle and oval in a separate v0.7.4 source pack.
- Added vector layer creation, path restyling and path deletion. `.draw1` format v3 stores paths; v1/v2 loading is retained.
- Vector opacity, blend modes, clipping, masks and transforms remain deferred. Windows verification details are recorded in `Draw1Build/draw1_memory.md`.


- v0.7.6: Selected canvas tools now remain active after use; Windows build verified, interactive testing pending.
