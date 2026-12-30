# Draw1 v0.7.0 Scratch Disk Design (Draft for Approval)

**Status:** Approved by Karl on 05/11/2026. Implementation and platform validation are in progress.

## Intent

Add a local scratch store to reduce RAM held by older undo records and large temporary operation data. On Windows, Draw1 should use configured locations on C: and D:, selecting a writable drive with enough free space and falling back to the other. Keep scratch private to the current user and current Draw1 session.

This feature is intended to improve stability during long editing sessions. It does not make live canvas layers disk-backed and does not increase the maximum canvas dimensions.

## Current architecture

- `Document` stores active layer images, masks and the composite as `QImage` allocations.
- Undo records are owned by `Document`; pixel undo records contain before and after `QImage` regions. The in-memory history is capped at 200 steps and 512 MiB.
- `DocumentBudget` estimates logical document memory, and `InAppResourceCoordinator` grants RAM reservations. Neither currently manages disk-backed undo payloads.
- Session save and autosave use `QSaveFile`; autosave is under the application's data location. These are user data/recovery paths and must remain separate from disposable scratch.
- `InAppTaskCoordinator` provides bounded local work slots. Scratch operations must use it or an equivalent bounded path, never create an unbounded thread per record.

## Goals

1. Allow older undo records to move from RAM to per-session scratch files.
2. Store large temporary operation payloads in scratch when their producer can safely use an immutable, file-backed result.
3. Keep painting and UI input responsive while scratch files are written or read.
4. Preserve artwork and the last usable undo state when a write, read, checksum, drive, or space check fails.
5. Prefer configured C: and D: directories on Windows and fall back safely when either is unavailable.
6. Use a standard per-user temporary/cache location on macOS, because C: and D: are Windows drive letters.
7. Clean only Draw1-owned session scratch directories after they are no longer referenced.

## Non-goals

- Paging active layer pixels, masks, composite, or GPU textures to disk.
- Increasing canvas or layer limits in this change.
- Replacing `.draw1`, changing its document format, or using scratch as autosave/recovery.
- Splitting one scratch file across both drives. Each immutable payload belongs to one volume; fallback applies to later payloads if the selected volume becomes unsuitable.
- Cloud storage, telemetry, external services, or coding agents.

## Approaches considered

### A. Disk-backed older undo records and eligible staging (selected)

Keep active artwork in RAM. Serialize older undo payloads to local, immutable scratch blobs and release their image memory only after a verified write succeeds. Read a blob into RAM before applying its undo/redo action. Stage eligible large worker results in scratch where this does not add extra full-document copies.

**Trade-off:** smaller architectural change than a tiled document engine, but undo/redo for disk-backed records becomes asynchronous and may show a brief busy state. Scratch files do not protect a session against power loss or application crash.

### B. Disk-backed tiled document storage

Move live layer storage to a tile cache that can evict dirty tiles to scratch.

**Trade-off:** supports larger working sets in principle, but changes painting, compositing, saving, transforms, undo and renderer upload. This is too broad for a stability-first v0.7.0 feature slice.

### C. Temporary-file location only

Choose where import/export/temp files go without changing undo payload ownership.

**Trade-off:** straightforward, but does not materially reduce undo RAM and does not meet the intent of a scratch disk.

## Proposed modules and responsibilities

| Module | Responsibility | Boundary |
|---|---|---|
| `ScratchDiskSettings` | Save enabled state, per-platform roots, target reserve and max scratch quota | Settings only; no artwork payloads |
| `ScratchDiskManager` | Validate roots, select a volume per payload, reserve quota, report status, create session scope and coordinate cleanup | No UI and no direct document mutation |
| `ScratchBlobStore` | Write/read/delete immutable blobs with versioned header, payload length, checksum and atomic commit | Owns only files inside its validated Draw1 session directory |
| `UndoCommand` payload interface | Describe memory bytes and serialize/restore command payload | Command semantics remain in Document; no path string interpretation in core |
| `Document` / undo history | Mark eligible older records for spill, preserve undo ordering and apply only loaded payloads | All history mutation stays on document thread |
| `InAppTaskCoordinator` | Bound writes/reads and prioritize interactive undo/redo above background spills | Worker returns immutable results; never mutates `Document` or UI objects |
| Settings UI | Configure C:/D: roots, quotas and current status | Show unavailable/full paths clearly; never silently clear user-created files |

The data flow is: document thread selects an eligible undo record -> worker writes a temporary blob -> blob is flushed and verified -> worker reports success -> document thread replaces in-memory payload with a blob reference and releases its image payload. On undo/redo, a worker reads and verifies the blob; only then may the document thread apply the command. A failed read leaves document pixels and history position unchanged.

## Storage and failure rules

- Put data below a Draw1-owned, per-user cache root and unique session identifier. Do not accept a configured root that resolves to a drive root, application install directory, or arbitrary existing directory for cleanup.
- Use canonical paths and ensure every create/read/delete remains under the session root. Reject symlink/reparse-point escapes where the platform permits detection.
- Use unique generated names, never user artwork names. Create files exclusively; write a temporary file then atomically rename it after flush and checksum verification.
- Validate a fixed magic, format version, command kind, bounded lengths, and checksum before decoding. Reject truncated, oversized, stale-version or mismatched payloads without applying them.
- Respect both a global scratch quota and a minimum free-space reserve. Recheck before each write; free-space results can race and are not a guarantee.
- If a spill fails, keep the in-memory undo payload. If a disk-backed load fails, do not move the undo cursor and do not modify the document. Report the issue and disable further spills on that root until revalidated.
- Do not silently evict a valid undo record to satisfy scratch quota. When both drives are unsuitable or quota is reached, retain the existing bounded in-memory history and show status.
- On normal close, delete only the current session directory after all jobs finish. On crash, orphaned session directories remain eligible for age-bounded cleanup after validating ownership markers; never sweep unknown folders.
- Scratch is disposable and not recovery. If a process exits unexpectedly, its scratch-backed undo chain may be discarded; autosave remains the independent recovery mechanism.
- macOS uses a standard per-user cache/temp root and the same ownership, quota, integrity and cleanup rules.

## Responsiveness and resource policy

- Serialize/deserialize only immutable payload copies on workers. Keep `Document`, QML, GPU resources and undo cursor changes on their owning thread.
- Use a low-priority bounded worker task for spill and an interactive-priority task for undo/redo loads.
- Limit concurrent scratch I/O to one writer and one reader initially. Avoid saturating the disk while brush input is active.
- Do not stall a stroke waiting for a spill. If RAM is under pressure and a record is not safely spilled yet, reject a new high-memory operation before mutation using the existing memory preflight.
- Release source QImages only after the write result is validated on the document thread. This temporary overlap must be included in RAM reservations.
- Update memory-footprint accounting to distinguish resident bytes, pending spill bytes and scratch-backed bytes. Do not treat disk-backed bytes as RAM freed until the QImages are actually released.

## Acceptance criteria

1. Windows Settings can configure C: and D: locations and display writable/free/quota status.
2. macOS uses its per-user cache root without Windows drive-letter settings.
3. A verified spill releases the selected undo payload's QImage allocations and reports the reduced resident undo bytes.
4. Undo/redo across memory-backed and scratch-backed records preserves exact pixels, ordering and modified-state semantics.
5. Write failure, disk full, drive removal, corrupt header, checksum mismatch, truncation and unsupported version never alter document pixels or advance history.
6. Worker cancellation and app shutdown do not delete blobs still needed by live history.
7. Cleanup deletes only validated Draw1 session-owned files and leaves unrelated files untouched.
8. UI remains responsive during bounded spill/read work; progress/status is accessible and does not obscure drawing.
9. Existing `.draw1` save/open behavior and autosave/recovery remain unchanged.
10. Tests cover Windows path fallback and portable path logic without requiring destructive operations on real C:/D: user folders.

## Decisions left to the implementation plan

- Exact initial spill threshold and per-drive scratch quota, selected conservatively from existing document budgets and exposed as settings only if user-facing tuning is clear.
- Whether the first implementation spills all undo command kinds or starts with pixel/mask deltas. Unsupported command kinds must remain in RAM.
- Exact Qt file flush/durability calls supported on Windows and macOS.
- Test seams for injected disk-full, remove, short-write and corruption failures.

## Design critique

This design can reduce RAM consumed by eligible undo records, but it does not reduce the active canvas footprint. The main stability risk is asynchronous ownership: a command must never lose its in-memory payload until a verified scratch copy is committed, and a failed read must never advance history. Therefore spill eligibility should be narrow at first, failed payloads must remain usable in RAM, and all memory release/application must happen on the document thread. Background work must remain bounded and lower priority than drawing. Scratch files provide no crash recovery guarantee; autosave remains separate. The feature should not be described as increasing maximum image size.

## Critique and recommended improvements

1. Start with pixel and mask delta commands only; keep structural/snapshot commands in RAM until their shared-image ownership can be accounted for exactly.
2. Introduce explicit command payload state: resident, spill pending, disk-backed, load pending, failed. Reject invalid transitions.
3. Add a stable per-session manifest with schema version and ownership token, while keeping each payload independently checksummed.
4. Add a small RAM reserve for in-flight serialization so spill cannot worsen memory pressure at peak.
5. Keep the previous usable copy until atomic promotion succeeds; never overwrite a committed blob in place.
6. Disable spilling on a failing volume and reselect per subsequent payload, without relocating blobs referenced by existing commands.
7. Report resident undo RAM separately from scratch use; do not present scratch capacity as a canvas-size guarantee.
8. Make cleanup conservative and age-bounded. Active session locks and ownership markers must prevent deleting live files.
9. Measure brush latency, UI frame responsiveness, peak RAM and undo latency against the same test document before claiming improvement.
10. Add macOS file permission, atomic replacement and cache-cleanup verification before claiming cross-platform support.

