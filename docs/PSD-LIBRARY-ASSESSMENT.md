# PSD library assessment — 12/11/2026

Status: research only. Draw1 does not yet import or export PSD. Do not silently flatten a layered document or claim Photoshop compatibility.

## Candidate

PhotoshopAPI is a C++20 PSD/PSB reader and writer. Its repository declares BSD 3-Clause terms, including retention of copyright notices in source and binary distributions. Its CMake configuration permits Python bindings to be disabled; no Python runtime is required by that option itself. The inspected master configuration declares version 0.9.1; this is not a pinned release or a verified build.

Sources: https://github.com/EmilDohne/PhotoshopAPI ; https://raw.githubusercontent.com/EmilDohne/PhotoshopAPI/master/LICENSE ; https://raw.githubusercontent.com/EmilDohne/PhotoshopAPI/master/CMakeLists.txt ; https://raw.githubusercontent.com/EmilDohne/PhotoshopAPI/master/vcpkg.json

## Dependencies and critique

The inspected configuration requires OpenImageIO, libdeflate, Eigen3, fmt and stduuid, and includes other third-party components. Python, examples, tests and benchmarks have separate build switches. OpenImageIO and its transitive dependencies may substantially increase build and package size. Each included component and its transitive dependencies needs its own licence and distribution review. The declared versions are not evidence that the complete dependency tree builds offline with Draw1's toolchain.

A PSD parser is exposed to untrusted, potentially very large and complex files. Before integration, establish input bounds, cancellation, CPU and RAM budgets, failure isolation and behaviour for malformed files. Map supported layers, masks, blending, colour profiles, bit depths, effects and groups explicitly. A successful read/write alone does not establish compatibility with Photoshop or other editors.

## Next steps

1. Pin an audited upstream commit and dependency versions in a disposable separate build; record licences and notices for the complete dependency tree.
2. Build C++ only with the existing Windows Qt/MSVC toolchain, without adding a Python runtime. Measure package size and test offline reproducibility.
3. Make a bounded PSD adapter with explicit unsupported-feature reporting; preserve existing artwork and targets on failure.
4. Test representative independently generated layered PSD files, malformed inputs, resource limits and round trips in other applications before exposing support.

Do not include this library in a release until these checks are complete. Flat TIFF, BMP and the first-frame GIF import in the current preview are separate features.
