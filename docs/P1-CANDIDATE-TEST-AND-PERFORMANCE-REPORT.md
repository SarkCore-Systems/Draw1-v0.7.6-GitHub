# Draw1 P1 Candidate Test and Performance Report — 16 November 2026

**Scope:** Current P1 copy with New/Open unsaved-art protection and optional scratch-root correction. Double-tap remains deferred. Fluid simulation remains experimental and disconnected from regular painting, document history and native saving.

## Source and version

- Canonical P1 source inspected: `I:\ - Codex\Projects\Draw1-v0.8.0-P1-FluidPaint-StarterPack`.
- Canonical `VERSION`: `0.7.0` (confirmed). The source ledger explicitly says not to bump until a successor is implemented and verified.
- Work copy: `Draw1-v0.8.0-P1-FluidPaint-StarterPack-Work`; copied without generated `build` and `dist` folders. The canonical source and artwork were left unchanged.
- The prior v0.3.0 source archive was not present in the local project folders. The earlier chat records unsaved-art protection and optional scratch-disk behavior. Only the relevant behavior was implemented against the current P1 QML and Session interfaces.

## Changes in the P1 work copy

- New and Open now share a Save, Discard or Cancel decision when the current picture is modified.
- Save runs before replacement. Save As cancellation or failure keeps the current picture open. A failed Open leaves it open.
- New Canvas closes before it opens the unsaved-art prompt, avoiding stacked modal windows.
- Added UI regression coverage for Cancel, Discard, Save, failed Open, and the clean New flow.
- Scratch defaults use Qt's per-user cache path. An optional second volume is selected explicitly with `DRAW1_SCRATCH_ROOT`; the incorrect guessed `D:/Users/<USERNAME>` path is removed.
- Added a repeatable scratch read/write benchmark and a runner that records CPU time, process working set, host hardware and workload output.
- Added this report, a focused critique, a blueprint, implementation plan and candidate instructions.

## Build and automated tests

- Toolchain: Windows x64, Visual Studio 2022 Community 17.14.51, MSVC, Windows SDK 10.0.26100.0, CMake 4.4.4, Qt 6.12.0 MSVC 2022.
- Clean Release test build in `build/windows-tests`: passed.
- CTest Release: **10/10 suites passed**, 57.75 seconds. UI suite passed in 49.66 seconds. One optional stylus simulation is skipped because Qt private platform headers are not installed.
- Windows non-demo Release build: passed.
- Portable package: 1,468 manifest-listed files verified. Packaged executable SHA-256 matches the freshly built `Draw1.exe`: `6B25C77006887432E6BFC20627D271ECF78078610776EB9102644A9167E5B965`.
- Unsigned NSIS installer: compiled successfully (58,136,107 bytes). Manifest and installer presence checks passed. No system installation was performed.
- Full installer install/upgrade/uninstall flow was not run. The installer is unsigned.

Logs are under `docs/verification/`. Earlier failed runs are retained so the final pass can be distinguished from the repair iterations.

## GUI checks

- The exact portable Release executable launched and stayed open with a blank `Untitled - Draw1 0.7.0 BETA version only` window.
- Ctrl+N opened the New Canvas dialog; Escape returned to the blank canvas. No user artwork was opened or modified.
- Qt UI automation covered modified-artwork prompt Cancel/Discard/Save and failed-file retention.
- Native screenshot capture timed out in the desktop-control channel, so this run does not claim visual layout acceptance, manual brush feel or physical-tablet testing. Draw1 is left open for Karl to inspect.

## Benchmarks

**Host:** AMD Ryzen 5 2600, 31.91 GiB RAM, Radeon RX 570, Windows x64. These are one-machine measurements, not product-wide guarantees.

`fluid_benchmark` (CPU-only solver core):

| Workload | p50 | p95 | p99 |
|---|---:|---:|---:|
| 2048×2048, 1 tile, profiled | 2.360 ms | 6.506 ms | 6.807 ms |
| 2048×2048, 8 tiles, profiled | 20.598 ms | 45.818 ms | 47.184 ms |
| 2048×2048, 32 tiles, profiled | 82.922 ms | 157.112 ms | 175.468 ms |

The worker benchmark (1024×128, three steps/job) measured eight initial tiles at **98.107 ms p50 / 292.754 ms p95 / 322.162 ms max** on its byte-coded path, and 81.752 ms p95 on its in-memory path. This is too slow for interactive fluid painting. Keep it disconnected and disabled.

The scratch benchmark performed atomic write, SHA-256 verification, read-back and cleanup for 15 samples per size on a temporary local C: folder:

| Payload | Write p50 / p95 | Read+verify p50 / p95 | p50 throughput |
|---|---:|---:|---:|
| 1 MiB | 13.3 / 66.1 ms | 13.9 / 45.7 ms | 75 / 71.8 MiB/s |
| 16 MiB | 129.1 / 637.3 ms | 123.3 / 483.3 ms | 123.9 / 129.8 MiB/s |
| 64 MiB | 550.5 / 687.6 ms | 466.8 / 486.5 ms | 116.3 / 137.1 MiB/s |

These results verify throughput and wide tail variation on the tested C: temp folder only; they do not represent an optional D: volume or sustained low-memory spill.

The three command-line benchmarks used no GPU workload. Separately, during the blank-canvas app check, Windows per-process counters reported RX 570 3D utilization samples of 6.52–6.70% (five seconds) and dedicated GPU memory of 89 MiB. The app process working set was 216.9 MiB during an eight-second idle sample; measured process CPU was 0.75 seconds over 8.35 seconds (9.0% of one logical processor, about 1.5% averaged over 12 logical processors). These counters are specific to this host and idle state; they do not establish drawing performance or GPU acceleration of fluid simulation.

Benchmark details, raw output and host summary are in `docs/verification/performance/`.

## Open critique items

- Raster open and image-layer import still decode synchronously. Large dimensions can consume substantial RAM or block the UI; add a decoded-memory budget and cancellable background path.
- Flat PNG/JPEG/BMP/TIFF/PDF export still holds flattened and encoded buffers synchronously. Add preflight accounting and asynchronous export with cancellation and stale-document checks.
- Scratch disk-full, unplugged-volume, forced low-memory spill and undo-after-failure tests remain open. The benchmark uses a local C: temporary directory, not an external scratch volume.
- GUI latency and process RAM during drawing, GPU utilization during interactive painting, actual pen/tilt, multi-monitor behavior, macOS runtime, and clean-machine installer installation remain unverified.
- Fluid benchmark results miss smooth interactive targets; optimisation is still required before integration.
- Current version remains `0.7.0`, and the window still says `BETA version only`. The proposed v0.8.0 feature scope is not complete. This candidate is for Karl's inspection, not customer release.

## Release decision

**Prototype safety candidate: built and automated-tested. Customer release: NO-GO.** The P1 unsaved-work data-loss path is repaired and measured scratch configuration is safer. Open safety, full-app performance and manual acceptance gates remain listed above.

## Download packages

- Source Starter Pack ZIP: `Draw1-v0.7.0-P1-Preview-StarterPack.zip` (1,958 entries; approximately 42.6 MB expanded). Generated build and portable output folders are excluded. Full ZIP entry streams were read successfully.
- Windows x64 portable ZIP: `Draw1-v0.7.0-Windows-x64-Portable.zip` (1,505 entries; 150,778,222 expanded bytes). Full ZIP entry streams were read successfully.
- Unsigned Windows setup: `Draw1-v0.7.0-Windows-x64-Setup-Unsigned.exe`.
- `SHA256SUMS.txt` records output hashes. The packaged Draw1 executable hash matches the Release build hash above.
- Compared all 34 original asset files against the work copy; all SHA-256 hashes match.





