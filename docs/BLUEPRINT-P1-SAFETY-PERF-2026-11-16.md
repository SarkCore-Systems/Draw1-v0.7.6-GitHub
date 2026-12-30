# Draw1 P1 Safety and Performance Blueprint — 16 November 2026

**Candidate source:** `Draw1-v0.8.0-P1-FluidPaint-StarterPack-Work` copied from P1 source. Original retained unchanged.
**Source VERSION:** 0.7.0 (intentionally retained until a verified successor exists).
**Product purpose:** Protect artwork during routine file actions and establish measured, reproducible CPU, memory, GPU-reporting and scratch-disk evidence for the existing P1 app.
**Copyright:** SarkCore Systems © 2025

## Selected approach

Keep P1 as the only source of truth. Work in a separate copy. Port only safety changes that match P1's current design. Preserve drawing data, project assets, existing file compatibility and the original v0.7 baseline. The old v0.3.0 source archive was not available in the local project folders during this inspection; the referenced conversation records the relevant unsaved-artwork guard and optional scratch storage. No older whole-file replacement is authorised.

## Goals and limits

- New/Open must offer Save, Discard and Cancel when artwork is modified.
- A failed/cancelled save or open must retain the current artwork.
- Save behaviour must share the existing close-save path and preserve atomic native writes.
- Measure existing fluid core and scratch operations on this Windows host. Distinguish application CPU/RAM measurements from GPU backend estimates.
- Make no claim of GPU acceleration unless the source and runtime demonstrate a GPU workload.
- Double-tap remains deferred.

Out of scope for this candidate: fluid-paint integration into normal strokes, PSD support, broad file-format additions, redesigning accepted P1 features, changing native file data, or enabling unmeasured experimental fluid work.

## Architecture and modules

- **Qt Quick actions:** Main.qml owns pending New/Open intents and the Save/Discard/Cancel prompt. NewCanvasDialog returns a requested document description; it does not mutate the current document itself.
- **Session/document:** existing Session save/load APIs remain authoritative. A selected replacement runs only after an explicit discard or successful save. Failed load leaves the active document untouched.
- **Recovery and scratch:** preserve existing owner marker, generated names, quotas, atomic writes and hashes. Correct the Windows fallback path only if a focused test demonstrates a portable profile-resolution bug.
- **Performance evidence:** use existing `fluid_benchmark` and `fluid_work_benchmark` targets plus scratch tests. Record CPU model, RAM, canvas/tiles, iterations, elapsed percentiles, process working set, disk throughput and GPU backend identification. Treat Windows Task Manager/performance-counter GPU numbers as supporting observations, not a portable app-owned GPU benchmark.

## Acceptance checks

1. Modified art + New/Open + Cancel: old pixels, layers and modified flag remain.
2. Modified art + New/Open + Discard: requested replacement occurs.
3. Modified art + Save to existing path: save succeeds before replacement; saved copy reopens with old art.
4. New unnamed document + Save As cancel/failure: no replacement; old art remains.
5. Invalid or failed open: old art remains.
6. Existing CTest suite passes in a fresh Qt 6.12/MSVC Release build.
7. Benchmark report includes repeated samples and reports no unsupported GPU claims.
8. Launch exact candidate executable with isolated profile; verify startup, New/Open guard, basic drawing, save/reopen, close prompt and clean exit without opening or modifying user artwork.
9. Create a versioned Starter Pack and logs; only set VERSION after all source/version checks and test evidence are reconciled.

## Known limits

The current `VERSION` is 0.7.0 despite the P1 folder name. Existing ledger reports experimental fluid timings far above interactive targets and disconnected fluid integration; fluid stays disabled. Real tablet feel, physical GPU VRAM and external application interoperability require separate hands-on checks. The exact v0.3 archive is unavailable here, so the patch must be traceable to the supplied conversation and current P1 interfaces.
