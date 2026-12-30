# Scratch Disk Implementation Plan

> **For agentic workers:** Required sub-skill: use `superpowers:executing-plans` and `superpowers:test-driven-development`. Work inline in this approved workspace. No coding agents.

**Goal:** Add bounded local scratch storage for eligible undo payloads on Windows C:/D: and a per-user cache location on macOS, without changing live canvas storage or the `.draw1` format.

**Architecture:** A scratch store owns versioned, checksummed, atomic blob files under a validated per-user session directory. Pixel and mask delta undo commands may transition between resident and disk-backed states; writes and reads use the existing bounded `InAppTaskCoordinator`, with document/history changes returned to the document thread. Failure keeps pixels and history unchanged. The initial release keeps structural snapshot commands in RAM.

**Tech Stack:** C++20, Qt 6.12 Core/Gui/Qml/Quick, CMake, Qt Test. No new third-party dependency.

**Spec:** `docs/specs/2026-11-05-scratch-disk-design.md`

## Global Constraints

- Keep live layer pixels, masks, composite and GPU resources in their current RAM/thread ownership.
- Preserve `.draw1` and autosave/recovery behavior.
- Run only bounded local background work; no network services, coding agents or unbounded task/thread creation.
- C: and D: are Windows roots. macOS uses a per-user cache root.
- A spill releases payload memory only after verified atomic write success.
- A failed read never advances undo/redo position or changes pixels.
- Scratch is disposable and is not recovery.
- Existing in-memory undo count and byte caps remain fallback limits.

## Review Focus

- Scratch path traversal/reparse-point escape: test configured root validation and ensure deletion remains under the owned session directory.
- Short write, disk-full and removable-drive loss: retain resident command payload and document state.
- Corrupt, truncated, oversized or unknown-version blob: reject before applying pixels.
- Cancellation and shutdown during a write/read: preserve resident payload or committed blob references and avoid deleting referenced files.
- macOS path selection and permissions: use the platform cache path; Windows drive settings must not appear as required macOS configuration.

---

### Task 1: Scratch blob store

**Files:**
- Create: `src/app/ScratchDiskManager.h/.cpp`
- Modify: `CMakeLists.txt`
- Create: `tests/tst_scratch.cpp`
- Modify: `CMakeLists.txt` test registration

**Interfaces:**
- `ScratchBlobRef { QString relativeName; quint64 payloadBytes; QByteArray sha256; }`
- `ScratchDiskConfig { QStringList roots; quint64 quotaBytes; quint64 minimumFreeBytes; }`
- `ScratchDiskManager::configure(config)`, `createSession()`, `writeBlob(bytes, ref, error)`, `readBlob(ref, bytes, error)`, `removeBlob(ref)`, `cleanupSession()`.
- Blob methods are worker-callable and must not touch UI or `Document` objects.

- [ ] Write failing tests for root validation, C:/D: fallback selection, atomic blob round-trip, checksum mismatch, malformed headers, quota rejection and cleanup containment.
- [ ] Run `tst_scratch` and confirm expected failures before implementation.
- [ ] Implement per-user session roots, generated names, exclusive temporary files, versioned headers, SHA-256 verification, bounded sizes, flush/atomic promotion and root-local cleanup.
- [ ] Re-run `tst_scratch`; all storage tests pass.
- [ ] Run existing `engine` and `resources` tests.

### Task 2: Spillable pixel/mask undo payload model

**Files:**
- Modify: `src/core/Document.h`, `src/core/Document.cpp`, `src/core/DocumentBudget.h/.cpp`
- Modify: `tests/tst_engine.cpp`

**Interfaces:**
- Add a payload state enum: `Resident`, `SpillPending`, `DiskBacked`, `LoadPending`, `Unavailable`.
- Add a pixel-command payload export/import interface that serializes bounded `QImage` dimensions, format, rectangle, layer id, mask flag, and before/after bytes; reject any size/format mismatch.
- Add document-thread methods to mark a pixel command pending, commit a `ScratchBlobRef`, restore a verified payload, and report resident/scratch undo bytes.
- Keep command vector/cursor mutation document-thread-only.

- [ ] Write failing tests for exact pixel/mask undo-redo after payload serialize/restore, state transition rejection, preserved cursor on invalid data, and memory accounting only dropping after successful spill commit.
- [ ] Run focused engine tests and verify expected failures.
- [ ] Implement pixel/mask delta spill only; keep layer-list and whole-document snapshots resident.
- [ ] Re-run focused engine tests and all engine tests.

### Task 3: Bounded asynchronous spill and history hydration

**Files:**
- Modify: `src/ui/Session.h/.cpp`, `src/app/InAppTaskCoordinator.h/.cpp`
- Modify: `qml/Settings.qml` and relevant status/control files
- Modify: `tests/tst_ui.cpp`

**Interfaces:**
- Add session scratch configuration/status properties and `configureScratchDisk(...)` invokable.
- Add async scheduling for idle, low-priority spills and interactive-priority undo/redo loads.
- Add a status signal/property for available drive, scratch use, current failure, and busy state.
- Keep `Document` mutation in completion handlers on its owning thread. While an undo/redo load is pending, reject duplicate history commands and painting that would invalidate the command index.

- [ ] Write failing UI/session tests for selected root fallback, visible disabled/busy state, failed read leaving history intact, and successful undo/redo from spilled deltas.
- [ ] Run focused tests and confirm failures.
- [ ] Implement bounded worker jobs and cancellation-safe completion handling. One spill writer and one history reader maximum.
- [ ] Re-run focused tests and full UI tests.

### Task 4: Settings, cleanup and platform behavior

**Files:**
- Modify: `src/ui/Prefs.h/.cpp`, `qml/Settings.qml`, `src/ui/Session.cpp`
- Modify: `tests/tst_ui.cpp`

- [ ] Write failing tests for persistent roots/quotas, macOS default cache resolution, reset-to-default, and conservative cleanup.
- [ ] Implement settings validation and platform-specific default path behavior. Do not show Windows drive-letter controls on macOS.
- [ ] Re-run relevant tests and inspect UI labels, keyboard access and error wording.

### Task 5: Documentation and Mac test handoff

**Files:**
- Modify: `docs/INSTRUCTIONS.md`, `docs/IMPLEMENTATION.md`, `docs/MODULE-CRITIQUE.md`, `CHANGELOG.md`
- Modify if needed: `scripts/build-macos.sh`
- Create: `docs/SCRATCH-DISK-TESTING.md`

- [ ] Document what scratch does, what it does not do, C:/D: setup, macOS cache behavior, cleanup, and disk-failure recovery.
- [ ] Ensure the macOS script requires Qt 6.12+, builds/tests the candidate, deploys QML dependencies, and packages an unsigned `.dmg` for Mini Mac testing.
- [ ] Run Windows Release build and all CTest suites; verify macOS script syntax and platform guards on Windows without claiming a Mac binary was built.
- [ ] Record that native `.app` launch and signing/notarisation require the Mini Mac/macOS environment.

## Plan critique

The biggest risk is coupling asynchronous file I/O to synchronous `Document::undo()` and `redo()`. Task 3 must keep those operations pending rather than block the UI. Only pixel/mask delta commands are spillable at first; structural commands stay resident. If the current UI cannot safely represent a pending history operation, narrow the implementation to background spill plus explicit asynchronous undo/redo controls before exposing the feature. The Mini Mac is required for a real macOS build and runtime test; Windows script validation is not a substitute.

