# Architecture Decision Records — Draw1 v0.7.0

## ADR-001: Preserve the Qt Quick presentation and C++ painting core

- Status: Accepted for v0.7.0 implementation
- Context: v0.6.0 has a functioning Qt Quick interface and an independently testable C++ raster core. Replacing the UI or painting engine would sharply increase regression risk.
- Decision: Keep Qt Quick/QML and the existing C++ domain. Use C++20 for new/changed code. Isolate new memory, selection, archive and recovery behaviour behind testable C++ interfaces.
- Consequences: Lower migration risk; existing QML remains relevant. C++20 feature usage must be checked against the chosen Qt/compiler matrix. Existing large `Document.cpp` and `Session.cpp` should be reduced only where boundaries are needed for these features.
- Revisit when: the selected Qt kit or source baseline cannot build under C++20.

## ADR-002: Keep `.draw1` v2 compatible and keep selections transient

- Status: Accepted as part of the approved design on 15/10/2026
- Context: Persisting selections changes the native file model and needs migration tests. Selection is an editing aid, not image content.
- Decision: Keep `.draw1` v2 unchanged. A selection exists only in the current session; it is not stored in native or OpenRaster output. Selection changes can be undone in-session.
- Consequences: No file migration; users must recreate selections after reopening. The UI and help must state this before save/export.
- Revisit when: Karl requires persistent selections or selection channels.

## ADR-003: Isolate OpenRaster and use a public ZIP library

- Status: Accepted in the v0.7.0 design; Windows build/test verified, macOS build/test pending
- Context: OpenRaster is a ZIP-based interchange format. Qt private ZIP classes are not stable public APIs.
- Decision: Use an adapter with a maintained public ZIP library, strict resource/path limits, safe XML parsing, and staged import. Do not implement ad hoc ZIP parsing.
- Consequences: Use minizip-ng 4.2.2 with zlib 1.3.2, built locally with unnecessary codecs/fetching disabled. Retain both licence notices. The bounded archive reader and Windows test target build offline; macOS build validation remains open.
- Revisit when: dependency review identifies no acceptable library or a newer Qt public API meets requirements.


