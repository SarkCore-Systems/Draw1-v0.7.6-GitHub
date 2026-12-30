# Draw1 v0.7.0 implementation status

## Architecture

Draw1 uses C++20, Qt Quick/QML and native `.draw1` v2 documents. UI commands and document mutations stay on their owning threads. The source includes bounded local task and resource coordinators. These are ordinary application workers, not coding agents, subprocesses or network services.

## Status from the current source tree

| Area | Current status | Evidence limit |
|---|---|---|
| Native `.draw1` documents | Implemented in source | Compatibility and round-trip checks still need a labelled candidate and golden v0.6 files |
| Painting, layers and brush library | Implemented in source | Mouse/pen feel and user workflows need hands-on checks |
| Layer visibility controls | Implemented in source; all-layer eye sits beside Clipping Mask | UI test verifies single-layer colours, placement, and all-layer toggle; visual contrast still needs hands-on review across themes |
| Task coordinator | Implemented in source | Unit suite passed locally; long-run stress while painting is not measured |
| Resource and document budget | Implemented in source | Estimates and unit boundaries exist; physical peak RAM and GPU use are not profiled |
| Undo accounting | Implemented in source | Unit suite passed locally; low-memory and failure-injection checks remain |
| Scratch-backed undo | Implemented for pixel/mask delta records; older records spill asynchronously above 128 MiB | Blob integrity, C:/D: fallback, root configuration, engine serialization, Settings persistence and undo state tests pass on Windows; forced end-to-end spill under sustained low memory and macOS storage behavior remain unverified |
| Session autosave | Present in source | Multi-generation recovery store and power-loss durability are not established |
| Rectangle/lasso selection | Implemented in source | Unit/UI suite passed locally; full operation-by-operation edge checks remain |
| OpenRaster import/export | Limited import is connected through the Session worker, RAM reservation and progress/Cancel UI; bounded archive writing exists in the adapter but is not connected to Save/Export | Import/undo and adapter round-trip tests pass; direct Cancel interaction, broad interoperability and usable export flow remain unverified or planned |
| Clone Brush | Implemented in source and placed in the Brush Library | Engine/UI checks cover the library entry and transaction behaviour; hardware pen feel, long strokes and large-canvas memory need further checks |
| Frameless Windows/macOS controls | Implemented in source; toolbar Maximise/Restore position now toggles Dual screen mode | Qt 6.12 UI tests cover mode state, panel docking, prior main-window state, control visibility and separate toolbar grip; physical Windows/macOS dual-display placement and native OS move/resize remain unverified |
| Unsaved close protection | Implemented in source | Qt UI checks cover Cancel, Save As rejection, successful save/reopen and failed-save retention; recovery-file deletion is covered in session tests. Packaged runtime and native OS close flows remain unverified |
| CPU/GPU/RAM performance targets | Targets are documented | Comparable benchmarks and reference-hardware profiles are still required |
| Windows beta packages | Limited | Qt 6.12.0/MSVC 2022 Release build and unsigned Setup executable are compiled; header says "BETA version only". The self-extracting single-file Portable launcher reproducibly becomes unresponsive while extracting 1,477 files. A Portable Folder ZIP workaround was hash-verified and direct startup responded normally. Karl confirmed basic drawing with visible pressure-to-width response, Draw1 erasing, and save/reopen from the extracted package. Setup install/upgrade/uninstall, calibrated pressure and broader manual workflows remain incomplete; see `docs/P0-RESULTS-2026-11-10.md` |
| Scratch disk | Implemented for older pixel/mask undo records | Tests cover atomic/checksummed storage, C:/D: fallback, corruption and path rejection, payload round-trip, history position and Settings persistence. A stress-triggered automatic spill and Mac drive/permission tests are still needed |
| macOS release | Packaging path added, not verified | The local unsigned DMG script requires a Mini Mac and Qt 6.12+ macOS kit; no Mac build, launch, signing or save/open evidence is available. See `docs/MACOS-TEST-HANDOFF.md` |

## Current local test evidence

On 05/11/2026, the Qt 6.12.0/MSVC 2022 Release build completed and all eight registered CTest suites passed with `DRAW1_DEMO=OFF`. Scratch storage, pixel undo payload and Settings-root tests passed. Automatic spill under real memory pressure and Mac storage behavior are not tested. ZIP safety and isolated OpenRaster parser limits are covered. Direct `.ora` Cancel activation and large-file responsiveness are not tested. Physical pointer activation remains unverified for several existing buttons. A separate Qt 6.11.2 configure attempt was rejected at the intended minimum-version gate. One stylus test is skipped when platform support is unavailable. The portable Windows test copy has an integrity-checked runtime manifest, but it has not been independently launched or run through a complete draw/save/open/export workflow here. Windows/macOS native move/resize and Mac runtime flows remain unverified.

## Worker policy

Background work must stay local and bounded. Workers may process immutable snapshots and return CPU-side results. Document mutations and Qt Quick GPU resources stay on their owning threads. Stress tests must still prove cancellation, shutdown, stale-result rejection and responsiveness during painting.

## CPU, GPU and RAM targets

The design targets remain unverified until measured: 60 frames/s on reference hardware; background work impact at most 5%; brush processing below 1 ms at p99; ordinary-brush latency regression at most 10% against the same v0.6 build; a 1 GiB tracked document budget, 512 MiB fallback and 256 MiB runtime/system headroom. GPU cache values are estimates, not hardware VRAM caps.
