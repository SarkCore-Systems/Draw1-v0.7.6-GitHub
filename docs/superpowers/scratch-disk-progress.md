# SDD ledger - plan: docs/superpowers/plans/2026-11-05-scratch-disk.md
Workspace ruling: source directory is a standalone copied Starter Pack with no .git metadata; retain this isolated working copy and do not alter the already-built distribution folders or active application processes. No commit or Git worktree is possible here.
Pre-flight: storage manager -> undo payload interface -> Session async coordinator; implement in that order. UI and storage share the status model.
Task 1: in progress
Task 1: complete - focused scratch tests pass (8 behaviors plus init/cleanup).
Task 2: complete - engine tests verify pixel undo serialization, exact image restoration, history cursor preservation, and invalid payload rejection.
Task 3: implemented - bounded background spill and interactive load paths are connected in Session; full automatic spill under memory pressure still needs stress verification.
Task 4: implemented - roots persist through Prefs, Windows C:/D: controls and macOS per-user cache control are present; Windows Settings UI test passes.
Task 5: docs drafted - Windows usage, Mac build handoff and evidence boundaries recorded.
Verification: Qt 6.12.0/MSVC 2022 Release build succeeded; CTest 8/8 passed on 05/11/2026 after the scratch Settings test was corrected.
Platform boundary: this Windows host has no xcodebuild or macOS Qt kit. No native Mac .app/.dmg was produced; Mini Mac build and runtime checks remain required.
Ruling: Keep the Mac handoff as a source build package, clearly labelled unsigned/test-only, because a native bundle cannot be produced on this Windows host without a Mac toolchain.
