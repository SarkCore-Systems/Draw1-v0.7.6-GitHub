# Build Draw1 v0.7.0 on macOS

This source pack includes a macOS build path for community developers. The custom licence permits free use and sharing but prohibits charging for Draw1 software or modified builds. Artists may sell original artwork they create using Draw1. Read LICENSE.

## Requirements

- macOS 14 is the configured GitHub Actions target. Other macOS versions are not verified here.
- Xcode Command Line Tools.
- CMake 3.21+.
- Qt 6.12+ macOS kit with Core, Gui, Qml, Quick, Quick Controls, Test, and macdeployqt. The workflow uses Qt 6.12.0 clang_64.

## Build locally

1. Install Apple command-line tools using xcode-select --install.
2. Install a Qt macOS kit and note its path.
3. Open Terminal in the Draw1 v0.7.0 project root.
4. Set QT_DIR and run:

        export QT_DIR="$HOME/Qt/6.12.0/macos"
        bash ./scripts/build-macos.sh

   You may use QT_ROOT_DIR instead.

5. The script runs only on macOS. It builds the non-demo app, runs tests, deploys Qt/QML dependencies, then creates an unsigned DMG under dist if all steps succeed.
6. The DMG name includes the version and current Mac architecture, for example Draw1-v0.7.0-macos-arm64.dmg or an x86_64 variant.

The app is unsigned and unnotarized. macOS may display a security warning. Signing and notarisation are not configured.

## GitHub workflow and limits

.github/workflows/build.yml configures a macos-14 runner, installs Qt 6.12.0 clang_64, runs scripts/build-macos.sh, and uploads the DMG. The workflow configuration has not yet been run from this source pack.

There is no physical Mac build or launch evidence in this handoff. Apple Silicon/Intel compatibility, save/open, pen pressure, Apple Pencil, accessibility, and display layouts need physical Mac testing. This is a build guide, not a claim that Mac support has been validated.
