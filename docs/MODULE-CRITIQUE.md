# Module Critique — Draw1 v0.7.0

Each module was reviewed for purpose, boundaries, errors, memory, security, usability and testability.

| Module | Main risk found | Design correction | Residual issue / gate |
|---|---|---|---|
| InAppTaskCoordinator | Unbounded or competing tasks can starve drawing and inflate memory | Bounded worker slots/queues, priorities, cancellation, stale-generation rejection, no nested pools | Stress scheduling during painting; verify thread affinity and shutdown cancellation |
| InAppResourceCoordinator | Portable hardware VRAM reporting is inconsistent; worker access to scene-graph objects is unsafe | Budget app-owned caches as estimates; keep GPU resource ownership on render thread; workers return CPU data only | Backend-specific GPU measurements remain estimates unless proven |
| DocumentBudget | Qt implicit sharing makes physical bytes ambiguous; a naive counter undercounts | Count owned logical payloads conservatively; central preflight; reject before mutation | Prove all allocation paths route through budget in implementation review |
| UndoHistory | Evicting history before a large action commits could destroy user recovery on failure | Preflight prospective cost; commit first; evict only after success; oversized action rejected intact | Pixel-delta accounting and shared-buffer ownership need test fixtures |
| ScratchDiskManager / spillable undo | A corrupted or displaced blob could change pixels incorrectly; a failed write could drop undo data; disk I/O could stall drawing | Per-user private session directories, owner marker, generated names, atomic write, SHA-256, bounded payloads, one background spill and asynchronous verified history load; retain resident data until commit | Automated Windows storage and round-trip checks pass; forced low-memory spill failure, drive unplug/power loss and native macOS path/permission behavior remain unverified |
| SelectionModel | UI-only clipping misses fill, smudge, transform or alternate entry paths; an empty active mask is easy to mistake for no selection | Core-owned mask and shared clipping API for every relevant raster operation; expose Deselect as the single UI action that removes the active mask | Smudge's sample/carry semantics at a selection edge need explicit expected results; test selection tools in the full candidate |
| ZipArchive / OpenRasterAdapter | ZIP traversal/bomb, malformed XML, lossy blend mapping, peak decode memory | Public minizip-ng API with bounded seekable-source reads; stack XML structure/path/limit checks; bounded PNG preflight/decode; unknown-mode warnings; snapshot-only archive read with cancellation and memory limits | Session worker, staging reservation, progress, Cancel control and undoable commit are implemented; direct UI-cancel testing, export, warning review and real-world round trips remain open |
| RecoveryStore | Replacing prior recovery before validating new data can lose the only recoverable copy | Temporary write, flush/validate, atomic commit; retain prior generation and damaged records | Platform-specific atomic replace behaviour needs Windows/macOS verification |
| Session/UI | Long import can freeze UI or replace work edited while the worker runs; visibility buttons can fall outside a narrow panel | Worker-owned file handle; bounded coordinator and RAM reservation; progress and Cancel control; generation and edit-revision checks; atomic batch visibility update; keep Settings inside the visible toolbar | Memory ceilings can reject large files; directly test cancellation and review visibility colours, plus default and narrow layouts |
| Build/release | Windows/macOS scripts have unequal proof; Qt version can drift | Pin supported toolchain in CI, test clean builds, state platform-specific evidence | Windows packaging/signing and Mac target hardware availability remain open |

## Critical design questions

1. Is a transient selection (not saved in `.draw1` or ORA) acceptable? It is proposed to avoid format migration.
2. Is a 1 GiB conservative logical working-set cap usable on Karl's target Windows machine? Benchmark before freeze; lower if needed.
3. Has the selected public ZIP library and licence been recorded in the product notices and release package?
4. Which blend modes will map exactly to ORA? List exact mappings; reject or warn on unsupported ones.
5. Can the worker count, RAM headroom and GPU-cache targets meet targets on the intended Windows device? Profile before design freeze.

## Critique result
The v0.7 design and implementation plan are approved. Bounded ZIP and OpenRaster snapshot parsing, transactional document replacement and Session background import are implemented. Selection persistence, export/round trips, warning review, low-memory profiling, performance evidence and macOS verification remain open gates.



## Candidate review update — 16 November 2026

The New/Open unsaved-work risk is repaired in the isolated P1 work copy and verified by UI tests. Scratch's guessed Windows secondary path is corrected. Release and benchmark evidence is in `P1-CANDIDATE-TEST-AND-PERFORMANCE-REPORT.md`.

Still open: synchronous large raster decode and flat export, scratch failure injection, UI latency during concurrent work, whole-app memory accounting, active-drawing GPU measurement, fluid solver performance, physical stylus, clean installer workflow and macOS runtime. The app title still labels the package BETA and `VERSION` remains 0.7.0. Customer release is NO-GO.
