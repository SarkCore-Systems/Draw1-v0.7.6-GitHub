# Draw1 v0.7.0 build verification

**Pack:** Draw1 v0.7.0 Community Source Pack  
**Date:** 02/12/2026  
**Windows:** Build and automated tests completed successfully from this clean pack.  
**macOS:** Not tested on a Mac.

## Windows result

The pack was configured with Qt 6.12.0 MSVC 2022, built with Visual Studio 2022, and tested using test.bat with DRAW1_DEMO=OFF.

Result: **10/10 CTest suites passed.** The app executable and test targets compiled successfully.

The test suites were: fluidpaint, fluidcontroller, engine, coordinator, resources, selection, scratch, ziparchive, openraster, and ui.

This verifies the clean source pack on the Windows build environment used for this check. It does not verify installer operation, signing, full manual workflows, graphics hardware, or performance.

## macOS result

No native macOS build or launch was performed. The macOS workflow is configured in .github/workflows/build.yml and the source instructions are in docs/MACOS-BUILD.md. The macOS DMG is unsigned and unnotarized. Run the GitHub Actions workflow and test on physical supported Macs before claiming macOS verified.

## Source-available licence status

The pack uses the custom Draw1 Free Community and No-Resale Licence v1.0. It permits no-charge use, builds, modifications, sharing, and contributions. It prohibits charging for Draw1 or modified Draw1 software. Artists may sell original artwork they create using Draw1.

This custom licence is source-available, not OSI Open Source. Obtain qualified New Zealand legal review before publishing the repository or binaries.
