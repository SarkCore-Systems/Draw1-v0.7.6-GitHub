# Requirements and Traceability — Draw1 v0.7.0

| ID | Priority | Requirement | Current status | Acceptance evidence |
|---|---|---|---|---|
| COMP-01 | Must | Read v0.6 `.draw1` format v2 and preserve supported content | Limited | Source supports v2; golden v0.6 candidate comparison remains open |
| SAFE-01 | Must | Preflight document, selection, import and undo memory before commit | Limited | Budget code and unit suite pass; import and all allocation paths are not covered |
| SAFE-02 | Must | Failed allocation/import/save/cancel leaves live document and prior durable files intact | Limited | OpenRaster parse and replacement failures preserve the live document; save fault injection and durable-file preservation are unproven |
| SAFE-03 | Must | Bound OpenRaster entries, compressed/expanded bytes, dimensions, layers and XML | Limited | Seekable-source ZIP reader enforces archive, entry-count, per-entry and total-expanded limits. Import uses reserved staging memory, MIME/XML/PNG and path limits, generation/edit-revision checks, and undoable commit. Mapping confirmation, export and broader hostile-archive coverage remain open |
| SEL-01 | Must | Rectangle/lasso, select-all, invert and deselect | Available in source | Local model/UI suites pass; live candidate workflow remains unverified |
| SEL-02 | Must | Applicable edits obey selection in core; each action is undoable | Limited | Core clipping tests pass; full operation matrix remains open |
| CLONE-01 | Should | Clone Brush is available inside the Brush Library with fine-detail settings | Limited | Library/settings/marker UI and document transaction tests pass; physical pen, accessibility and large-canvas checks remain open |
| CLONE-02 | Must | Clone samples an immutable source snapshot; stroke supports selection, cancel, undo and redo | Limited | Focused engine tests pass for immutable sampling, edge mode, selection, cancellation and undo/redo; alpha/mask matrix and allocation fault injection remain open |
| ORA-01 | Must | Import/export documented supported ORA layer fields | Limited | Background import supports tested canvas size, PNG layers, visibility, opacity and blend mappings. Export and real-world round trips remain open |
| ORA-02 | Must | Unsupported metadata/blend features are reported, never silently claimed preserved | Limited | Import reports unsupported blends as warnings; warning review UI and broader metadata-loss tests remain open |
| UX-01 | Should | Background ORA work shows progress and can cancel safely | Limited | Progress and a Cancel control are surfaced in the app; coordinator and adapter cancellation paths exist. A direct UI-cancel race test and long-running-file check remain open |
| CPU-01 | Must | In-app coordinators manage ordinary local workers; no coding agents, online agents or subprocess worker processes | Limited | Local coordinator source and tests exist; final release dependency review remains open |
| PERF-01 | Must | Maintain 60 FPS frame budget during typical drawing; background work reduces frame rate by no more than 5% | Unverified | No reference-hardware frame-time profile is recorded |
| PERF-02 | Must | Brush point processing <=1 ms at p99 and no more than 10% regression from v0.6.0 | Unverified | No paired workload benchmark is recorded |
| PERF-03 | Must | Track document RAM usage against 1 GiB target (512 MiB fallback) plus 256 MiB runtime headroom | Limited | Budget tests pass; peak working set and low-memory behaviour are not profiled |
| PERF-04 | Should | Keep app-owned GPU cache estimates within 256 MiB desktop / 128 MiB mobile targets | Unverified | No renderer profile or cache-eviction evidence is recorded |
| PERF-05 | Must | Bound worker queue/concurrency, prioritize interactive work, cancel stale tasks | Limited | Local coordinator tests pass; stress during painting is unverified |
| PRIV-01 | Must | No network, accounts, telemetry or online AI | Limited | Source is designed for offline use; final package dependency scan remains open |
| BUILD-01 | Must | Windows x64 clean build, tests, portable package, launch/save/open smoke pass | Limited | Current Qt 6.12.0 Release build and five CTest suites pass; visual capture, save/open and customer package remain open |
| BUILD-02 | Should | macOS build/tests; platform status accurately marked | Unverified | No macOS build or runtime evidence is available |
| A11Y-01 | Must | New controls have keyboard operation, focus indication and accessible names | Unverified | No accessibility inspection is recorded |
| DOC-01 | Must | Starter Pack has setup/build/run/test/release instructions, license notices and semantic version | Limited | Core docs exist; package/release manifest and final audit remain open |

All thresholds are design targets until measured. Any threshold change must be recorded before implementation freeze.


