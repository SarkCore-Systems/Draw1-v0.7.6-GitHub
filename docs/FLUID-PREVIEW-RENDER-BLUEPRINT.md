# Fluid preview rasterisation prototype

12/11/2026. Convert an experimental wet-state snapshot into a bounded transparent preview region. The preview uses total mobile plus deposited pigment, pigment-weighted linear RGB, an explicitly approximate opacity curve 1-exp(-mass), and linear-to-sRGB conversion. Water alone is transparent. It is a provisional visual approximation, not a spectral pigment model or physical paint accuracy.

Validate document dimensions, record positions, unique records, non-negative finite channel values and the requested region before allocation. Use premultiplied alpha for Qt and publish an output only when all work succeeds. Bound region memory; reject oversized regions and malformed input without changing the caller's previous image. The preview is independent of Document, layer composition, selection-mask capture and UI. It must not be used to advertise fluid paint until real history, native saving, worker ownership, resource accounting, alpha/mask barriers and visual review are complete.

Verification: transparent empty/water-only state, opaque increasing pigment, linear red-blue mixing, deposited/mobile equivalence, crop coordinates, invalid/duplicate input and allocation bounds; compare reference images before artistic tuning. CPU work is proportional to records and preview pixels, with explicit peak allocation limits. No GPU speed claim.
