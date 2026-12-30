# Draw1 development memory

Append a dated entry after completed implementations, verified corrections, approved architecture changes, or significant milestones. Preserve earlier entries and record unknowns without inference.

## Entry OSS-TRANSITION-AUDIT-001

- Date: 02/12/2026
- Completion time: 17:20:30
- Time zone: Pacific/Auckland (NZDT, UTC+13)
- Development version: Draw1 v0.7.0 per VERSION; working folder says v0.8.0
- Status: Documentation audit implemented; build not verified; legal transition proposed, not approved
- Change ID: OSS-TRANSITION-AUDIT-001
- Developer: OpenAI Codex (Bob), AI-assisted inspection and drafting
- Human requester/reviewer: Karl; acceptance not yet recorded
- Implemented: Transition report, licence comparison and non-binding GPLv3 recommendation, macOS build guide, draft contribution/governance/provenance files, About the Author draft
- Files/modules: docs/OPEN-SOURCE-TRANSITION-REPORT-v0.7.0.md; docs/MACOS-BUILD.md; root community documents; docs/open-source-transition; Draw1Build/draw1_memory.md
- Why: Record rights, dependencies, governance, version and platform build findings before a public transition
- Decisions: Keep version 0.7.0; do not guess away folder mismatch; leave proprietary LICENSE unchanged; label draft documents; describe Mac build without claiming verification
- Problems found: No Git history; ownership and asset provenance unverified; nested PPMd/unRAR licence texts; macOS workflow configured but no run; folder/version mismatch
- Problems resolved: Added evidence-bounded report and Mac build guide
- Testing: Read-only repository inspection and official OSI, Apache, GNU, Mozilla and Qt source review
- Results: No application tests, build, Actions run, or native Mac runtime test
- Build verification: Not performed; documentation-only milestone
- Outstanding: Verify rights holders/consent, contributor history, assets/trademarks, Qt/package compliance, nested dependencies, licence approval, security contacts, version mismatch, CI and physical Mac testing
- Dependencies: Qt 6.12, zlib 1.3.2, minizip-ng 4.2.2, Windows/macOS packaging, GitHub workflow
- Git commit/PR: None; no Git metadata in this working copy




## Entry OSS-NORESALE-PACK-001

- Date: 02/12/2026
- Completion time: 18:09:12
- Time zone: Pacific/Auckland
- Development version: Draw1 v0.7.0
- Change ID: OSS-NORESALE-PACK-001
- Developer: OpenAI Codex (Bob), AI-assisted source-pack preparation
- Human author and rights holder: Karl J. Fox, who confirms he is the author and person behind SarkCore Systems and authorizes the no-resale model
- Implemented: Separate Windows/macOS community source pack; custom free-use, no-resale licence; artist-output exception; GitHub-ready documents and contribution terms; Mac build guide; first-party source notice updates
- Why: Let people use, build, modify, share, and contribute to Draw1 free of charge while prohibiting paid Draw1 software distribution; allow artists to sell their own artwork
- Decisions: Source-available, not OSI Open Source; retain product version 0.7.0; preserve donor folder; keep third-party licences separate; artists may sell original artwork made with Draw1
- Files/modules: prepared sibling source pack; no application behaviour changes intended
- Tests: clean Qt 6.12.0/MSVC 2022 build succeeded; all 10 CTest suites passed. No physical Mac build available.
- Build verification: Windows test build verified; macOS not verified
- Outstanding: qualified legal review of custom licence; Qt/package obligations review; GitHub Actions run; physical Mac build/runtime; review nested third-party materials
- Git commit/PR: none; donor copy has no Git metadata



## Entry OSS-SOURCE-SHARING-002

- Date: 02/12/2026
- Completion time: 18:19:58
- Time zone: Pacific/Auckland (NZDT)
- Development version: Draw1 v0.7.0
- Change ID: OSS-SOURCE-SHARING-002
- Developer: OpenAI Codex (Bob), AI-assisted licence/document update
- Human author and rights holder: Karl J. Fox; authorized the no-resale licence and source-sharing requirement
- Implemented: Updated the Draw1 Free Community and No-Resale Licence to require complete corresponding source for every compiled shared version, including original Draw1 source and modifications, at no charge; updated README and transition report
- Why: Ensure people receiving a compiled build can study, modify, build, and contribute using its exact source
- Decisions: Source must accompany the build or be available through a clearly identified no-charge download at distribution time; artists may still sell their original artwork
- Tests: Documentation/licence review only; prior clean Windows Qt 6.12.0/MSVC 2022 build and 10/10 CTest suites remain applicable because this change changes no source or runtime code
- Build verification: No new build required for this documentation-only licence update; macOS remains unverified
- Outstanding: Qualified New Zealand legal review before public distribution; GitHub Actions and physical macOS validation remain pending
- Git commit/PR: none; pack is a local source snapshot


## Entry V070-TOOLBAR-REDESIGN-001

- Date: 02/12/2026
- Completion time: 21:46:01
- Time zone: Pacific/Auckland (NZDT, UTC+13)
- Development version: Draw1 v0.7.0
- Change ID: V070-TOOLBAR-REDESIGN-001
- Developer: OpenAI Codex (Bob), AI-assisted implementation
- Human requester/reviewer: Karl authorized the redesign; review of this implementation is pending
- Status: Toolbar layout and Triangle tool implemented, Release build verified, and automated tests passed; keyboard/mouse remapping remains outstanding
- Implemented: Replaced BETA with `ver. 0.7.0`; arranged six groups in the requested order; added five strong dividers; placed Fit between Minimise and Full; labelled Mirror Z while preserving top/bottom behaviour; added red Undo/Redo/Eraser/Fill accents, green Save icon, and an outline Triangle tool with Shift equilateral constraint. Added a separate Windows test candidate and screenshots.
- Files/modules: qml/TopBar.qml; qml/Main.qml; qml/MenuPopup.qml; src/ui/Session.h; src/ui/Session.cpp; src/ui/CanvasItem.cpp; src/ui/ImageProviders.cpp; tests/tst_ui.cpp; CHANGELOG.md; docs/specs/2026-12-02-draw1-v0.7.0-toolbar-and-input-layout-design.md; docs/IMPLEMENTATION-PLAN-v0.7.0-TOOLBAR-REDESIGN.md; docs/verification/Draw1-v0.7.0-toolbar-redesign; dist/Draw1-v0.7.0-toolbar-redesign-candidate
- Why: Apply the requested toolbar fix in the designated v0.7.0 community source pack after the draft design phase had left the application unchanged
- Technical decisions: Appended Triangle to the existing tool enum to preserve earlier numeric values; reused the existing shape-preview, paint, and undo path; retained the current theme and scrollable toolbar; separated the new candidate from the existing beta package
- Problems encountered/resolved: Updated stale beta and button-order test assumptions; made UI test clicks scroll controls into view; reset toolbar scroll before order assertions; allowed Session to select the appended Triangle enum value
- Testing: Windows x64 Release build with Qt 6.12.0/MSVC 2022 and DRAW1_DEMO=OFF; final CTest run passed 10/10 suites. Full UI suite reported 84 passed, 0 failed, 1 skipped. Toolbar/order/Triangle, full-screen and simulated dual-screen checks passed. Screenshots captured for flat, right-side groups, and upright toolbar.
- Build verification: Passed. Candidate executable copied from the verified non-demo Release build; manifest regenerated for 1,469 package files.
- Outstanding: Custom all-command keyboard and mouse layout with XButton1/XButton2; physical two-monitor and thumb-button mouse verification; native macOS build/runtime; Karl's review. One first full CTest run failed from stale test scroll state; final complete run passed.
- Dependencies/affected modules: Qt Quick toolbar, Session tool enum, CanvasItem shape generation, vector icon provider, QML menu, UI tests; Qt 6.12.0, MSVC 2022
- Git commit/PR: None; no commit or PR created


## Entry V070-ABOUT-ATTRIBUTION-CLEANUP-001

- Date: 02/12/2026
- Completion time: 22:26:52
- Time zone: Pacific/Auckland (NZDT, UTC+13)
- Development version: Draw1 v0.7.0
- Change ID: V070-ABOUT-ATTRIBUTION-CLEANUP-001
- Developer: OpenAI Codex (Bob), AI-assisted correction
- Human requester/reviewer: Karl requested removal; correction verified in the About UI
- Status: Implemented, Release build verified, and targeted UI test passed
- Implemented: Removed the unrelated sentence about Sketchbook/Autodesk from the About footer. Kept the Qt LGPL and third-party notices.
- Files/modules: qml/AboutDialog.qml; tests/tst_ui.cpp; CHANGELOG.md; docs/verification/Draw1-v0.7.0-toolbar-redesign/TEST-REPORT.md; dist/Draw1-v0.7.0-toolbar-redesign-candidate/Draw1.exe and RELEASE-MANIFEST.json; screenshots/draw1-about.png
- Why: The product's About panel did not need to mention unrelated drawing software or its publisher.
- Technical decisions: Changed only the About footer; preserved required dependency/licence notice text; did not alter references in historical or technical documents.
- Problems encountered/resolved: Added a stable object name and UI assertions so the retained Qt notice and removed names are checked directly.
- Testing: Qt 6.12.0/MSVC 2022 Windows x64 Release build; `settingsThemesAndAbout` passed (3 passed, 0 failed, including setup/cleanup). Screenshot visually confirms the sentence is gone.
- Build verification: Passed; refreshed non-demo v0.7.0 candidate executable and manifest. Candidate hash matches the build; all 1,469 manifest entries remain listed.
- Outstanding: The separate custom keyboard/mouse mapping work remains pending as recorded in the prior entry.
- Dependencies/affected modules: Qt Quick About dialog, UI test; Qt 6.12.0, MSVC 2022.
- Git commit/PR: None; no commit or PR created

## Entry V070-PANEL-MAGNET-PUCK-001

- Date: 07/12/2026
- Completion time: 19:02:40
- Time zone: Pacific/Auckland (NZDT, UTC+13)
- Development version: Draw1 v0.7.0
- Change ID: V070-PANEL-MAGNET-PUCK-001
- Developer: OpenAI Codex (Bob), AI-assisted implementation
- Human requester/reviewer: Karl requested magnetic navigation panels and visible pucks; review pending
- Status: Implemented, Windows Release build verified, and automated tests passed
- Implemented: Added opt-in sibling edge snapping to Brush, Colour and Layers panels, using an 8 logical pixel gap, 20 pixel snap threshold, and 24 pixel minimum perpendicular overlap. Added explicit puck-cluster stacking above navigation panels and below the adjustable-grid preview and global overlay.
- Files/modules: qml/Movable.qml; qml/Main.qml; tests/tst_ui.cpp; CHANGELOG.md; docs/specs/2026-12-07-draw1-v0.7.0-panel-magnet-blueprint.md; docs/specs/2026-12-07-draw1-v0.7.0-panel-magnet-implementation.md; docs/specs/2026-12-07-draw1-v0.7.0-panel-magnet-instructions.md; dist/Draw1-v0.7.0-panel-magnet-puck-candidate/Draw1.exe; dist/Draw1-v0.7.0-panel-magnet-puck-candidate/CANDIDATE-NOTES.txt; dist/Draw1-v0.7.0-panel-magnet-puck-candidate/RELEASE-MANIFEST.json
- Why: Navigation panels were harder to arrange without magnetic alignment, and the puck cluster could render below a resource panel.
- Technical decisions: Snapping is opt-in by `snapGroup`, only applies to visible docked siblings sharing a parent and group, chooses the nearest aligned edge, and uses existing position clamping and save-on-release. The puck cluster is assigned top-level z 10: above navigation panels and z 4 drawing handles, below the z 35 adjustable-grid preview and z 100000 window overlay. No dependencies or file format changes.
- Problems encountered/resolved: Initial red UI tests reproduced the 4 px residual edge gap and equal puck/panel z values. A follow-up layering assertion caught z 60 covering the adjustable-grid preview; the puck layer was refined to z 10. A broad git status could not be obtained because the source pack directory is not a Git repository.
- Testing: New UI tests `navigationPanelsMagnetizeWhenNear`, `navigationPanelsDoNotMagnetBeyondRange`, and `puckClusterStacksAboveNavigationPanels` passed (3 test cases plus setup/cleanup). The puck test verifies it is above both navigation panels and below the adjustable-grid preview. Existing `panelsCanBeMovedFoldedAndClosed`, `panelsCanLeaveTheWindow`, `panelsCanBeStretched`, and `foldingColourPanelDoesNotMoveLayers` passed. Final full CTest passed 10/10; UI suite passed. Offscreen UI regression tests emit existing warnings for deliberate pointer moves beyond window bounds.
- Build verification: Passed full Windows x64 Release build using Qt 6.12.0/MSVC 2022, `DRAW1_DEMO=OFF`.
- Outstanding: Karl's visual review on the target display setup; real multi-monitor interaction was not manually exercised. The packaged test candidate was checksum-verified but not manually launched for visual inspection.
- Dependencies/affected modules: Qt Quick movable panels and UI tests; no new dependencies. Existing panel persistence, detach and resize paths remain covered by passing tests.
- Candidate package: Created as a new sibling, preserving the earlier toolbar candidate. Manifest verification passed for all 1,469 packaged files; candidate executable SHA-256 matches the verified build executable.
- Git commit/PR: None; this source pack is not a Git repository

## Entry V070-DUAL-MONITOR-PANELS-001

- Date and completion time: 07/12/2026, 20:43:25
- Time zone: Pacific/Auckland (NZDT, UTC+13)
- Development version: Draw1 v0.7.0
- Change ID: V070-DUAL-MONITOR-PANELS-001
- Implemented by: OpenAI Codex (Bob)
- Human requester and reviewer: Karl J. Fox requested the placement. Acceptance is pending.
- Status: Implemented. Windows Release build verified. Automated tests passed. Test candidate packaged.
- Why: Dual Monitor placed the panel row at the far left of the left display, away from the drawing window on the right display.
- Implemented: In Dual Monitor, Brushes, Colour and Layers line up at the right edge of the left display, using a 12 logical pixel margin. If the drawing window changes displays, the detached panels follow to the other display. Resetting the panel layout exits the active mode.
- Files and modules: `qml/Main.qml`, `tests/tst_ui.cpp`, `tests/fixtures/dual-monitor-offscreen.json`, `CMakeLists.txt`, `CHANGELOG.md`, and the three `docs/specs/2026-12-07-draw1-v0.7.0-dual-monitor-*.md` files.
- Technical decisions: Use the Qt drawing window's screen and virtual desktop geometry. Retain the existing selection of the largest other display and reuse the existing detached panel windows. No new dependencies or settings format changes.
- Problems encountered and resolved: The original placement left the rightmost panel 532 px from the display edge in the test arrangement. Placement now meets the intended 12 px margin. The test also confirms both directions and toggling back to single-monitor mode.
- Testing and build: Windows x64 Release built with Qt 6.12.0 and MSVC 2022, with `DRAW1_DEMO=OFF`. CTest passed all 11 suites. The dedicated two-display test used unequal display sizes and a negative, vertically offset left origin.
- Candidate: `dist/Draw1-v0.7.0-dual-monitor-candidate`. All 1,469 manifest entries passed checksum verification. The packaged executable matches the Release build and started offscreen with the shipped Qt runtime and an isolated profile.
- Outstanding: Physical display placement, mixed display scaling and native macOS remain unverified. A display narrower than the panel row may require manual repositioning.
- Git commit or PR: None. This source pack is not a Git repository.

## Entry V071A-REFERENCE-PICKER-001

- Date and completion time: 11/12/2026, 07:55:48
- Time zone: Pacific/Auckland (NZDT, UTC+13)
- Development version: Draw1 v0.7.1a
- Change ID: V071A-REFERENCE-PICKER-001
- Implemented by: OpenAI Codex (Bob). Karl J. Fox requested the change; human review is pending.
- Status: Implemented, Windows Release built and targeted UI behaviour tested. Full UI rerun passed.
- Change: Right-click a reference image to choose the brush colour, including after zoom and pan. Empty margins and fully transparent pixels leave the colour unchanged.
- Files and modules: `src/ui/ReferenceImageItem.h`, `src/ui/ReferenceImageItem.cpp`, `src/ui/AppSetup.cpp`, `qml/ReferenceViewer.qml`, `CMakeLists.txt`, `tests/tst_ui.cpp`, README, changelog and reference viewer guides.
- Technical decisions: A background worker loads one bounded image preview for display and pixel sampling. Geometry maps the pointer to its pixel. The existing session colour setter applies the colour.
- Problems: The first complete CTest run reported a UI failure without an assertion in its log. The subsequent separately logged complete UI run passed. The initial failure remains unexplained.
- Testing: Targeted reference viewer test passed, including colour picking at fit and after zoom and pan, transparency, margins and unchanged canvas. Full UI run on 11/12/2026 recorded 92 passed, zero failed and two skipped. The prior full CTest run passed the other ten suites but failed UI.
- Build verification: Windows Release built with Qt 6.12 and MSVC. The portable candidate manifest verified 1,479 files, started with bundled runtimes in an isolated profile, and its executable hash matches the build.
- Candidate: `dist/Draw1-v0.7.1a-reference-picker-candidate`.
- Outstanding: Karl's review, physical input and macOS verification. The earlier full-suite UI failure is unexplained.
- Dependencies or affected modules: Qt Quick reference viewer, task coordinator and session colour. No new dependency.
- Git commit or PR: None. The source pack is not a Git repository.

## Entry V071A-COLOUR-WORKSPACE-001

- Date and completion time: 07/12/2026, 21:26:14
- Time zone: Pacific/Auckland (NZDT, UTC+13)
- Development version: Draw1 v0.7.1a
- Change ID: V071A-COLOUR-WORKSPACE-001
- Implemented by: OpenAI Codex (Bob)
- Human requester and reviewer: Karl J. Fox requested the trial, the off switch and the v0.7.1a label. Acceptance is pending.
- Status: Implemented. Windows x64 Release and automated UI tests verified. Portable test candidate packaged.
- Why: Give artists quicker access to colours, reusable custom palettes and a Colour panel they can arrange.
- Implemented: Drag and keyboard controls to reorder tools, controls to show or hide tools, custom palette tabs, local reference image swatches, a pin and drag quick colour wheel, and a single Settings switch. The saved workspace stays available after disabling it.
- Files and modules: `src/ui/ColourWorkspace.*`, `src/ui/AppSetup.cpp`, the Colour panel and new Colour workspace QML components, Main and Settings, toolbar and About version display, build and packaging scripts, the CMake target, UI tests, guides and version notes.
- Technical decisions: Reuse the Qt wheel, pointer tracker, preferences and in-app worker. Load supported reference formats locally, bound size and sample at up to 160 pixels per side. Add up to eight swatches per import. Show the full v0.7.1a label in the application and use the numeric 0.7.1 base for platform version fields that require numbers. No added dependencies.
- Problems encountered and resolved: Larger colour controls overlapped Layers in the first test. The docked Colour panel now scrolls while preserving room for default Layers. A screenshot exposed a hard-coded older toolbar version, now supplied by the application's version string.
- Testing: Checked drag order, hiding tools, tab switching, swatch editing, image colour extraction and transparent pixels, failed and cancelled image imports, saved-state reload, quick wheel placement and pin dragging, and the Settings switch. Existing folding, small-window colour swatch and dual-monitor checks passed. The toolbar text assertion and screenshots show v0.7.1a. Final CTest passed 11/11 suites on Windows Release with Qt 6.12.0/MSVC 2022 and `DRAW1_DEMO=OFF`.
- Candidate: `dist/Draw1-v0.7.1a-windows-x64`. All 1,479 manifest entries verified. Packaged executable matches the build and started offscreen using the bundled Qt and Visual C++ runtimes and an isolated profile. The unsigned installer was compiled and its version inspected.
- Outstanding: Physical pen input, native macOS, and installer install, upgrade and uninstall behaviour remain unverified. Karl's trial feedback is pending.
- Git commit or PR: None. This source pack is not a Git repository.

## Entry V071A-REFERENCE-VIEWER-001

- Date and completion time: 07/12/2026, 22:08:55
- Time zone: Pacific/Auckland (NZDT, UTC+13)
- Development version: Draw1 v0.7.1a
- Change ID: V071A-REFERENCE-VIEWER-001
- Implemented by: OpenAI Codex (Bob)
- Human requester and reviewer: Karl J. Fox requested a reference image with mouse zoom. Acceptance is pending.
- Status: Implemented, built and tested on Windows x64. Separate portable candidate verified.
- Why: Artists need to inspect a reference beside the drawing without changing the drawing itself.
- Implemented: File and Colour routes to a single reference viewer. It opens at Fit, zooms towards the mouse pointer, pans on drag, and can move or pop out like other panels. Closing it releases the image. The image is kept outside the artwork and saved file.
- Files and modules: `qml/ReferenceViewer.qml`, `qml/Main.qml`, `qml/MenuPopup.qml`, `qml/ColorPanel.qml`, `qml/ColourPalettes.qml`, `qml/qml.qrc`, `tests/tst_ui.cpp`, the changelog, guides and three reference viewer specification files.
- Technical decisions: Use the existing Qt Quick file dialog and floating panel. Decode asynchronously with a 2,560 px preview size limit and the shared image cache disabled. Zoom and pan alter display geometry only. No new dependencies.
- Problems encountered and resolved: Qt warned that automatic aspect fitting and the viewer's size bindings could recalculate each other. The viewer now uses one shared scale for width and height. A targeted check fails on a binding warning from the viewer.
- Testing: Verified File entry, wide and tall fixtures, pointer-centred zoom, pan, Fit, closing, and unchanged canvas zoom, layer count and pixels. The first complete run reported a UI failure without diagnostics. A detailed rerun recorded 92 passes, no failures and two skips. The final CTest rerun passed all 11 suites.
- Build and package: Windows Release with Qt 6.12.0 and MSVC 2022. `dist/Draw1-v0.7.1a-reference-viewer-candidate` matches the build and passed verification for all 1,479 package files. It started with its bundled runtimes in an isolated profile.
- Outstanding: Native macOS and physical input testing remain pending. This increment provides a portable candidate. The earlier installer belongs to its own build.
- Git commit or PR: None. This source pack is not a Git repository.

## PRINT-072-001 — Draw1 v0.7.2 native-resolution paper pictures

Completion time: 11/12/2026 10:04:34 +13:00 Pacific/Auckland.
Status: implemented, Windows build verified, automated tests passed. Physical print validation and human acceptance pending.
Developer and implementer: Bob (OpenAI Codex). Karl J. Fox approved option B and version 0.7.2. Karl is the intended human reviewer. No acceptance of this build is recorded.
Purpose: create A3 and A2 pictures at 300, 600, 1200 or 2400 DPI, draw at native coordinates and print at the selected pitch.
Files and modules: VERSION, CMakeLists.txt, src/main.cpp, src/ui/AppSetup.cpp, src/ui/PaperCanvas.*, qml/Main.qml, NewCanvasDialog.qml, PaperWindow.qml, AboutDialog.qml and qml.qrc, README, CHANGELOG, build and user instructions, print design documents, tests/tst_ui.cpp and tests/verify_paper_pdf.py.
Decisions: a separate modal paper workspace stores opaque round ink strokes in native pixel coordinates. A viewport-sized preview caches incremental marks. Printing rasterises occupied 512-pixel tiles. PDF output runs on a worker with an immutable snapshot. Atomic paper-file saves preserve sheet, DPI, colour, width and points. Desktop printing uses Qt PrintSupport and Widgets. Standard layered documents continue using the previous raster engine.
Problems resolved: the old dense engine has an 8192-pixel cap and requires whole-page buffers. A2 at 2400 DPI exceeds two billion pixels. Fixed a missing QImage header and a Qt Quick message-dialog signal during compilation/startup testing. Independent PDF inspection detected slight rescaling from Qt's integer-point sheet dimensions. Export now preserves native pitch.
Verification: Windows x64 Release, MSVC 2022, Qt 6.12.0, CMake; all 11 CTest suites passed, including dual-monitor layout. The paper UI test exercised all eight presets, drawing, undo/redo, save/reopen and export. Independent pypdf/Pillow inspection checked page size, exact pixel pitch, a one-pixel dot near the far edge and a blue line across the tile seam for every combination. Highest resolution 39685 x 56126. Sampled peak working set 143.9 MiB for the UI test process with sparse marks. This measurement does not cover dense paintings.
Package: verified the exact portable executable created a window titled Untitled - Draw1 v0.7.2. Matched 1471 manifest entries. Built unsigned Windows installer and verified portable manifest; installer installation not exercised. Portable EXE SHA256 D7D15D1AEFABB046C05CE3DF5AF866D38151AF9A09979496BCD6FC47B10E8F6E. Installer SHA256 A4F8D5CAA7A5A6C06385F4211ACE62FDF511EF5AAF6F3D8F1870589628186DE5.
Outstanding: physical printer/driver results, macOS build and native interaction, dense-artwork performance and human acceptance. Paper pictures currently support a single white sheet with round ink; layered raster brushes, masks and other classic tools are outside this paper workspace. Editable paper pictures use .d1paper.
Base: separate v0.7.1a community source pack. Dependencies: Qt Quick, Gui, PrintSupport and Widgets on desktop; Python libraries are used only for independent test inspection. Git/PR: local source pack without Git metadata; no commit, PR or publication.
## WORKSPACE-073-001 — Draw1 v0.7.3 workspace and resolution correction

Date and completion time: 11/12/2026 17:47:50 +13:00 Pacific/Auckland.
Version and status: Draw1 v0.7.3, implemented, Windows build verified and automated tests passed. Human validation and stable release deferred.
Developer and implementer: Bob (OpenAI Codex). Karl J. Fox directed the changes and is the intended human reviewer. No acceptance by Karl is recorded.
What changed: removed the ribbon version badge, added Reference and two dividers, moved Brush between Fill and Line, added panel and dialog resizing, added CMYK colour mixing, removed the Colour panel Wheel shortcut, and drew a reference arrow and crosshair cursor. Picker, Fill, Eraser, Pan, Mesh and selections return to Brush after a successful use. Shape tools stay selected. Renamed the Move control to Mesh and mesh Apply to Done.
Resolution correction: new pictures and completed meshes clear mesh state. Editable .draw1 files retain layer pixels and print density. The save message reports pixel dimensions and DPI. Oversized raster imports report the layered editor limit before replacing the document.
Files and modules: VERSION, src/core/Document.*, src/ui/Session.*, CanvasItem.*, ReferenceImageItem.*, ImageProviders.cpp, ColourWorkspace.cpp, qml/Main.qml, TopBar.qml, FloatingPanel.qml, ColorPanel.qml, ReferenceViewer.qml, ColourLayoutEditor.qml, PopupResizeGrip.qml, BrushLibrary.qml, GalleryDialog.qml, SettingsDialog.qml, QuickColourWheel.qml, PaperWindow.qml, AboutDialog.qml and qml.qrc, tests/tst_ui.cpp, README.md, CHANGELOG.md, docs/v0.7.3-*.md and docs/INSTRUCTIONS.md.
Why and technical decisions: implement Karl's workspace requests and preserve the native painting resolution. An optional density trailer extends the editable format. Earlier files can load using embedded PNG density. The layered 8,192-pixel limit is explicit. The separate paper workspace handles larger A3/A2 print grids.
Problems encountered and resolved: stale mesh overlays, omitted document print density, silent scaling of oversized imports, and transient test state. Earlier interface runs exposed a preferences timing failure, fixed by waiting for the saved kit value before comparison. The grid preview test retains its apply-after-document-change check.
Testing and results: Windows MSVC 2022 / Qt 6.12.0 Release build. All 11 CTest suites passed, including UI and dual-monitor. Focused tests passed for toolbar order, resize, CMYK, single-use tools, Mesh Done/New picture, editable pixel-and-DPI save/reopen and existing grid behaviour. The packaged EXE opened as Draw1 v0.7.3. Print PDF inspection checked eight A3/A2 and DPI combinations.
Package: 1,471-file portable SHA-256 manifest verified. Unsigned Windows installer built. The package is under dist/Draw1-v0.7.3-windows-x64.
Dependencies and affected modules: Qt Quick, Gui, PrintSupport and Widgets on desktop. No new runtime dependency.
Outstanding issues: physical printing, native macOS execution, installer installation, dense painting performance and Karl's visual acceptance. The paper workspace has one white sheet and round opaque ink. Custom keyboard/mouse mapping, including two side thumb buttons, remains pending.
Git reference: the local pack has no .git metadata, commit or pull request. The function inventory is docs/v0.7.3-feature-inventory.md.
# VECTOR-074-001 — Draw1 v0.7.4 first vector layer

Date and time: 12/12/2026 17:27:37 +13:00 Pacific/Auckland. Status: Proposed.
Developer and implementer: Bob (OpenAI Codex). Karl J. Fox requested the feature and is the intended human reviewer.
Purpose and decisions: add editable freehand and basic shape paths in a separate v0.7.4 pack. See `docs/v0.7.4-vector-blueprint.md` for architecture, module critique, implementation instructions and tests. Preserve v0.7.3 and old `.draw1` file loading. Defer vector opacity, blend, clipping, masks and transforms.
Files/modules proposed: core layer and file format, document compositor, canvas input, Layers panel/model, tests, versioned docs and build scripts.
Problems, resolution, testing, build: implementation and verification pending. No commit or pull request; this local pack has no Git metadata.


## VECTOR-074-002 — Draw1 v0.7.4 first vector layer implementation

Date and completion time: 12/12/2026 17:43:50 +13:00 Pacific/Auckland.
Version and status: Draw1 v0.7.4, Implemented, Windows Build verified, automated Tested. Human visual validation pending; stable release deferred.
Developer and implementer: Bob (OpenAI Codex). Karl J. Fox requested the feature and is the intended human reviewer; no human acceptance is recorded.
What changed: created a separate v0.7.4 source pack, preserving v0.7.3. Added vector layers with freehand paths, lines, boxes, triangles and ovals; colour and width are taken from current controls. Layers panel creates vector layers and provides numbered path colour/width editing and deletion. Undo/redo covers path and layer operations. Mixed raster/vector compositing and thumbnails render at document coordinates. `.draw1` format v3 saves bounded paths and still loads v1/v2 raster documents.
Files and modules: VERSION, src/core/Types.h, Document.h/.cpp, src/ui/CanvasItem.h/.cpp, Session.h/.cpp, LayerModel.h/.cpp, ImageProviders.cpp, qml/LayerPanel.qml, tests/tst_engine.cpp, README.md, CHANGELOG.md, docs/INSTRUCTIONS.md, docs/v0.7.4-vector-blueprint.md, Draw1Build/memory.md and this record.
Why and technical decisions: provide a first editable vector slice with no per-layer full-canvas bitmap. Limit each vector layer to 10,000 paths and 1,000,000 points, and each path to 200,000 points. Reject nonfinite coordinates and invalid widths on creation and file load. Keep the existing composite preview. Unsupported raster tools on vector layers show a message. Vector clipping and masks are disabled in core.
Problems encountered and resolved: format v2 had no layer type or paths, so v3 adds both after existing layer fields. Earlier v1/v2 parsing remains intact. Guarded raster-only operations that would otherwise read a null vector image. Full implementation has not been assessed on macOS or with dense vector documents.
Testing and results: Windows MSVC 2022 / Qt 6.12.0 Release build. All 11 CTest suites passed on 12/12/2026, including engine, UI and dual-monitor layout. Focused engine tests passed for vector path creation, pixel rendering, restyling, deletion, undo/redo, v3 save/reopen and v2 loading. Existing v1 loading test also passed in the engine suite. The portable manifest verified 1,471 file hashes; the packaged EXE launched and stayed running for the five-second smoke check. Its sampled idle working set was 127.1 MiB; this is not a drawing performance benchmark. Portable EXE SHA-256: BC34ADB231027ADF9675C1BC4A48F8296D0036F61C17783437C43A7DFCB20455.
Package: dist/Draw1-v0.7.4-windows-x64. No v0.7.4 installer was built. macOS source build instructions remain in docs/MACOS-BUILD.md; no native macOS build or runtime test was performed.
Outstanding issues and deferred work: Karl's visual acceptance, live vector stroke/shape interaction on a physical pen, dense path CPU/RAM measurements, macOS build/runtime, physical printing and installer installation. Point/handle geometry editing is deferred; path colour, width and deletion are the current edit controls. Vector opacity, blend modes, clipping, masks and transforms are deferred. A vector layer below another layer cannot currently be merged down into vector data. No commit or PR; the local source pack has no Git metadata.
Dependencies: existing Qt Gui/Quick and CMake/MSVC stack; no new runtime dependency.

## VECTOR-074-003 — Draw1 v0.7.4 vector UI verification correction

Date and completion time: 12/12/2026 17:52:06 +13:00 Pacific/Auckland.
Status: Implemented, Build verified and Tested. Human visual validation pending.
Developer and implementer: Bob (OpenAI Codex). Karl J. Fox is the intended human reviewer; no acceptance is recorded.
What changed: added a dedicated vector_ui CTest entry and UI test for creating a vector layer, freehand drawing, Line, Box, Triangle, Oval, path restyling and deletion. The vector UI test starts with a fresh window because the main UI suite intentionally shares changing window and document state between cases. The main suite skips this case; the dedicated test runs it separately.
Files/modules: CMakeLists.txt, tests/tst_ui.cpp, docs/v0.7.4-vector-blueprint.md, Draw1Build/memory.md and this record. No application binary change after the v0.7.4 portable build.
Problem encountered and resolved: placing the new vector test at the end of the shared UI suite used state left by earlier tests and caused a crash in its assertion. An independent run passed. Isolating it as its own CTest case resolved the test-state dependency.
Testing and results: final CTest run passed 12/12 suites on Windows MSVC 2022 / Qt 6.12.0 Release, including vector_ui, the existing UI suite, engine and dual-monitor layout. Portable manifest rechecked: 1,471 files, 0 mismatches, version 0.7.4. Packaged EXE launch was verified in VECTOR-074-002. The v0.7.3 sibling pack still exists. No macOS build, physical pen test or Karl visual acceptance.
Outstanding and deferred: same as VECTOR-074-002. No Git commit or PR because this local source pack has no Git metadata.

## APPLE-074-001 — Draw1 v0.7.4 Apple source build handoff

Date and time: 13/12/2026 08:51:19 +13:00 Pacific/Auckland.
Version and status: Draw1 v0.7.4. Apple source kit prepared; macOS and iPad build/runtime unverified. No Apple release binary or IPA exists in this handoff.
Developer and implementer: Bob (OpenAI Codex). Karl J. Fox requested Mac and iPad versions and is the intended human reviewer. No Apple acceptance is recorded.
What changed: created separate Draw1-v0.7.4-Apple-Source-Build-Kit without overwriting the Windows-verified pack. Corrected the macOS build guide's old v0.7.0 label and Qt path. Added an iPad-only CMake target configuration, a Mac/Xcode simulator and device build script, iPad instructions and Apple handoff table. Same v0.7.4 source and existing licence.
Files and modules: Apple kit CMakeLists.txt, scripts/build-ipad.sh, docs/IPAD-BUILD.md, docs/MACOS-BUILD.md, APPLE-HANDOFF.md, README.md; project memory records. Existing macOS script and GitHub workflow were inspected.
Purpose and decisions: provide complete source for Mac users and a clearly labelled iPad evaluation route. Qt for iOS 6.12 requires Xcode and a Mac. A physical iPad build needs signing/provisioning; IPA export remains through Xcode. The iPad target specifies iPad device family. No iPad UI or Apple Pencil validation is claimed.
Problems encountered and resolved: Mac guide still named v0.7.0; corrected in the Apple kit. No Apple toolchain or configured Mac host is accessible from this Windows workspace, so no .app, .dmg or .ipa can be truthfully delivered as built.
Testing and results: Git Bash syntax checks passed for Mac/iPad build scripts. Windows guard checks correctly refused both scripts. Windows CMake static configuration of the Apple kit passed. These checks do not compile the Apple targets. Source kit VERSION is 0.7.4. The previously packaged Windows build remains separately verified; its tests do not validate Apple platforms.
Build status and outstanding: macOS and iPad builds deferred pending a Mac, matching Qt kits and Xcode. iPad simulator launch, physical device, Pencil pressure/palm rejection, sandboxed file I/O, panel layout, performance and signing remain untested. No Git commit or PR; these are local source folders.
Dependencies: existing C++20/Qt 6.12/CMake source; Apple build needs Xcode and Qt macOS/iOS kits. No new Draw1 runtime dependency.

## RADIAL-075-001 — Draw1 v0.7.5 radial guide proposal

Date and time: 13/12/2026 11:28:58 +13:00 Pacific/Auckland. Status: Proposed.
Developer/implementer: Bob (OpenAI Codex). Karl J. Fox requested blue radial lines and is the intended human reviewer.
Purpose, files and decisions: copy v0.7.4 into a separate v0.7.5 source pack. Change only radial spokes in src/ui/GuideOverlay.cpp and the unlocked centre pin in qml/Main.qml. The GPU and software overlays share computeLines. Use saturated blue with stronger opacity and a 1.5 px line. See docs/v0.7.5-radial-guide-blueprint.md for architecture, module review, implementation instructions, risks and tests.
Problems, resolution, testing, build, dependencies and Git reference: implementation pending; no new dependency proposed. No commit or PR exists in this local source pack.

## RADIAL-075-002 — Draw1 v0.7.5 blue radial guide implementation

Date and completion time: 13/12/2026 11:35:47 +13:00 Pacific/Auckland.
Version and status: Draw1 v0.7.5, Implemented, Windows Build verified, automated Tested. Karl's visual validation pending; stable release deferred.
Developer and implementer: Bob (OpenAI Codex). Karl J. Fox requested the visibility correction and is the intended human reviewer. No acceptance recorded.
What changed: copied the v0.7.4 source into a separate v0.7.5 pack; radial spokes changed from orange RGBA(255,170,40,70), 1.0 px to blue RGBA(22,119,255,210), 1.5 px. The unlocked centre pin outline is now #1677ff; the locked grey state is unchanged. GPU and software guide renderers use the same computeLines data. Drawing behaviour, mesh and perspective guides were not changed.
Files and modules: VERSION, src/ui/GuideOverlay.cpp, qml/Main.qml, tests/tst_ui.cpp, README.md, CHANGELOG.md, docs/INSTRUCTIONS.md, docs/v0.7.5-radial-guide-blueprint.md, Draw1Build/memory.md and this record.
Why and decisions: Karl could not see faint orange radial lines. A more opaque, slightly thicker blue line gives clearer visibility without altering symmetry calculations, input paths or persistent data. No new runtime dependency or image buffer. CPU/GPU/RAM impact was not benchmarked and no speed claim is made.
Problems encountered and resolved: radial lines originate in GuideOverlay::computeLines, shared by GPU and software implementations; changed once. The centre pin had a separate orange QML border and was aligned with the new blue. No build or test failure was recorded.
Testing and results: Windows MSVC 2022 / Qt 6.12.0 Release. All 12 CTest suites passed on 13/12/2026. The UI radial centre-pin test asserts blue spoke RGBA and 1.5 px width. The 1,471-file portable manifest verified with no hash mismatch; the packaged EXE launched and remained running in a five-second smoke test. EXE SHA-256: 11C166D189F5B956BB4189C340D32C6E8886494CE4E5D615AE3F44734AB13EEB.
Build/package: dist/Draw1-v0.7.5-windows-x64. No v0.7.5 installer or Apple binary was built. The v0.7.4 Mac/iPad source kit remains unchanged for Karl's planned Mac test.
Outstanding: Karl's visibility check on his screen, macOS/iPad build and interaction, physical printing, installer installation and dense painting performance. No Git commit or PR; this local source pack has no Git metadata.
Dependencies: existing Qt Gui/Quick, CMake and MSVC; no new dependency.

## APPLE-075-001 — Draw1 v0.7.5 Apple source handoff

Date and time: 13/12/2026 11:37:29 +13:00 Pacific/Auckland.
Version and status: Draw1 v0.7.5 source prepared; Apple build and runtime deferred. Windows build/test status is recorded in RADIAL-075-002. Karl's visual validation pending.
Developer and implementer: Bob (OpenAI Codex). Karl J. Fox requested blue radial guides and will test on his Mac. No Mac test result or human acceptance has been received.
What changed: created a separate Draw1-v0.7.5-Apple-Source-Build-Kit so Karl can test the same blue radial guide source on Mac. Included the macOS and iPad source build routes from the earlier v0.7.4 Apple kit, updated their version labels to v0.7.5, and kept the v0.7.4 Apple kit intact.
Files and modules: Apple kit CMakeLists.txt, scripts/build-ipad.sh, docs/MACOS-BUILD.md, docs/IPAD-BUILD.md, APPLE-HANDOFF.md, README.md, Draw1Build/memory.md and this record. Radial source files src/ui/GuideOverlay.cpp, qml/Main.qml and tests/tst_ui.cpp match the Windows-tested v0.7.5 pack by SHA-256.
Why and technical decisions: prevent Karl from testing obsolete orange lines in the v0.7.4 Mac kit. Keep both Apple kits versioned and separate. The iPad source route remains an evaluation path.
Problems and resolution: the existing v0.7.4 Apple kit predates the blue radial change; copied its Apple-specific build scaffolding into a v0.7.5 source kit and verified the radial files match the v0.7.5 Windows pack.
Testing and results: Git Bash syntax checks passed for Mac and iPad scripts; Windows CMake static configuration of the Apple kit passed. Windows v0.7.5 CTest passed 12/12 suites. Neither Mac nor iPad target was compiled or run; no .app, .dmg or .ipa exists from this kit.
Build status, outstanding and dependencies: Apple builds deferred pending Karl's Mac with Xcode and matching Qt macOS/iOS kits. Mac visual visibility, save/open and iPad Pencil, layout and sandbox behaviour are unverified. No new runtime dependency. No Git commit or PR; local source packs have no Git metadata.

## WORKSPACE-076-001 — Draw1 v0.7.6 proposal

Date and time: 13/12/2026 12:01:19 +13:00 Pacific/Auckland. Status: Proposed.
Developer/implementer: Bob (OpenAI Codex). Karl J. Fox requested Horizontal/Vertical New picture layout, a Reference panel toggle and more vibrant Colour panel swatches; Karl is the intended human reviewer.
Purpose and decisions: make orientation explicit for standard and A3/A2 paper pictures; preserve old portrait paper files when extending their format. Keep reference image state when toggling its panel. Change fixed swatches, not artwork, recent colours or user palettes. See docs/v0.7.6-new-picture-reference-colour-blueprint.md for architecture, module critique, implementation instructions and tests.
Files/modules proposed: qml/NewCanvasDialog.qml, PaperWindow.qml, ReferenceViewer.qml, Main.qml, TopBar.qml, ColorPanel.qml; src/ui/PaperCanvas.h/.cpp; tests, docs and versioned package.
Problems, resolution, tests, build, dependencies and Git: implementation pending. No new dependency planned; no commit/PR in this local source pack.

## WORKSPACE-076-002 — Draw1 v0.7.6 implementation and Windows verification

Date and exact completion time: 13/12/2026 12:17:33 +13:00 Pacific/Auckland. Development version: Draw1 v0.7.6. Status: Implemented, Windows Build verified, focused Tested; full UI suite and Karl's visual validation outstanding. Stable release deferred.
Developer and implementer: Bob (OpenAI Codex). Karl J. Fox requested the changes and is the intended human reviewer; no acceptance recorded. No other developer attribution is asserted.
What and why: New picture now offers Horizontal or Vertical for standard and A3/A2 paper pictures. The toolbar Reference button shows or hides the panel; Open inside the panel chooses the image. Built-in chromatic Colour swatches and starter recent colours are brighter. This addresses picture layout, panel access and colour visibility requests without changing saved artwork or user palettes.
Files and modules: VERSION; qml/NewCanvasDialog.qml, Main.qml, PaperWindow.qml, ReferenceViewer.qml, TopBar.qml, ColorPanel.qml; src/ui/PaperCanvas.h/.cpp and Session.cpp; tests/tst_ui.cpp and verify_paper_pdf.py; README.md, CHANGELOG.md, docs/INSTRUCTIONS.md, docs/v0.7.6-new-picture-reference-colour-blueprint.md; Draw1Build/memory.md and this file. Package: dist/Draw1-v0.7.6-windows-x64.
Technical decisions and dependencies: Standard picture orientation sorts width and height; paper orientation transposes A3/A2 dimensions. A new D1P2 paper header stores orientation; old D1P1 files load as portrait. PDF and printer orientation match the page. The reference image and zoom persist when its panel is hidden. Existing Qt 6.12/CMake/MSVC dependencies only; no new persistent full-page buffer or runtime dependency. CPU/GPU/RAM gains were not benchmarked.
Problems and resolution: the focused paper test initially inherited A2 and 2400 DPI from prior loops; it now selects A3 and 300 DPI explicitly. Full UI suite did not finish and showed failures in picture smoothness, brush selection and panel visibility; these are unresolved and may involve test state. The 11 other CTest suites passed.
Testing and results: Windows MSVC 2022/Qt 6.12 Release built. Focused UI tests passed for New picture, Reference panel toggle, swatches and paper presets, including D1P1 reopen and horizontal D1P2 save/reopen. PDF verifier passed nine native-resolution cases: A3/A2 at 300, 600, 1200 and 2400 DPI plus horizontal A3 at 300 DPI, checking page size, edge mark and tile seam. The 1,471-file portable manifest hashes passed; packaged EXE stayed running for five seconds. EXE SHA-256: 2CD967C3CE0B82D6E9D0977C9DA17BC2966343985CEE473CDE266891D7FC19EF.
Outstanding: full UI suite failures, Karl's visual check of colour and layout, Mac/iPad build and run, physical printing, installer installation and performance measurement. No Git commit or PR; this local pack has no Git metadata.

## ROLLBACK-076-003 — Draw1 v0.7.6 vector layer removal

Date and exact completion time: 14/12/2026 10:02:50 +13:00 Pacific/Auckland. Development version: Draw1 v0.7.6. Status: Implemented, Windows Build verified, focused Tested. Karl's visual validation and full general UI suite remain outstanding.
Developer and implementer: Bob (OpenAI Codex). Karl J. Fox requested the removal and is the intended human reviewer. No other developer contribution is assigned; no acceptance is recorded.
What and why: removed vector layer creation, path controls, public Session and Document vector editing commands, and vector pointer input. Raster drawing, layers and other v0.7.6 changes remain. Karl reported that the vector layer system did not work as expected and withdrew v0.7.7.
Files and modules: qml/LayerPanel.qml; src/ui/Session.h/.cpp, CanvasItem.h/.cpp, LayerModel.h/.cpp; src/core/Document.h/.cpp; CMakeLists.txt; tests/tst_engine.cpp and tst_ui.cpp; README.md, CHANGELOG.md, docs/INSTRUCTIONS.md, docs/v0.7.6-vector-removal-blueprint.md; Draw1Build/memory.md and this record. Package: dist/Draw1-v0.7.6-windows-x64.
Technical decisions and dependencies: v3 `.draw1` reading remains for compatibility. An old vector layer is rasterised at native picture size in memory, with a cumulative 512 MiB conversion cap; oversized conversion is refused with a clear message. Converted files are marked modified and users are prompted to save a new copy, preserving the original. New saves contain raster layers only. Existing Qt/CMake/MSVC dependencies; no new dependency. CPU/GPU/RAM gains were not benchmarked.
Problems and resolutions: v0.7.7 recursive folder deletion was rejected by automatic approval review. Its implementation entry was removed from the requested v0.7.7 `draw1_memory.md`; the folder is marked WITHDRAWN and remains on disk. The focused colour UI test failed after several other tests but passed in isolation; shared UI test-state is still open.
Testing and results: Windows MSVC 2022/Qt 6.12 Release built. Ten non-general-UI CTest suites passed. The engine suite includes legacy v3 vector conversion and raster save/reopen. Focused UI checks for raster layers, New picture, Reference panel and paper passed; colour swatches passed alone. The 1,471-file portable package manifest hashes verified; the packaged EXE stayed running for five seconds. EXE SHA-256: D12D616C25428C8DFB060E6D489C7CC8CF23FC42FC8B11BA8FBC3693BFBBAC42.
Outstanding: automatic deletion of withdrawn v0.7.7 folder, full general UI suite, Karl's visual check, Mac/iPad builds, physical printing, installer installation and performance measurement. No Git commit or PR; this local pack has no Git metadata.
## WORKSPACE-076-004 — Draw1 v0.7.6 workspace usability and default layout

Date and exact completion time: 14/12/2026 10:58:17 +13:00 Pacific/Auckland. Development version: Draw1 v0.7.6. Status: Implemented, Windows Build verified, focused Tested. Full combined UI suite and Karl's visual validation remain outstanding; stable release deferred.
Developer and implementer: Bob (OpenAI Codex). Karl J. Fox supplied the default-layout image and requested these controls; Karl is the intended human reviewer. No other implementation attribution or acceptance is asserted.
What and why: matched the wide-window default arrangement in `default layout.jpg`: Brushes and Reference at the upper left, puck beside the right-side Layers and Colour panels. Added magnetic placement for movable panels and toolbar, a release-position outline, overlap avoidance, detached-window edge/peer snapping, smaller-window bounds and saved positions. Settings now says Reset workspace layout. Strengthened selected tool appearance; Brushes opens with Tip and feel collapsed while preserving parameters; made Colour and the bottom-centre Zoom pill opaque; improved swatch outlines and colour wheel gradient; removed the duplicate Paper Layout dropdown while Picture layout still controls paper orientation. These address organisation, readability and usability without changing colour values or raster drawing data.
Files and modules: qml/Movable.qml, FloatingPanel.qml, Main.qml, ReferenceViewer.qml, TopBar.qml, BrushPalette.qml, IconButton.qml, ColorPanel.qml, NewCanvasDialog.qml and SettingsDialog.qml; src/ui/ColorWheelItem.cpp; tests/tst_ui.cpp; CMakeLists.txt; docs/v0.7.6-workspace-usability-blueprint.md, docs/FEATURE-REGISTER.md, docs/INSTRUCTIONS.md, README.md, CHANGELOG.md, Draw1Build/memory.md and this record. Package: dist/Draw1-v0.7.6-windows-x64.
Technical decisions, dependencies and performance: one QML candidate solver checks visible workspace peers during drag or resize; the preview is a lightweight rectangle, not a new GPU surface. Existing position settings remain in use. No new runtime dependency. CPU, GPU and RAM impact was not benchmarked and no speed gain is claimed.
Problems and resolutions: the broad UI suite retains state-dependent failures and stalls when run as one process; focused workspace tests were separated so their window/panel state does not contaminate other cases. A headless screenshot lacks normal fonts, so it verifies placement only. The new Picture layout choice was set explicitly in the paper preset test. The earlier reference instruction was corrected to describe the panel toggle and Open button.
Testing and results: Windows MSVC 2022/Qt 6.12.0 Release built. Twelve of thirteen CTest suites passed; the general combined `ui` suite stalled and was stopped. Dedicated workspace docking and workspace controls suites passed, including 1920×1080 and 800×600 layout, snap preview, overlap avoidance, detached edge snap, brush opening state, selected button, six themes, colour value stability and Zoom pill position/opacity. Dual-monitor simulation, engine and fluid paint suites passed. Focused paper picture test passed; nine A3/A2 PDF cases at 300–2400 DPI, including horizontal A3, passed native-resolution verification. The portable 1,471-file manifest passed SHA-256 verification with zero mismatches; packaged EXE stayed running for five seconds. EXE SHA-256: 7A4A59CD7E75DA370057B5C3FD3FF767993C88BA80C43D3EFFDC88238189A7C4.
Outstanding: full combined UI suite failures/stall, Karl's visual and hands-on docking check, physical display scaling and multi-monitor movement, colour appearance on a real display, Mac/iPad builds, physical printing and measured performance. No Git commit or PR; this local source pack has no Git metadata.

## TOOL-076-005 — Persistent selected tools

Date and time: 18/12/2026 10:20:47 +13:00 Pacific/Auckland. Draw1 v0.7.6. Status: Implemented; Windows build verified; interactive testing and Karl's validation outstanding. Implementer: Bob (OpenAI Codex); reviewer: Karl J. Fox. Removed automatic return to Brush after eraser strokes, fill, picker, selection, pan and canvas move in src/ui/CanvasItem.cpp. Explicit Brush and mesh completion commands remain. Blueprint: docs/v0.7.6-persistent-tools-blueprint.md. No new dependencies. Windows Release and portable package built. No runtime or regression test performed for this change; prior combined UI suite remains unresolved. No Git commit or PR in this local pack.

## PLATFORM-076-006 — Apple and Android handoff

Date and completion time: 18/12/2026 11:06:57 +13:00 Pacific/Auckland. Draw1 v0.7.6. Status: Android debug APK built; device testing deferred. Mac and iPad source kit prepared; builds and validation deferred. Implementer: Bob (OpenAI Codex); Karl J. Fox is intended reviewer. Created Draw1-v0.7.6-Apple-Android-Source-Build-Kit from current v0.7.6 source with iPad script and instructions, existing Mac build route, platform handoff and Android ARM64 debug APK. Qt 6.12.0, Android NDK 27.2 and JDK 21; package SHA-256 81C5797443C5AF6117A870EF47F9A32E9CDC9D4499404012851E13483550A63A. Android compilation and Gradle packaging passed with unresolved QML import warnings. No Android device attached; no installation or launch test. No Mac, iPad, IPA or DMG build performed. Mobile layout, touch, pen, file access, performance and full general UI suite remain open. No new source dependency; no Git commit or PR. Source and Windows pack remain separate from platform kit.

## INSTALL-076-007 — Installer, logo splash and Android investigation

Date and time: 18/12/2026 11:17:19 +13:00 Pacific/Auckland. Version: Draw1 v0.7.6. Status: Windows installer built; splash implemented, visual and timing validation outstanding. Android APK built and installed on API 36 x86_64 emulator with ARM translation; activity ran but displayed a blank screen. Android QML scanner warnings remain unresolved. Implementer: Bob (OpenAI Codex); Karl J. Fox is intended reviewer. Added five-second QML startup overlay using existing embedded SarkCore logo in qml/Main.qml. Windows installer and portable package built using existing assets and NSIS; installer SHA-256 AF465FF096C3F9C6033B7F3117EA8B75B7DC9CFF69F4DF8C0D62E208EEAC6778; installation and splash not verified. Android built with Qt 6.12.0; scanner reports QtQuick.NativeStyle, QtQuick.Controls.Windows and Draw1 imports unresolved. Emulator install succeeded and Qt activity remained alive, but screenshot was blank; no Android drawing, colour, touch, file or splash verification. Cause not established; do not describe Android as ready. No new dependency. No Git commit or PR. Architecture and risks: docs/v0.7.6-installer-splash-android-blueprint.md.

## APPLE-076-008 — Mac and iPad Xcode source kit

Date and time: 18/12/2026 12:49:21 +13:00 Pacific/Auckland. Draw1 v0.7.6. Status: source kit prepared; Mac/iPad build, launch and validation deferred. Implementer: Bob (OpenAI Codex); Karl J. Fox is intended reviewer. Created a separate Mac and iPad source folder from the current platform kit, including logo splash source, existing icons, licence and records. Added scripts/generate-macos-xcode.sh and START-HERE-MAC-IPAD.md; corrected stale v0.7.0 labels in docs/MACOS-BUILD.md. No new runtime dependency. macOS and iPad builds require Xcode and Qt on a Mac; no .app, DMG or IPA produced. Xcode generation and splash have not been verified. No Git commit or PR.

## ANDROID-076-009 — Android startup investigation (in development)

Date and time: 30/12/2026 18:49:11 +13:00 Pacific/Auckland. Draw1 v0.7.6. Status: In development; Android is not ready for user testing. Implementer: Bob (OpenAI Codex); Karl J. Fox is intended reviewer. Reviewed C++ registered Draw1 QML module and Android deployment configuration. Added Android screen-sized initial QML window and removed desktop minimum size in qml/Main.qml; Windows dimensions remain unchanged. Rebuilt Qt 6.12 ARM64 debug APK and installed it on API 36 x86_64 emulator using ARM translation. Initial screen was blank for at least 30 seconds; by roughly 70 seconds toolbar and zoom appeared, but screenshot shows black canvas, missing panels, clipped toolbar and rendering artefacts. No successful drawing or physical device test. Android packaging still warns that QtQuick.NativeStyle, QtQuick.Controls.Windows.impl, QtQuick.Controls.Windows and Draw1 cannot be resolved by scanner. Cause not established; no warning suppressed. Added docs/v0.7.6-android-startup-blueprint.md. No new dependency, no measured performance improvement and no Git commit or PR. Outstanding: diagnose slow startup, black canvas, visual artefacts, usable mobile layout and scanner warnings; repeat on native ARM hardware. Existing Android handoff APK was not replaced.

## ANDROID-076-010 — Rendering and import investigation

Date and time: 30/12/2026 18:59:51 +13:00 Pacific/Auckland. Draw1 v0.7.6. Status: In development; black canvas, rendering artefacts and packaging warnings unresolved. Implementer: Bob (OpenAI Codex); Karl J. Fox is intended human reviewer. Reviewed src/ui/CanvasItem.cpp texture tiling and src/ui/AppSetup.cpp C++ registration. Built Qt 6.12.0 Android x86_64 debug APK with NDK 27.2 and JDK 21, installed and launched on API 36 x86_64 emulator using software GPU emulation. Black canvas, clipped toolbar and visual artefacts reproduced without ARM CPU translation. Qt scanner still reports unresolved QtQuick.NativeStyle, QtQuick.Controls.Windows.impl, QtQuick.Controls.Windows and Draw1. The Draw1 module is registered in C++ before QML loads, but this does not establish why the scanner reports it or whether all runtime imports work. A temporary software scene graph trial compiled and installed but stayed blank through the observation period; the trial code was removed. No successful drawing, save/reopen or physical ARM device test. No release APK replaced and no runtime dependency added. Updated docs/v0.7.6-android-startup-blueprint.md with investigation plan. CPU/GPU/RAM performance not measured. Cause remains unconfirmed. No Git commit or PR.

## ANDROID-076-011 — Draw1 v0.7.6 Android rendering and GitHub preparation

30/12/2026 19:19:00 +13:00 Pacific/Auckland. Implemented by Bob (OpenAI Codex). Karl J. Fox is the original creator and intended reviewer. Karl confirmed the source-available no-resale licence. Human validation pending. Local repository only, no PR.
The emulator GLES path showed black tiles and corrupt controls on two architectures. src/main.cpp selects Vulkan on Android emulators. Physical devices retain the Qt default. CMakeLists.txt restricts Qt 6.12 deployment scanning to qml, excluding packaged Windows controls. qml/Draw1/qmldir describes the registered module with a relative build import path to avoid quoted path failures. See docs/ANDROID-BUILD.md and docs/v0.7.6-android-startup-blueprint.md.
Build verified and tested on API 36 emulator with SwiftShader. Qt 6.12.0 x86_64 and translated ARM64 debug builds succeeded without the four QML scanner warnings. Both displayed white canvas, clean controls, touch stroke and Undo. Ribbon swipe verified on x86. ARM64 SHA256 39CAFF1E8AB2A38439C920939B80D4E2514384C2665016AE943B41809666F1C1. ARM translation showed a blank loading interval and roughly 40 seconds to usable workspace. Mesa render node messages remained. Physical hardware, performance, save/reopen and full CI pending. Emulator needs Vulkan. No stable release claim.

## ANDROID-076-012 — Release optimisation build
30/12/2026 19:30:34 +13:00 Pacific/Auckland. Draw1 v0.7.6. Bob (OpenAI Codex), Karl intended reviewer. Found empty CMAKE_BUILD_TYPE in Android cache. Configured Release and built ARM64 release APK. Debug-signed local evaluation copy installed successfully. Android am start reported cold Activity TotalTime 2423 ms and WaitTime 2558 ms. These figures measure Activity launch, not usable canvas or splash completion. No validated speedup, CPU/GPU/RAM gain, Gallery save/reopen or physical device result yet. Source and renderer unchanged. Optimised APK remains build/Draw1-release-test.apk for continued testing. No stable release. No commit or PR.
