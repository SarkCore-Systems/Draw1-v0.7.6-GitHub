# Draw1 v0.7.6 Android build and verification

Use the matching Qt 6.12 Android and desktop host kits, JDK 21, Ninja, Android SDK 36 and NDK 27.2. Set JAVA_HOME, ANDROID_SDK_ROOT, ANDROID_NDK_ROOT and QT_HOST_PATH for your machine. With Ninja on PATH, run from the repository root in PowerShell.

    & "$env:QT_ANDROID_KIT/bin/qt-cmake.bat" -S . -B build/android -G Ninja "-DQT_HOST_PATH=$env:QT_HOST_PATH" "-DANDROID_SDK_ROOT=$env:ANDROID_SDK_ROOT" "-DANDROID_NDK_ROOT=$env:ANDROID_NDK_ROOT" -DDRAW1_DEMO=OFF -DDRAW1_BUILD_TESTS=OFF -DCMAKE_BUILD_TYPE=Debug
    cmake --build build/android --target apk --parallel 4

Set QT_ANDROID_KIT to the arm64_v8a or x86_64 Qt kit before configuring. Use separate build directories for different processors. Install the debug APK from android-build/build/outputs/apk/debug beneath the build directory.

Qt 6.12 automatically scans the entire source directory including packaged Windows styles. The Android target limits the scan to qml and provides a relative import directory for the Draw1 module registered by AppSetup. Recheck the generated qml-root-path after Qt upgrades because the finalisation property is internal.

Use a Vulkan-capable Android emulator. Check for a white canvas, draw a diagonal stroke, undo it and swipe the ribbon to reach additional tools. Physical devices use the default Qt renderer. Physical device testing is pending.
