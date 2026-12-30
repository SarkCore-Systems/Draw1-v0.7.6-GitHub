# Draw1 v0.8.0 export safety and BMP slice

Purpose: each exported file must use the format named by its extension. Provide explicit BMP export, requested by Karl, while rejecting unsupported PSD, GIF and TIFF output clearly until their codecs and semantics are designed.

Architecture: Session selects an encoder from a small allowlist before flattening or opening the destination. Reuse Qt PNG, JPEG and BMP encoders and PDF writer. QSaveFile stages local writes; Android content providers lack atomic replacement and retain their existing limitations. Export stays flattened; native artwork is never modified. Preserve the existing no-extension PNG default for local files.

Critique: unknown suffixes must not overwrite files or create PNG disguised as another format. JPEG lacks alpha. BMP has no guaranteed portable alpha semantics, so export a white-backed RGB image. Plugin/encoder failure and allocation failure must not truncate destination. Do not claim TIFF, GIF or PSD export. Large image flattening remains a UI responsiveness and RAM concern and needs separate work. Inputs must be tested with mixed-case suffixes and real file signatures, including unsupported pre-existing files, and UI filter must match implemented formats.

Acceptance: BMP signature and round-trip, PNG/JPEG signatures and default PNG, unsupported suffix refused with pre-existing bytes unchanged, export does not change the document, and full relevant test suite passes. Deliver as development preview only; physical verification and full blueprint remain open.
`nTIFF extension: use the bundled Qt TIFF plugin only when it can encode; add explicit .tif/.tiff import and flat export, preserve alpha as supported, validate actual format bytes and reopen, and fail safely if plugin missing. GIF: test and document still-image import separately; no animation or GIF export claim without a writer. PSD remains pending dependency and fidelity review.
