# Draw1 - Copyright (c) 2025-2026 SarkCore Systems and Karl J. Fox.
# SPDX-License-Identifier: LicenseRef-Draw1-Free-Community-No-Resale
#
 
cmake_minimum_required(VERSION 3.21)

file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/VERSION" DRAW1_VERSION LIMIT_COUNT 1)
string(STRIP "${DRAW1_VERSION}" DRAW1_VERSION)

if(NOT DRAW1_VERSION MATCHES "^([0-9]+\\.[0-9]+\\.[0-9]+)([a-z])?$")
    message(FATAL_ERROR "Invalid Draw1 VERSION: ${DRAW1_VERSION}")
endif()
# Build-system and platform metadata require numbers. The app displays the full label.
project(Draw1 VERSION ${CMAKE_MATCH_1} LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

option(DRAW1_BUILD_TESTS "Build the automated tests" ON)
option(DRAW1_TEST_STYLUS "Also test pen pressure by injecting stylus events (uses Qt private headers)" OFF)

find_package(Qt6 6.12 REQUIRED COMPONENTS Core Gui Qml Quick QuickControls2)

# Pinned, local ZIP/deflate dependencies. No configure-time network fetching.
set(BUILD_SHARED_LIBS OFF CACHE BOOL "Build bundled compression libraries statically" FORCE)
set(ZLIB_BUILD_SHARED OFF CACHE BOOL "Build bundled zlib statically" FORCE)
set(ZLIB_BUILD_STATIC ON CACHE BOOL "Build bundled zlib statically" FORCE)
set(ZLIB_BUILD_TESTING OFF CACHE BOOL "Do not build zlib examples" FORCE)
set(ZLIB_INSTALL ON CACHE BOOL "Generate a local zlib CMake package config" FORCE)
add_subdirectory(third_party/zlib-1.3.2 EXCLUDE_FROM_ALL)
set(ZLIB_DIR "${zlib_BINARY_DIR}" CACHE PATH "Use the locally built zlib package" FORCE)
set(CMAKE_FIND_PACKAGE_PREFER_CONFIG TRUE)
set(MZ_COMPAT OFF CACHE BOOL "Disable legacy minizip API" FORCE)
set(MZ_ZLIB ON CACHE BOOL "Enable ZIP deflate" FORCE)
set(MZ_ZLIB_FLAVOR "zlib" CACHE STRING "Use the vendored zlib" FORCE)
set(MZ_BZIP2 OFF CACHE BOOL "Disable bzip2" FORCE)
set(MZ_LZMA OFF CACHE BOOL "Disable LZMA/XZ" FORCE)
set(MZ_PPMD OFF CACHE BOOL "Disable PPMd and its external source fetch" FORCE)
set(MZ_ZSTD OFF CACHE BOOL "Disable zstd" FORCE)
set(MZ_LIBCOMP OFF CACHE BOOL "Disable platform compression" FORCE)
set(MZ_OPENSSL OFF CACHE BOOL "Disable encryption" FORCE)
set(MZ_PKCRYPT OFF CACHE BOOL "Disable ZipCrypto" FORCE)
set(MZ_WZAES OFF CACHE BOOL "Disable AES encryption" FORCE)
set(MZ_BUILD_TESTS OFF CACHE BOOL "Do not build minizip command-line tests" FORCE)
set(MZ_BUILD_UNIT_TESTS OFF CACHE BOOL "Do not build minizip tests here" FORCE)
set(MZ_BUILD_FUZZ_TESTS OFF CACHE BOOL "Do not build minizip fuzz targets" FORCE)
set(MZ_FETCH_LIBS OFF CACHE BOOL "Disable dependency fetching" FORCE)
set(MZ_FORCE_FETCH_LIBS OFF CACHE BOOL "Do not override local dependency selection" FORCE)
add_subdirectory(third_party/minizip-ng-4.2.2 EXCLUDE_FROM_ALL)

if(MSVC)
    add_compile_options(/W4 /permissive- /utf-8)
else()
    add_compile_options(-Wall -Wextra)
endif()

# ---------------------------------------------------------------- engine ----
# Pure painting engine. Depends on Qt Gui only (no UI), so it is easy to test.
add_library(draw1core STATIC
    src/io/ZipArchive.h     src/io/ZipArchive.cpp
    src/io/ZipWriter.h      src/io/ZipWriter.cpp
    src/io/OpenRasterAdapter.h src/io/OpenRasterAdapter.cpp
    src/core/Types.h
    src/core/PenTilt.h
    src/core/Greyscale.h
    src/core/GridPatch.h
    src/core/BrushPreset.h   src/core/BrushPreset.cpp
    src/core/Surfaces.h      src/core/Surfaces.cpp
    src/core/StrokeShaper.h  src/core/StrokeShaper.cpp
    src/core/BrushEngine.h   src/core/BrushEngine.cpp
    src/core/Document.h      src/core/Document.cpp
    src/core/DocumentBudget.h src/core/DocumentBudget.cpp
    src/core/SelectionModel.h src/core/SelectionModel.cpp
)
target_include_directories(draw1core PUBLIC src)
target_link_libraries(draw1core PUBLIC Qt6::Core Qt6::Gui)
target_link_libraries(draw1core PUBLIC MINIZIP::minizip)

# -------------------------------------------------------------------- app ----
set(DRAW1_UI_SOURCES
    src/app/InAppTaskCoordinator.h src/app/InAppTaskCoordinator.cpp
    src/app/InAppResourceCoordinator.h src/app/InAppResourceCoordinator.cpp
    src/app/ScratchDiskManager.h src/app/ScratchDiskManager.cpp
    src/ui/Session.h         src/ui/Session.cpp
    src/ui/Prefs.h           src/ui/Prefs.cpp
    src/ui/LayerModel.h      src/ui/LayerModel.cpp
    src/ui/CanvasItem.h      src/ui/CanvasItem.cpp
    src/ui/ColorWheelItem.h  src/ui/ColorWheelItem.cpp
    src/ui/ColourWorkspace.h src/ui/ColourWorkspace.cpp
    src/ui/PaperCanvas.h src/ui/PaperCanvas.cpp
    src/ui/ReferenceImageItem.h src/ui/ReferenceImageItem.cpp
    src/ui/ImageProviders.h  src/ui/ImageProviders.cpp
    src/ui/AppSetup.h        src/ui/AppSetup.cpp
    src/ui/Gallery.h         src/ui/Gallery.cpp
    src/ui/GuideOverlay.h    src/ui/GuideOverlay.cpp
    src/ui/PointerTracker.h  src/ui/PointerTracker.cpp
    src/ui/ScreenPicker.h    src/ui/ScreenPicker.cpp
    qml/qml.qrc
)

# A demonstration build shows "DEMO" in the window title and on the toolbar.
option(DRAW1_DEMO "Mark this build as a demonstration version" ON)

qt_add_executable(Draw1 WIN32 MACOSX_BUNDLE src/main.cpp ${DRAW1_UI_SOURCES})
target_compile_definitions(Draw1 PRIVATE DRAW1_VERSION="${DRAW1_VERSION}")
if(DRAW1_DEMO)
    target_compile_definitions(Draw1 PRIVATE DRAW1_DEMO)
endif()
target_link_libraries(Draw1 PRIVATE draw1core Qt6::Qml Qt6::Quick Qt6::QuickControls2)

if(WIN32 OR (APPLE AND NOT IOS) OR (UNIX AND NOT ANDROID AND NOT APPLE))
    find_package(Qt6 REQUIRED COMPONENTS PrintSupport Widgets)
    target_compile_definitions(Draw1 PRIVATE DRAW1_NATIVE_PRINT)
    target_link_libraries(Draw1 PRIVATE Qt6::PrintSupport Qt6::Widgets)
endif()

# Static Qt builds (the single-file Windows EXE) need the QML plugins linked in.
qt_import_qml_plugins(Draw1)

if(ANDROID)
    # AppSetup registers Draw1 types directly. Give deployment tools the module URI.
    # androiddeployqt checks quoted paths literally when the project path contains spaces.
    configure_file(qml/Draw1/qmldir imports/Draw1/qmldir COPYONLY)
    set_property(TARGET Draw1 PROPERTY QT_QML_IMPORT_PATH "imports")
    # Qt 6.12 adds the entire project including Windows deployment files at finalisation.
    cmake_language(DEFER CALL set_property TARGET Draw1 PROPERTY _qt_android_native_qml_root_paths "${CMAKE_CURRENT_SOURCE_DIR}/qml")
    # android/ holds only the launcher icon; Qt supplies the manifest.
    set_target_properties(Draw1 PROPERTIES
        QT_ANDROID_PACKAGE_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/android"
        QT_ANDROID_PACKAGE_NAME "nz.sarkcore.draw1"
        QT_ANDROID_APP_NAME "Draw1"
        QT_ANDROID_APP_ICON "@drawable/icon"
        QT_ANDROID_VERSION_NAME "${DRAW1_VERSION}"
        QT_ANDROID_VERSION_CODE 1
        QT_ANDROID_MIN_SDK_VERSION 28
    )
endif()

if(WIN32)
    # application icon + version details shown by Windows Explorer
    enable_language(RC)
    configure_file(assets/draw1.rc.in "${CMAKE_CURRENT_BINARY_DIR}/draw1.rc" @ONLY)
    target_sources(Draw1 PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/draw1.rc")
endif()

if(APPLE AND NOT IOS)
    # Draw1.app: icon, version, and "this app opens .draw1 pictures"
    # oldest macOS the app claims to run on (build-macos.sh passes what the Qt in use supports)
    if(CMAKE_OSX_DEPLOYMENT_TARGET)
        set(DRAW1_MACOS_MIN "${CMAKE_OSX_DEPLOYMENT_TARGET}")
    else()
        set(DRAW1_MACOS_MIN "12.0")
    endif()
    set(DRAW1_ICNS "${CMAKE_CURRENT_SOURCE_DIR}/assets/draw1.icns")
    target_sources(Draw1 PRIVATE "${DRAW1_ICNS}")
    set_source_files_properties("${DRAW1_ICNS}" PROPERTIES MACOSX_PACKAGE_LOCATION "Resources")
    set_target_properties(Draw1 PROPERTIES
        MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/assets/Info.plist.in"
        MACOSX_BUNDLE_BUNDLE_NAME "Draw1"
        MACOSX_BUNDLE_GUI_IDENTIFIER "nz.sarkcore.draw1"
        MACOSX_BUNDLE_BUNDLE_VERSION "${DRAW1_VERSION}"
        MACOSX_BUNDLE_SHORT_VERSION_STRING "${DRAW1_VERSION}"
        MACOSX_BUNDLE_ICON_FILE "draw1.icns"
        MACOSX_BUNDLE_COPYRIGHT "Copyright (c) 2025-2026 SarkCore Systems and Karl J. Fox; Draw1 Free Community and No-Resale Licence v1.0."
    )
endif()

if(WIN32 AND NOT MSVC)
    # MinGW: fold the compiler runtime into the EXE so it runs on any PC.
    target_link_options(Draw1 PRIVATE -static -static-libgcc -static-libstdc++)
endif()

# ------------------------------------------------------------------ tests ----
if(DRAW1_BUILD_TESTS AND NOT ANDROID AND NOT CMAKE_CROSSCOMPILING)
    find_package(Qt6 QUIET COMPONENTS Test)
    if(DRAW1_TEST_STYLUS)
        find_package(Qt6 QUIET COMPONENTS GuiPrivate)
    endif()
    if(Qt6Test_FOUND)
        enable_testing()
        add_executable(tst_fluidpaint tests/tst_fluidpaint.cpp src/core/FluidSnapshotCodec.h src/core/FluidSnapshotCodec.cpp
            src/core/FluidPreview.h src/core/FluidClock.h src/core/FluidTimedSurface.h src/core/FluidContactColour.h
            src/core/FluidWork.h src/core/FluidWork.cpp)
        target_include_directories(tst_fluidpaint PRIVATE src)
        target_link_libraries(tst_fluidpaint PRIVATE Qt6::Core Qt6::Gui Qt6::Test)
        add_test(NAME fluidpaint COMMAND tst_fluidpaint)
        add_executable(tst_fluidcontroller tests/tst_fluidcontroller.cpp src/app/FluidWorkController.h src/app/FluidWorkController.cpp
            src/app/InAppTaskCoordinator.h src/app/InAppTaskCoordinator.cpp src/app/InAppResourceCoordinator.h src/app/InAppResourceCoordinator.cpp
            src/core/FluidWork.h src/core/FluidWork.cpp src/core/FluidSnapshotCodec.h src/core/FluidSnapshotCodec.cpp)
        target_include_directories(tst_fluidcontroller PRIVATE src)
        target_link_libraries(tst_fluidcontroller PRIVATE Qt6::Core Qt6::Gui Qt6::Test)
        add_test(NAME fluidcontroller COMMAND tst_fluidcontroller)
        add_executable(tst_engine tests/tst_engine.cpp)
        target_link_libraries(tst_engine PRIVATE draw1core Qt6::Test)
        add_test(NAME engine COMMAND tst_engine)

        add_executable(tst_coordinator tests/tst_coordinator.cpp src/app/InAppTaskCoordinator.h src/app/InAppTaskCoordinator.cpp)
        target_include_directories(tst_coordinator PRIVATE src)
        target_link_libraries(tst_coordinator PRIVATE Qt6::Core Qt6::Test)
        add_test(NAME coordinator COMMAND tst_coordinator)

        add_executable(tst_resources tests/tst_resources.cpp src/app/InAppResourceCoordinator.h src/app/InAppResourceCoordinator.cpp src/core/DocumentBudget.h src/core/DocumentBudget.cpp)
        target_include_directories(tst_resources PRIVATE src)
        target_link_libraries(tst_resources PRIVATE Qt6::Core Qt6::Gui Qt6::Test)
        add_test(NAME resources COMMAND tst_resources)

        add_executable(tst_selection tests/tst_selection.cpp src/core/SelectionModel.h src/core/SelectionModel.cpp)
        target_include_directories(tst_selection PRIVATE src)
        target_link_libraries(tst_selection PRIVATE Qt6::Core Qt6::Gui Qt6::Test)
        add_test(NAME selection COMMAND tst_selection)

        add_executable(tst_scratch tests/tst_scratch.cpp src/app/ScratchDiskManager.h src/app/ScratchDiskManager.cpp)
        target_include_directories(tst_scratch PRIVATE src)
        target_link_libraries(tst_scratch PRIVATE Qt6::Core Qt6::Test)
        add_test(NAME scratch COMMAND tst_scratch)

        add_executable(tst_ziparchive tests/tst_ziparchive.cpp src/io/ZipArchive.h src/io/ZipArchive.cpp src/io/ZipWriter.h src/io/ZipWriter.cpp)
        target_include_directories(tst_ziparchive PRIVATE src)
        target_link_libraries(tst_ziparchive PRIVATE Qt6::Core Qt6::Test MINIZIP::minizip zlibstatic)
        add_test(NAME ziparchive COMMAND tst_ziparchive)

        add_executable(tst_openraster tests/tst_openraster.cpp)
        target_link_libraries(tst_openraster PRIVATE draw1core Qt6::Test)
        add_test(NAME openraster COMMAND tst_openraster)

        add_executable(tst_ui tests/tst_ui.cpp ${DRAW1_UI_SOURCES})
        target_compile_definitions(tst_ui PRIVATE DRAW1_VERSION="${DRAW1_VERSION}")
        if(DRAW1_DEMO)
            target_compile_definitions(tst_ui PRIVATE DRAW1_DEMO)
        endif()
        target_link_libraries(tst_ui PRIVATE draw1core Qt6::Qml Qt6::Quick Qt6::QuickControls2 Qt6::Test)
        if(DRAW1_TEST_STYLUS AND TARGET Qt6::GuiPrivate)
            # lets the test inject genuine stylus events (pressure) through Qt's platform layer
            target_link_libraries(tst_ui PRIVATE Qt6::GuiPrivate)
            target_compile_definitions(tst_ui PRIVATE DRAW1_HAVE_QPA)
        endif()
        add_test(NAME ui COMMAND tst_ui)
        add_test(NAME workspace_docking COMMAND tst_ui workspaceDefaultAndMagneticDocking)
        set_tests_properties(workspace_docking PROPERTIES ENVIRONMENT "${_draw1_ui_test_environment};DRAW1_WORKSPACE_UI_TEST=1")
        add_test(NAME workspace_controls COMMAND tst_ui workspaceBrushColourAndToolVisibility)
        set_tests_properties(workspace_controls PROPERTIES ENVIRONMENT "${_draw1_ui_test_environment};DRAW1_WORKSPACE_UI_TEST=1")
        set(_draw1_ui_test_environment "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software")
        if(WIN32 AND DEFINED ENV{SystemRoot})
            # Qt 6.12's offscreen plugin has no bundled fonts. Point it at Windows' installed fonts.
            string(APPEND _draw1_ui_test_environment ";QT_QPA_FONTDIR=$ENV{SystemRoot}/Fonts")
        endif()
        set_tests_properties(ui PROPERTIES ENVIRONMENT "${_draw1_ui_test_environment}")
        configure_file(tests/fixtures/dual-monitor-offscreen.json dual-monitor-offscreen.json COPYONLY)
        add_test(NAME dual_monitor_layout COMMAND tst_ui -platform offscreen:configfile=dual-monitor-offscreen.json
                 dualMonitorPanelsFaceCanvas dualMonitorPanelsFollowDrawingDisplay)
        set_tests_properties(dual_monitor_layout PROPERTIES ENVIRONMENT "${_draw1_ui_test_environment}"
                             FAIL_REGULAR_EXPRESSION "SKIP[ ]+: UiTest::dualMonitorPanelsFollowDrawingDisplay")
    endif()
endif()

# Explicitly invoked prototype benchmark; excluded from normal builds and CTest.
add_executable(fluid_benchmark EXCLUDE_FROM_ALL tests/bench_fluidpaint.cpp)
target_include_directories(fluid_benchmark PRIVATE src)
add_executable(fluid_work_benchmark EXCLUDE_FROM_ALL tests/bench_fluidwork.cpp src/core/FluidWork.cpp src/core/FluidSnapshotCodec.cpp)
target_include_directories(fluid_work_benchmark PRIVATE src)
target_link_libraries(fluid_work_benchmark PRIVATE Qt6::Core Qt6::Gui)
add_executable(scratch_benchmark EXCLUDE_FROM_ALL tests/bench_scratch.cpp src/app/ScratchDiskManager.cpp)
target_include_directories(scratch_benchmark PRIVATE src)
target_link_libraries(scratch_benchmark PRIVATE Qt6::Core)



