# Test and Release Plan — Draw1 v0.7.0

## Test layers

1. **Core unit:** memory preflight/accounting, undo cost/eviction, selection raster geometry, clipping, file format bounds.
2. **Archive adversarial:** traversal paths, duplicate entries, oversized entry count, decompression bomb, truncated PNG, malformed XML, invalid dimensions, missing `mimetype`/`stack.xml`.
3. **Integration:** v0.6 `.draw1` golden fixtures; ORA supported-field import/export; cancellation/failure leaves live document unchanged; failed save preserves previous destination and recovery.
4. **UI:** keyboard and pointer selection workflows, selection-aware operations, accessible names/focus, progress/cancel, clear errors.
5. **Performance:** same Windows machine/build for v0.6 baseline and v0.7 candidate; typical brush workload, 2048x2048/eight layers, 8192 boundary preflight, high undo use, many-layer ORA. Record wall time, CPU use, peak working set, frame time, GPU upload volume/cache estimate, worker queue wait and cancellation latency.
6. **Coordinator stress:** saturate allowed worker slots while painting, cancel tasks, close during I/O, change document generation and verify no stale result commits or UI thread waits.
7. **Platform smoke:** Windows x64 and macOS each require target builds and launch/save/open checks before verified status. Android and Linux are outside this release scope.

## Release gates

- Clean configure/build and all mandatory tests pass.
- No known critical/high data-loss, archive-security, or selection-correctness defect.
- Memory and interaction targets are measured on reference hardware.
- Windows portable package launches, saves `.draw1`, reopens it, imports/exports supported ORA, and survives forced import/save failure.
- Build manifest records source revision, compiler, Qt version, configuration, test results and SHA-256 for artifacts.
- Release notes describe native compatibility and ORA limitations in plain English.
- Installer and code signing have separate gates; no claim until separately built and exercised.

## Rollback

Keep the v0.6.0 project and release artifacts unchanged. Test builds use an isolated application-data profile and a copy of test documents. Release upgrade and rollback behaviour must be verified against copied v0.6 user data before shipping. If release gates fail, do not call it a release; retain test builds as clearly labelled previews.





