# Draw1 P1 Candidate Critique — 16 November 2026

**Review scope:** Current P1 source copy, not archived Beta replacements. Read-only source review plus independent safety/performance reviews. The original project remains unchanged.

## Findings and recommendations

| Priority | Area | Finding | Recommendation | Status |
|---|---|---|---|---|
| P0 | New/Open safety | `NewCanvasDialog.qml` calls `newDocument()` directly. Main.qml Open `onAccepted` calls `openFile()` directly. Modified art can be replaced without a user decision. | Route all UI New/Open paths through a shared Save/Discard/Cancel gate; only replace after successful save or explicit discard. Test pixels and layers survive every cancel/failure path. | Implement in this candidate |
| P1 | Large raster load | Session raster open and image-layer import decode synchronously; dimensions allow large decoded images and can block the GUI or exhaust memory. | Keep current document intact on failure. Add preflight decoded-byte/resource checks now; design cancellable background decode as a separate measured change if the P1 interfaces can support it. | Needs bounded design and tests |
| P1 | Flat image export | Export can hold flattened pixels, an opaque copy and encoded bytes simultaneously on the UI path. | Measure peak working set and UI delay; preflight memory and move encoding to a bounded worker only with stale-document and cancel tests. | Needs measured implementation |
| P1 | Scratch fallback path | Secondary default path hardcodes `D:/Users/<USERNAME>/AppData/Local`, which is not reliable for moved or redirected profiles. | Resolve from Qt's per-user app-data location and test portable profile paths; keep configured drive override and safe fallback. | Inspect exact implementation and add focused test |
| P1 | Scratch fault testing | Existing tests cover hashes, quotas and malformed roots, but forced disk-full/unplugged-drive/failed spill restore is not recorded. | Add deterministic storage-failure injection; confirm undo state and resident pixels remain usable after failure. | Open |
| P1 | Fluid CPU | Ledger benchmarks: 1 profiled tile 7.256 ms p95, 8 tiles 50.820 ms, 32 tiles 171.237 ms. Worker path: in-memory 77.952 ms and byte-coded 291.734 ms p95. All are core-only; multi-tile work exceeds interactive frame budgets. | Keep fluid disconnected and disabled. Optimise only against repeatable representative workloads, then remeasure p50/p95/p99 and cancellation. | Experimental; no user-facing enablement |
| P1 | GPU evidence | Source uses Qt Quick rendering and estimates app-owned caches; no measured GPU drawing workload or portable VRAM measurement is established. | Identify actual Qt render backend and GPU device. Report observed counters as host/backend-specific, and state “not measured” where unavailable. | Evidence required |
| P1 | Whole-app RAM | Resource coordinator bounds reservations, but ledger says document growth and some legacy reservations are not globally charged. | Measure process peak across representative canvas sizes, undo depth, import/export and parallel workers; close accounting gaps before claiming a whole-app cap. | Open |
| P2 | Performance regression | Existing tests/benchmarks do not establish end-to-end brush input latency or frame pacing while background work runs. | Add repeatable input/render sampling and worker stress capture after baseline evidence is collected; compare same workloads across builds. | Open |
| P2 | Version/release metadata | Folder proposes v0.8.0 while source `VERSION` and docs retain 0.7.0; ledger says no bump until implemented and verified. | Keep source at 0.7.0 during work; update every version surface together only for a release-ready candidate. | In progress |

## Other module checks

- **Document and undo:** atomic native save and undo/redo tests exist. Audit large staging allocations and prove commit failure leaves old pixels/history intact.
- **Selection:** core-owned mask design avoids UI-only clipping. Smudge carry at a selection edge remains a documented behaviour question.
- **Archive adapters:** bounded paths, duplicate-name and traversal defenses are present; real-world OpenRaster interoperability, direct Cancel activation and warning clarity remain incomplete.
- **Workers and UI thread:** task coordination and stale-result checks are present. Stress cancellation and shutdown while painting, and ensure all Quick scene objects remain on the GUI/render thread.
- **Packaging/dependencies:** zlib 1.3.2 and minizip-ng 4.2.2 are locally pinned; normal builds disable fetching. Verify notices and runtime deployment for the exact candidate.
- **Usability/accessibility:** Save/Discard/Cancel labels exist for close. Reuse the same clear choices for New/Open; verify keyboard focus, Escape behavior, compact layout and screen reader names.
- **Compatibility:** preserve old `.draw1` and artwork. Any native schema change requires fixtures and migration checks; this safety change does not require a schema change.
- **Deferred work:** double-tap and connected fluid paint remain out of scope.

## Design review

The blueprint keeps P1 as the baseline and limits the first code change to data-loss prevention. The implementation plan has tests for cancellation, failure, file replacement, and version honesty. Performance claims require host details and repeated measured evidence. No GPU acceleration, physical stylus readiness, macOS readiness or customer release is inferred from source presence or CTest alone.

## Prototype reconciliation

The referenced v0.3.0 prototype package is not present in the local Draw1 project folders. The prior conversation documents Save/Discard/Cancel protection and optional scratch-disk behavior. This candidate ports only the unsaved-work intent into P1's current UI architecture. It does not overwrite P1 code or artwork from the archived prototype.
