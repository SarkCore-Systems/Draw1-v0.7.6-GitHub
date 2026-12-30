# Draw1 v0.7.6 Community Source Pack

**Created by Karl J. Fox · SarkCore Systems © 2025**

Draw1 is source-available under the [Free Community and No-Resale Licence](LICENSE). You may contribute and share it free of charge with the corresponding source. Artists may sell their original artwork.

[Android build guide](docs/ANDROID-BUILD.md) · [Contributing](CONTRIBUTING.md) · [Feature register](docs/FEATURE-REGISTER.md)

Draw1 is a desktop drawing application by artist Karl J. Fox, creator of SarkCore Systems. This pack is intended for free use, building, modification, and community contributions on Windows and macOS.

**Version:** 0.7.6 (workspace usability testing build)  

On a wide window, the default Brushes, Reference, puck, Layers and Colour positions follow `default layout.jpg`. Panels and toolbars show a docking outline near edges and neighbours. **Settings → Reset workspace layout** restores the arrangement.

**Vector layer rollback:** v0.7.6 no longer offers vector layers. Older vector `.draw1` layers are converted to raster layers on open when memory allows. Keep the original and save a new copy. Draw1 v0.7.7 was withdrawn at Karl's request.
**Licence:** Draw1 Free Community and No-Resale Licence v1.0  
**Status:** Source-available community build pack. It is not OSI Open Source because its licence prohibits selling Draw1 software.  
**Platforms:** Windows 10/11 x64; macOS build path included. The Mac build still requires verification on Apple hardware.

## What “free” means for Draw1

Anyone may use, build, modify, and share Draw1 without a fee, following the included licence. No one may sell or charge for Draw1, a modified Draw1 build, or access to its functionality. When sharing a compiled build, they must also provide the complete source for that exact version, including the original Draw1 source and any modifications, at no charge.

Artists may sell, license, or exhibit artwork they create using Draw1. The restriction applies to the software, not the artist’s original artwork.

The source is placed in a folder named Draw1 Open-Source at the creator’s request. Because the licence prohibits commercial redistribution, the pack must be described as source-available, not open source.

## Build and contribute

- Windows: see docs/BUILD.md; use build-windows.bat and test.bat with Qt 6.12 and Visual Studio 2022.
- macOS: see docs/MACOS-BUILD.md; use scripts/build-macos.sh with Qt 6.12+ and Apple command-line tools.
- Contributing: read CONTRIBUTING.md and the licence before submitting work.
- Tests: see docs/TESTING.md. State which checks you ran and which remain unverified.

Choose **File → New picture → Start paper picture** for A3 or A2 at 300, 600, 1200 or 2400 DPI. [Paper picture instructions](docs/print-instructions.md)
Choose Horizontal or Vertical in New picture. The choice also applies to A3 and A2 paper pictures.

The v0.7.1a trial adds an optional Colour workspace. Open **Colour** to arrange tools and create palettes. Press **Shift+C** over the drawing window for the quick colour wheel. Turn off **Custom colour workspace** under **Settings → General** to return to the standard panel. [Colour workspace instructions](docs/specs/2026-12-07-draw1-v0.7.1a-colour-workspace-instructions.md)

Use **File → Open reference image…** to view a separate local image beside the canvas. The mouse wheel zooms, dragging pans, and right-clicking picks the brush colour. [Reference viewer instructions](docs/specs/2026-12-07-draw1-v0.7.1a-reference-viewer-instructions.md)
The toolbar Reference button shows or hides that panel. Use Open inside the panel to choose an image. The Colour panel has brighter built-in swatches.

[Draw1 development record](Draw1Build/draw1_memory.md) contains the Windows verification history, including the v0.7.1a trial. The GitHub Actions workflow covers Windows and macOS builds. Native macOS testing for this trial is pending.

## About Karl

Karl J. Fox is an artist and the creator of Draw1 and SarkCore Systems. He wanted reliable, stable drawing tools that people could use without paying for the software. He originally preferred to make his own proprietary software so he could shape the tools around the needs he saw as an artist. He is now making Draw1 available for free community use and contributions, while keeping the software itself non-commercial: nobody may sell Draw1 or modified Draw1 software. Artists remain free to sell the original artwork they create with it.

This project is independent. It keeps its own documentation, changelog, roadmap, contributor records, and release plan. This source snapshot has no Git history; its changelog and release notes do not replace commit history.

## Licence and third-party components

Read LICENSE before using or sharing Draw1. Third-party components have separate licences listed in THIRD-PARTY-NOTICES.md. The custom Draw1 licence does not change the rights granted by those third-party licences.

The no-resale terms are custom and need qualified New Zealand legal review before broad public distribution. The starter pack and source are prepared; no public GitHub repository or release has been created by this change.



