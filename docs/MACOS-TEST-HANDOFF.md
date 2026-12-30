# Draw1 v0.7.0 macOS test handoff

## Build target

This is an unsigned macOS test build. The project uses C++20, CMake, and Qt 6.12+. A Mac needs the matching Qt macOS kit and Apple command-line tools. The existing scripts/build-macos.sh runs the build and tests, deploys Qt/QML dependencies, and creates an unsigned DMG for the current Mac architecture.

## Build on a Mac

1. Copy and extract the Draw1 v0.7.0 Community Source Pack.
2. Install Apple command-line tools with xcode-select --install.
3. Install Qt 6.12+ for the Mac architecture with Qt Quick, Qt Quick Controls, Test, and macdeployqt.
4. Open Terminal in the extracted Draw1-v0.7.0-Community-Source-Pack folder.
5. Set QT_DIR to the installed macOS Qt kit and run:

        export QT_DIR="$HOME/Qt/6.12.0/macos"
        bash ./scripts/build-macos.sh

6. If all steps pass, find the DMG in dist/ with a name such as Draw1-v0.7.0-macos-arm64.dmg.
7. Open the DMG and copy Draw1.app to a test folder. The app is unsigned and unnotarized. macOS may show a security warning.

## Licence

The custom Draw1 Free Community and No-Resale Licence permits free use, builds, modification, and sharing. It prohibits paid Draw1 software distribution. Artists may sell artwork that they created using Draw1. Read LICENSE.

## Evidence boundary

The source pack’s Windows build and all 10 CTest suites passed on Qt 6.12.0/MSVC 2022. No native macOS build, Apple Silicon/Intel app launch, signing, notarisation, Apple Pencil, or physical Mac runtime evidence exists yet. This is a test handoff, not a customer release.
