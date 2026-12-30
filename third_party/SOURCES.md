# Pinned dependency source manifest

- minizip-ng 4.2.2, tag commit `7b2387161c542fa9f427352dcdef76097d0d692b` (`zlib-ng/minizip-ng`).
- zlib 1.3.2, tag commit `da607da739fa6047df13e66a2af6b8bec7c2a498` (`madler/zlib`).
- Source is vendored under `third_party/`; no network fetch is enabled for configure or build.
- minizip-ng feature set: ZIP/deflate only; compatibility layer, encryption, bzip2, LZMA/XZ, zstd, tests, and fetch are disabled.
- Both upstream license files remain beside the sources; see `THIRD-PARTY-NOTICES.md`.


