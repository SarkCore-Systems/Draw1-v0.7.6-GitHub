# Draw1 v0.7.6 project memory

**Workspace update (14/12/2026):** Draw1 v0.7.6 now uses the supplied `default layout.jpg` arrangement for Brushes, Reference, puck, Layers and Colour on wide windows. Movable panels and toolbar have magnetic placement, a preview outline, overlap avoidance and a **Reset workspace layout** control. Selected tools, Brushes opening state, Colour appearance, Zoom pill and New picture controls were refined. Windows build, focused workspace tests, paper PDF checks and portable package verification passed. The combined general UI suite still has state-dependent failures and a stall; this remains a testing build. See [the workspace blueprint](../docs/v0.7.6-workspace-usability-blueprint.md), [feature register](../docs/FEATURE-REGISTER.md) and [authoritative record](draw1_memory.md).

**Current state (14/12/2026):** Vector layer creation and path editing were removed from the retained v0.7.6 working build. Older v3 vector layers convert to raster on open when memory allows; Draw1 asks users to save a new copy. The [rollback blueprint](../docs/v0.7.6-vector-removal-blueprint.md) and [authoritative record](draw1_memory.md) describe the verified changes. Draw1 v0.7.7 was withdrawn at Karl's request; its folder could not be deleted by the automatic tool review and is marked WITHDRAWN. Do not use it.

Draw1 v0.7.6 implements Horizontal/Vertical New picture setup, Reference panel toggling and brighter built-in colours. The [v0.7.6 blueprint](../docs/v0.7.6-new-picture-reference-colour-blueprint.md) and [authoritative record](draw1_memory.md) give the details. Windows Release built; focused UI/PDF checks passed; the 1,471-file portable package verified and launched. The full UI suite has outstanding failures, so v0.7.6 is a testing build. The v0.7.5 Windows build and Apple source kit remain separate.

The radial guide visibility change is implemented and Windows build verified. See [the v0.7.5 blueprint](../docs/v0.7.5-radial-guide-blueprint.md). All 12 CTest suites passed. The 1,471-file portable package verified and launched. Karl's visual acceptance remains open. v0.7.4 remains the previous Windows build and Apple source kit.

The authoritative implementation history is [draw1_memory.md](draw1_memory.md).

The v0.7.3 implementation and function list is [v0.7.3-feature-inventory.md](../docs/v0.7.3-feature-inventory.md). The active source version is recorded in [VERSION](../VERSION). The [v0.7.4 vector blueprint](../docs/v0.7.4-vector-blueprint.md) records the first vector layer.

Draw1 v0.7.5 Windows Release built, all 12 automated suites passed, the 1,471-file portable manifest verified, and the packaged EXE launched. Radial line visibility and vector drawing still need Karl's visual acceptance; macOS execution, physical printing, installer installation and dense painting performance remain open. The [authoritative record](draw1_memory.md) gives exact evidence and limitations.

A separate `Draw1-v0.7.4-Apple-Source-Build-Kit` was prepared on 13/12/2026. It has Mac and iPad build instructions, but no Apple build or runtime verification. See APPLE-074-001 in the authoritative record.

The `Draw1-v0.7.5-Apple-Source-Build-Kit` now carries the blue radial guide source for Karl's Mac test. It remains an uncompiled Apple source handoff; see APPLE-075-001.

18/12/2026: Persistent selected tools implemented in v0.7.6; Windows build passed. Interactive verification pending. See TOOL-076-005 in draw1_memory.md.

18/12/2026: v0.7.6 Apple/Android source kit prepared; ARM64 Android debug APK built, device untested; Mac/iPad builds deferred. See PLATFORM-076-006 in draw1_memory.md.

18/12/2026: v0.7.6 Windows installer built and logo splash added; installer and splash unverified. Android emulator installs but displays a blank screen; import warnings unresolved. See INSTALL-076-007 in draw1_memory.md.

18/12/2026: Separate Draw1 v0.7.6 Mac/iPad Xcode source kit created; Xcode builds and runtime unverified. See APPLE-076-008 in draw1_memory.md.

Android investigation: v0.7.6 window sizing adjusted and debug APK rebuilt. Emulator later displays partial UI but black canvas and rendering artefacts; import warnings remain. Not ready for testing. See ANDROID-076-009 in draw1_memory.md.

30/12/2026 18:59:51 +13:00: Android v0.7.6 native x86 emulator reproduced black canvas and artefacts; scanner warnings persist. Software renderer trial removed after blank screen. See ANDROID-076-010 in draw1_memory.md.
30/12/2026 19:19:00 +13:00 Draw1 v0.7.6 ANDROID-076-011 in draw1_memory.md supersedes earlier emulator failures. Both APKs passed drawing and undo. Physical testing pending. Source-available GitHub folder prepared.

30/12/2026 19:30:34 +13:00 ANDROID-076-012 records installed Release optimisation candidate. Canvas readiness, save/reopen and resource comparison remain pending.
