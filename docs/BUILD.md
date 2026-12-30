# Build Draw1 v0.7.3 on Windows

## Requirements

- Windows 10/11 x64.
- Visual Studio 2022 with Desktop development with C++ and Windows SDK.
- CMake 3.21+.
- Qt 6.12.0 MSVC 2022 64-bit with Core, Gui, Qml, Quick, Quick Controls 2, Widgets, Print Support, and Test.
- C++20 compiler support.

## Build and test

1. Open an x64 Visual Studio developer PowerShell in the project root.
2. Set DRAW1_QT_DIR to the installed Qt MSVC kit if it is not at the path expected by build-windows.bat.
3. Run build-windows.bat to configure, build, and stage a portable folder under dist.
4. Run test.bat to build and execute the registered automated test suites.
5. Read docs/TESTING.md for manual checks and known evidence limits.

The versioned Windows verification record is in Draw1Build/draw1_memory.md.

## Licence

The custom Draw1 licence permits free use and sharing but prohibits charging for Draw1 or modified Draw1 software. It allows artists to sell original artwork created using Draw1. Read LICENSE before building or sharing.


Mac source build instructions: docs/MACOS-BUILD.md.

