# Draw1 v0.7.0 Project Brief

## Purpose
A stable, offline painting app upgrade that reduces memory and data-loss risk while adding practical selections and OpenRaster exchange.

## User
Illustrators using desktop mouse/pen input and tablet touch/stylus. New controls must have keyboard access, visible focus and accessible names.

## Success
- Existing v0.6 `.draw1` files open with supported content intact.
- CPU, GPU and RAM use are profiled and bounded where the application owns the resources. In-app coordinators schedule ordinary local background tasks; no coding agents or online services.
- Resource limits reject unsafe operations before mutating the active document.
- Save/recovery/import failures preserve the last known-good work.
- Users can select, edit and undo selected areas.
- Supported OpenRaster fields round-trip; unsupported features are disclosed.
- Windows x64 build, tests, portable package and launch/save/open smoke check pass.
- Platform status matches evidence. No network, telemetry, accounts, or online AI.

## Assumptions
- v0.6.0 source remains unchanged at `E:/new try outs/Draw1/Draw1-v0.6.0`.
- New pack path: `I:\ - Codex\Projects\Draw1-v0.7.0-StarterPack`.
- Windows is the first release gate; other targets are conditional on real builds and smoke checks.
- The initially proposed 1 GiB tracked document working-set cap is a design target pending measured benchmark and hardware suitability review.

## Out of scope
Tiled-engine rewrite, multithreaded brush stamping, PSD/TIFF, vector layers, selection feathering, cloud, telemetry, AI, or network features.

## Delivery constraint: Bob works directly on the implementation; no coding-agent or subagent delegation. In-app background workers are local, deterministic application tasks only.

Decision owner
Karl. Design approval and implementation-plan approval are separate gates.




