// Draw1 - Copyright (c) 2025-2026 SarkCore Systems and Karl J. Fox.
// SPDX-License-Identifier: LicenseRef-Draw1-Free-Community-No-Resale
//
 
import QtQml
import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Window
import Draw1 1.0

ApplicationWindow {
    id: window
    objectName: "mainWindow"
    width: Qt.platform.os === "android" ? Screen.width : 1360
    height: Qt.platform.os === "android" ? Screen.height : 860
    minimumWidth: Qt.platform.os === "android" ? 0 : 480
    minimumHeight: Qt.platform.os === "android" ? 0 : 360
    // Native desktop title bars provide a discoverable move grip and standard
    // maximise/restore controls, including moving between screens.
    readonly property bool customWindowControls: false
    flags: customWindowControls ? (Qt.Window | Qt.FramelessWindowHint) : Qt.Window
    visible: true
    color: Theme.workspace
    title: app.title + "  -  Draw1 v" + app.version + (app.demo ? "  DEMO" : "")

    Rectangle {
        id: startupSplash
        objectName: "startupSplash"
        anchors.fill: parent
        z: 100000
        color: "#19212b"
        Image {
            anchors.centerIn: parent
            width: Math.min(parent.width * 0.7, 480)
            height: Math.min(parent.height * 0.55, 340)
            fillMode: Image.PreserveAspectFit
            source: "qrc:/qml/logo/sarkcore-logo.png"
        }
        MouseArea { anchors.fill: parent }
        Timer { interval: 5000; running: true; onTriggered: startupSplash.visible = false }
    }

    readonly property bool compact: width < 980 || height < 620
    readonly property bool wideWorkspace: width >= 1620 && height >= 700
    readonly property bool onAndroid: Qt.platform.os === "android"
    property bool uiVisible: true
    onUiVisibleChanged: if (!uiVisible) quickColourWheel.close()
    function openQuickColourWheel() {
        if (uiVisible && colourWorkspace.enabled && !app.placing && !settingsDialog.visible && !screenPicker.active)
            quickColourWheel.openAt(window.contentItem.mapFromGlobal(pointer.globalPos()))
    }
    property bool gridPreviewActive: false
    property real gridPreviewAngle: 0
    property real gridPreviewWave: 0
    property real gridPreviewPeriod: 256
    property int gridPreviewWidth: 64
    property int gridPreviewHeight: 64
    property int gridPreviewLine: 1
    property bool gridPreviewSelection: false
    property color gridPreviewColour: "black"
    property string gridPreviewToken: ""
    function startGridPreview() {
        gridPreviewWidth = 64
        gridPreviewHeight = 64
        gridPreviewLine = 1
        gridPreviewSelection = false
        gridPreviewColour = app.color
        gridPreviewAngle = 0
        gridPreviewWave = 0
        gridPreviewPeriod = 256
        gridPreviewToken = app.gridPreviewToken()
        gridPreviewActive = true
    }
    property bool showRulers: false
    property bool showStraightRuler: false
    property point straightRulerA: Qt.point(0, 0)
    property point straightRulerB: Qt.point(0, 0)
    function toggleStraightRuler() {
        showStraightRuler = !showStraightRuler
        if (showStraightRuler) {
            straightRulerA = canvas.itemToCanvas(Qt.point(width * 0.35, height * 0.5))
            straightRulerB = canvas.itemToCanvas(Qt.point(width * 0.65, height * 0.5))
            showToast(qsTr("Drag the handles to adjust the ruler. Draw near its edge to make a straight stroke."))
        }
    }
    property bool dualScreenMode: false
    property bool dualScreenRestoreMaximized: false
    // -1 = not chosen yet (follow the window size), 0 = closed, 1 = open
    property int panelBrushes: -1
    property int panelColor: -1
    property int panelLayers: -1
    property int panelTools: -1
    readonly property bool showBrushes: panelBrushes < 0 ? width >= 700 : panelBrushes === 1
    readonly property bool showColor: panelColor < 0 ? !compact : panelColor === 1
    readonly property bool showLayers: panelLayers < 0 ? !compact : panelLayers === 1
    readonly property bool showTools: panelTools < 0 ? true : panelTools === 1
    readonly property bool drawingTool: app.tool === Session.Brush || app.tool === Session.Line
                                        || app.tool === Session.Rect || app.tool === Session.Triangle
                                        || app.tool === Session.Ellipse

    // ---- full screen (F11): no title bar, covers the taskbar ----------------
    readonly property bool fullScreen: visibility === Window.FullScreen
    property int normalVisibility: Window.Windowed
    function toggleFullScreen() {
        if (visibility === Window.FullScreen) {
            visibility = normalVisibility
        } else {
            normalVisibility = visibility === Window.Maximized ? Window.Maximized : Window.Windowed
            visibility = Window.FullScreen
        }
    }
    function toggleWindowMaximized() {
        if (fullScreen) {
            toggleFullScreen()
        } else if (visibility === Window.Maximized) {
            showNormal()
        } else {
            showMaximized()
        }
    }

    // ---- which panels are open (remembered between runs) --------------------
    function storedPanel(key) {
        return String(prefs.value("panels/" + key, "")) === "" ? -1 : (prefs.flag("panels/" + key, true) ? 1 : 0)
    }
    function loadPanels() {
        panelBrushes = storedPanel("brushes")
        panelColor = storedPanel("color")
        panelLayers = storedPanel("layers")
        panelTools = storedPanel("tools")
    }
    function togglePanel(which) {
        var open = false
        if (which === "brushes") { open = !showBrushes; panelBrushes = open ? 1 : 0 }
        else if (which === "color") { open = !showColor; panelColor = open ? 1 : 0 }
        else if (which === "layers") { open = !showLayers; panelLayers = open ? 1 : 0 }
        else if (which === "tools") { open = !showTools; panelTools = open ? 1 : 0 }
        else return
        prefs.setValue("panels/" + which, open)
    }

    function runMenu(action) {
        if (action === "new") newDialog.open()
        else if (action === "open") openDialog.open()
        else if (action === "save") { if (!app.saveCurrent()) saveDialog.open() }
        else if (action === "saveas") saveDialog.open()
        else if (action === "export") exportDialog.open()
        else if (action === "import") importDialog.open()
        else if (action === "reference") referenceImageDialog.open()
        else if (action === "clear") app.clearLayer()
        else if (action === "greyscale") app.convertActiveLayerToGreyscale()
        else if (action === "gridpatch") gridPatchDialog.open()
        else if (action === "handgrid") window.startGridPreview()
        else if (action === "hideui") window.uiVisible = false
        else if (action === "rulers") window.toggleRulers()
        else if (action === "straightRuler") window.toggleStraightRuler()
        else if (action === "fullscreen") window.toggleFullScreen()
        else if (action === "settings") settingsDialog.open()
        else if (action === "about") aboutDialog.open()
        else if (action === "exportpdf") pdfDialog.open()
        else if (action === "gallery") galleryDialog.open()
        else if (action === "savegallery") { if (app.saveToGallery()) gallery.refresh() }
        else if (action === "library") libraryDialog.open()
    }

    // ---- the clock in the toolbar ---------------------------------------------------
    property bool showClock: true
    property bool clock24: false
    property string clockText: ""
    function updateClock() {
        clockText = Qt.formatTime(new Date(), clock24 ? "HH:mm:ss" : "hh:mm:ss AP")
    }
    function setClock(show, twentyFour) {
        showClock = show
        clock24 = twentyFour
        prefs.setValue("general/showClock", show)
        prefs.setValue("general/clock24", twentyFour)
        updateClock()
    }
    Timer { interval: 1000; running: window.showClock; repeat: true; triggeredOnStart: true; onTriggered: window.updateClock() }

    // ---- workspace: labels, toolbar upright or flat, clock colour, speed ------------------
    function loadWorkspace() {
        showRulers = prefs.flag("workspace/showRulers", false)
        Theme.showLabels = prefs.flag("workspace/showLabels", false)
        Theme.toolbarVertical = prefs.flag("workspace/toolbarVertical", false)
        var c = String(prefs.value("workspace/clockColour", "red"))
        Theme.clockColour = (c === "theme" || Theme.clockColours[c] !== undefined) ? c : "red"
        Theme.glassStill = prefs.flag("workspace/glassStill", true)
    }
    function toggleRulers() {
        showRulers = !showRulers
        prefs.setValue("workspace/showRulers", showRulers)
    }
    function setWorkspace(key, value) {
        if (Theme[key] === value) return
        Theme[key] = value
        prefs.setValue("workspace/" + key, value)
        if (key === "toolbarVertical") Qt.callLater(placeToolbarAfterTurn)
    }
    // A toolbar that has just been turned goes to the obvious place for its new shape:
    // upright against the left edge, flat at the top in the middle.
    property real nudged: 0 // how far the Brushes panel and the pucks moved aside for an upright toolbar
    function placeToolbarAfterTurn() {
        if (Theme.toolbarVertical) {
            topBar.place(8, Math.max(8, (chrome.height - topBar.height) / 2))
            // the Brushes panel and the pucks usually sit at the left edge too: move them clear
            var clear = topBar.x + topBar.width + 8
            nudged = 0
            if (!brushPanel.detached && brushPanel.x < clear) {
                nudged = clear - brushPanel.x
                brushPanel.place(brushPanel.x + nudged, brushPanel.y)
                brushPanel.save()
            }
            if (toolCluster.x < clear + (nudged > 0 ? brushPanel.width : 0)) {
                toolCluster.place(toolCluster.x + Math.max(nudged, clear - toolCluster.x), toolCluster.y)
                toolCluster.save()
            }
        } else {
            topBar.place((chrome.width - topBar.width) / 2, 8)
            topBar.centerX = true
            if (nudged > 0) { // put them back where they were
                if (!brushPanel.detached) { brushPanel.place(brushPanel.x - nudged, brushPanel.y); brushPanel.save() }
                toolCluster.place(toolCluster.x - nudged, toolCluster.y)
                toolCluster.save()
            }
            nudged = 0
        }
        topBar.save()
    }

    // ---- two screens -------------------------------------------------------------------
    // The screen this window is NOT on (the one with the most room), or null.
    function otherScreen() {
        const screens = Qt.application.screens
        const drawingScreen = window.screen
        if (!drawingScreen) return null
        let best = null
        for (var i = 0; i < screens.length; i++) {
            const s = screens[i]
            const mine = s.virtualX === drawingScreen.virtualX && s.virtualY === drawingScreen.virtualY
                         && s.width === drawingScreen.width && s.height === drawingScreen.height
            if (!mine && (best === null || s.width * s.height > best.width * best.height)) best = s
        }
        return best
    }
    // Keep the row near the drawing display when the two screens sit side by side.
    function placeDualScreenPanels(r, onlyDetached) {
        const gap = 12
        const list = [brushPanel, colorPanel, layerPanel]
        const rowWidth = brushPanel.width + colorPanel.width + layerPanel.width + 2 * gap
        const drawingScreen = window.screen
        const onLeft = drawingScreen && r.x + r.width <= drawingScreen.virtualX
                       && r.y < drawingScreen.virtualY + drawingScreen.height
                       && r.y + r.height > drawingScreen.virtualY
        const left = r.x + gap
        let px = onLeft ? Math.max(left, r.x + r.width - gap - rowWidth) : left
        for (const panel of list) {
            if (!onlyDetached || panel.detached)
                panel.detachAt(px, r.y + gap)
            px += panel.width + gap
        }
        const tallHeight = Math.round(r.height - 2 * gap - 40)
        for (const panel of [brushPanel, layerPanel]) {
            if (panel.detached) {
                panel.userHeight = tallHeight
                prefs.setValue("layout/" + panel.panelId + "_h", panel.userHeight)
            }
        }
    }
    function spreadPanels(r) {
        if (!showBrushes) togglePanel("brushes")
        if (!showColor) togglePanel("color")
        if (!showLayers) togglePanel("layers")
        placeDualScreenPanels(r, false)
        prefs.setValue("workspace/twoScreens", true)
        dualScreenMode = true
    }
    function followDrawingScreen() {
        if (!dualScreenMode) return
        const s = otherScreen()
        if (s)
            placeDualScreenPanels(Qt.rect(s.virtualX, s.virtualY, s.width, s.height), true)
        else
            gatherPanels()
    }
    onScreenChanged: if (dualScreenMode) Qt.callLater(followDrawingScreen)

    function useTwoScreens() {
        var s = otherScreen()
        if (s === null) {
            showToast(qsTr("Only one screen is connected."))
            return false
        }
        dualScreenRestoreMaximized = visibility === Window.Maximized
        spreadPanels(Qt.rect(s.virtualX, s.virtualY, s.width, s.height))
        if (!fullScreen && !onAndroid) showMaximized()
        showToast(qsTr("Panels moved to the other screen. The picture has this one to itself."))
        return true
    }
    function toggleDualScreenMode() {
        if (!dualScreenMode)
            return useTwoScreens()
        gatherPanels()
        if (!fullScreen) {
            if (dualScreenRestoreMaximized) showMaximized()
            else if (visibility === Window.Maximized) showNormal()
        }
        dualScreenRestoreMaximized = false
        showToast(qsTr("Panels returned to this screen."))
        return true
    }
    // One window across every screen: for two screens side by side that make one big desk.
    function stretchAcrossScreens() {
        var screens = Qt.application.screens
        if (screens.length < 2) {
            showToast(qsTr("Only one screen is connected."))
            return false
        }
        var l = 1e9, t = 1e9, r = -1e9, b = -1e9
        for (var i = 0; i < screens.length; i++) {
            var s = screens[i]
            l = Math.min(l, s.virtualX); t = Math.min(t, s.virtualY)
            r = Math.max(r, s.virtualX + s.width); b = Math.max(b, s.virtualY + s.height)
        }
        if (fullScreen) toggleFullScreen()
        showNormal()
        x = l; y = t; width = r - l; height = b - t
        showToast(qsTr("Draw1 now spans every screen. Use Settings > Reset workspace layout to return it."))
        return true
    }
    function graphicsName() { return canvas.graphicsApiName() }
    function gatherPanels() {
        brushPanel.dock(); colorPanel.dock(); layerPanel.dock()
        prefs.setValue("workspace/twoScreens", false)
        dualScreenMode = false
    }

    // ---- window size and place, kept between runs -------------------------------------
    function restoreGeometry() {
        if (onAndroid) return
        var g = String(prefs.value("window/geometry", "")).split(" ")
        if (g.length !== 5) return
        var gx = parseInt(g[0]), gy = parseInt(g[1]), gw = parseInt(g[2]), gh = parseInt(g[3])
        if (isNaN(gx) || isNaN(gy) || isNaN(gw) || isNaN(gh) || gw < minimumWidth || gh < minimumHeight || gw > 20000 || gh > 20000) return
        // only if the title bar would be on a screen that exists now
        var screens = Qt.application.screens, seen = false
        for (var i = 0; i < screens.length; i++) {
            var s = screens[i]
            if (gx + 80 >= s.virtualX && gx + 80 <= s.virtualX + s.width && gy + 10 >= s.virtualY && gy + 10 <= s.virtualY + s.height) seen = true
        }
        if (!seen) return
        x = gx; y = gy; width = gw; height = gh
        if (g[4] === "max") showMaximized()
    }
    function saveGeometry() {
        if (onAndroid) return
        var max = visibility === Window.Maximized || (visibility === Window.FullScreen && normalVisibility === Window.Maximized)
        if (visibility === Window.Windowed)
            prefs.setValue("window/geometry", [x, y, width, height, "normal"].join(" "))
        else if (max)
            prefs.setValue("window/geometry", String(prefs.value("window/geometry", [x, y, width, height, "max"].join(" "))).split(" ").slice(0, 4).concat(["max"]).join(" "))
        prefs.setValue("window/fullScreen", visibility === Window.FullScreen)
    }
    property bool allowClose: false
    property bool closeAfterSaveAs: false
    property bool saveAfterReplacementAs: false
    property var pendingReplacement: null
    property string replacementKind: ""
    function requestNewDocument(width, height, background) {
        requestDocumentReplacement("new", function() { app.newDocument(width, height, background) })
    }
    function requestOpenFile(url) {
        requestDocumentReplacement("open", function() { app.openFile(url) })
    }
    function requestDocumentReplacement(kind, action) {
        if (!app.modified) { action(); return }
        pendingReplacement = action
        replacementKind = kind
        closeUnsavedDialog.open()
    }
    function continueWithPendingReplacement() {
        const action = pendingReplacement
        pendingReplacement = null
        replacementKind = ""
        if (action) action()
    }
    function cancelPendingReplacement() {
        pendingReplacement = null
        replacementKind = ""
        closeUnsavedDialog.close()
    }
    function saveAndReplace() {
        if (!pendingReplacement) { saveAndClose(); return }
        closeUnsavedDialog.close()
        if (app.hasFile) {
            if (app.saveCurrent()) continueWithPendingReplacement()
            else closeUnsavedDialog.open()
        } else {
            saveAfterReplacementAs = true
            saveDialog.open()
        }
    }
    function discardAndReplace() {
        if (!pendingReplacement) { discardAndClose(); return }
        if (!app.discardAutosave()) return
        closeUnsavedDialog.close()
        continueWithPendingReplacement()
    }
    function finishClose() {
        closeAfterSaveAs = false
        allowClose = true
        window.close()
    }
    function saveAndClose() {
        closeUnsavedDialog.close()
        if (app.hasFile) {
            if (app.saveCurrent()) finishClose()
            else closeUnsavedDialog.open()
        } else {
            closeAfterSaveAs = true
            saveDialog.open()
        }
    }
    function discardAndClose() {
        if (!app.discardAutosave()) return
        closeUnsavedDialog.close()
        finishClose()
    }
    onClosing: function(close) {
        if (paperWindow.visible) { close.accepted = false; paperWindow.requestActivate(); return }
        if (allowClose) {
            saveGeometry()
        } else if (app.modified) {
            close.accepted = false
            if (!closeUnsavedDialog.opened) closeUnsavedDialog.open()
        } else {
            saveGeometry()
        }
    }
    function showToast(text) { toastText.text = text; toast.opacity = 1; toastTimer.restart() }

    // ---- appearance: theme, per-theme adjustments, watermark ---------------------
    property int themeEdits: 0          // bumped whenever an adjustment is saved
    property bool showWatermark: true
    property real watermarkOpacity: 0.28
    property int watermarkSize: 170     // pixels across
    property bool glass: false          // see-through panels, with any colour theme
    property var glassSettings: ({})    // panelAlpha, controlAlpha, blur (see Theme.glassDefaults)
    property bool sharpPixels: false    // square pixels when zoomed far in (off = always smooth)
    readonly property var themeOverrides: loadOverrides(prefs.theme, themeEdits)

    function loadOverrides(themeName, edits) {
        try {
            var parsed = JSON.parse(String(prefs.value("appearance/custom_" + themeName, "{}")))
            return (parsed !== null && typeof parsed === "object" && !Array.isArray(parsed)) ? parsed : {}
        } catch (e) {
            return {}
        }
    }
    // Change one value of the current theme. An empty value removes the change.
    function setThemeValue(key, value) {
        var o = {}
        for (var k in themeOverrides) o[k] = themeOverrides[k]
        if (value === "" || value === undefined || value === null) delete o[key]
        else o[key] = value
        prefs.setValue("appearance/custom_" + prefs.theme, JSON.stringify(o))
        themeEdits++
    }
    function resetTheme() {
        prefs.setValue("appearance/custom_" + prefs.theme, "{}")
        themeEdits++
        showToast(qsTr("Theme restored."))
    }
    function setWatermark(show, strength, size) {
        showWatermark = show
        watermarkOpacity = Math.max(0.03, Math.min(0.6, strength))
        if (size !== undefined && !isNaN(size))
            watermarkSize = Math.max(60, Math.min(400, Math.round(size)))
        prefs.setValue("appearance/watermark", showWatermark)
        prefs.setValue("appearance/watermarkStrength", Math.round(watermarkOpacity * 100))
        prefs.setValue("appearance/watermarkSize", watermarkSize)
    }

    Binding { target: Theme; property: "name"; value: prefs.theme }
    Binding { target: Theme; property: "accentName"; value: prefs.accent }
    Binding { target: Theme; property: "overrides"; value: window.themeOverrides }
    Binding { target: Theme; property: "backdropSource"; value: canvas }
    Binding { target: Theme; property: "glass"; value: window.glass }
    Binding { target: Theme; property: "glassSettings"; value: window.glassSettings }

    function setGlass(on) {
        glass = on
        prefs.setValue("appearance/glass", glass)
    }
    // Change one glass value. An empty value puts it back to normal.
    function setGlassValue(key, value) {
        var o = {}
        for (var k in glassSettings) o[k] = glassSettings[k]
        if (value === "" || value === undefined || value === null) delete o[key]
        else o[key] = value
        glassSettings = o
        prefs.setValue("appearance/glassSettings", JSON.stringify(o))
    }
    function resetGlass() {
        glassSettings = ({})
        prefs.setValue("appearance/glassSettings", "{}")
    }
    function setSharpPixels(on) {
        sharpPixels = on
        prefs.setValue("canvas/sharpPixels", on)
    }
    function parseObject(text) {
        try {
            var parsed = JSON.parse(String(text))
            return (parsed !== null && typeof parsed === "object" && !Array.isArray(parsed)) ? parsed : {}
        } catch (e) {
            return {}
        }
    }
    // Up to 0.3.3 "Glass" and "Frost" were themes of their own. They are now the glass
    // switch on top of a colour theme; what the user had adjusted is carried over.
    function migrateGlassThemes() {
        var old = prefs.theme
        if (old !== "glass" && old !== "frost") return
        var custom = parseObject(prefs.value("appearance/custom_" + old, "{}"))
        var glassKeys = ["panelAlpha", "controlAlpha", "blur"]
        var carried = {}, rest = {}
        for (var k in custom) {
            if (glassKeys.indexOf(k) >= 0) carried[k] = custom[k]
            else rest[k] = custom[k]
        }
        var now = old === "glass" ? "midnight" : "chalk"
        if (Object.keys(rest).length > 0)
            prefs.setValue("appearance/custom_" + now, JSON.stringify(rest))
        prefs.setValue("appearance/glassSettings", JSON.stringify(carried))
        prefs.setValue("appearance/glass", true)
        prefs.theme = now
    }

    Component.onCompleted: {
        loadWorkspace()
        loadPanels()
        restoreGeometry()
        showClock = prefs.flag("general/showClock", true)
        clock24 = prefs.flag("general/clock24", false)
        updateClock()
        migrateGlassThemes()
        glass = prefs.flag("appearance/glass", false)
        glassSettings = parseObject(prefs.value("appearance/glassSettings", "{}"))
        sharpPixels = prefs.flag("canvas/sharpPixels", false)
        showWatermark = prefs.flag("appearance/watermark", true)
        var strength = parseInt(prefs.value("appearance/watermarkStrength", 28))
        watermarkOpacity = isNaN(strength) ? 0.28 : Math.max(0.03, Math.min(0.6, strength / 100))
        var markSize = parseInt(prefs.value("appearance/watermarkSize", 170))
        watermarkSize = isNaN(markSize) ? 170 : Math.max(60, Math.min(400, markSize))
        if (prefs.startFullScreen && !onAndroid)
            toggleFullScreen()
    }
    Connections {
        target: app
        function onMessage(text) { window.showToast(text) }
        function onOpenRasterStatusChanged() {
            if (app.openRasterLoading) {
                window.showToast(app.openRasterStatus)
                toastTimer.stop()
            } else if (app.openRasterStatus.length > 0) {
                window.showToast(app.openRasterStatus)
            }
        }
        function onExportRasterStatusChanged() {
            if (app.exportRasterStatus.length > 0) {
                window.showToast(app.exportRasterStatus)
                if (app.exportRasterBusy) toastTimer.stop()
            }
        }
        function onGreyscaleStatusChanged() {
            if (app.greyscaleStatus.length > 0) {
                window.showToast(app.greyscaleStatus)
                if (app.greyscaleBusy) toastTimer.stop()
            }
        }
    }
    Connections {
        target: prefs
        function onLayoutReset() {
            window.dualScreenMode = false
            window.dualScreenRestoreMaximized = false
            prefs.setValue("workspace/twoScreens", false)
            window.loadPanels()
            Qt.callLater(function() { referenceViewer.panelOpen = window.wideWorkspace })
            brushBody.prepareOpen()
            window.showToast(qsTr("Panel layout reset."))
        }
    }

    // ------------------------------------------------------------------ canvas
    CanvasView {
        id: canvas
        objectName: "canvas"
        anchors.fill: parent
        session: app
        focus: true
        sharpPixels: window.sharpPixels
        straightRulerEnabled: window.uiVisible && window.showStraightRuler
        straightRulerA: window.straightRulerA
        straightRulerB: window.straightRulerB
    }

    Item {
        id: adjustableGridOverlay
        objectName: "adjustableGridOverlay"
        anchors.fill: parent
        visible: window.gridPreviewActive
        z: 35
        onVisibleChanged: if (visible) { gridControlPanel.x = (width-gridControlPanel.width)/2; gridControlPanel.y = Math.max(0,height-gridControlPanel.height-48) }
        onWidthChanged: gridControlPanel.x = Math.max(0,Math.min(gridControlPanel.x,width-gridControlPanel.width))
        onHeightChanged: gridControlPanel.y = Math.max(0,Math.min(gridControlPanel.y,height-gridControlPanel.height))
        readonly property real halfExtent: Math.hypot(app.canvasWidth, app.canvasHeight) + Math.abs(window.gridPreviewWave) + window.gridPreviewLine + 8
        function transformed(u, v) {
            const a = window.gridPreviewAngle * Math.PI / 180
            const y = v + window.gridPreviewWave * Math.sin(2 * Math.PI * u / window.gridPreviewPeriod)
            return canvas.canvasToItem(Qt.point(app.canvasWidth/2 + Math.cos(a)*u - Math.sin(a)*y,
                                               app.canvasHeight/2 + Math.sin(a)*u + Math.cos(a)*y))
        }
        function redraw() { gridPreviewLines.requestPaint() }
        Connections { target: canvas; function onViewChanged() { adjustableGridOverlay.redraw() } }
        Connections {
            target: window
            function onGridPreviewAngleChanged() { adjustableGridOverlay.redraw() }
            function onGridPreviewWaveChanged() { adjustableGridOverlay.redraw() }
            function onGridPreviewPeriodChanged() { adjustableGridOverlay.redraw() }
            function onGridPreviewWidthChanged() { adjustableGridOverlay.redraw() }
            function onGridPreviewHeightChanged() { adjustableGridOverlay.redraw() }
            function onGridPreviewLineChanged() { adjustableGridOverlay.redraw() }
            function onGridPreviewActiveChanged() { adjustableGridOverlay.redraw() }
        }
        Canvas {
            id: gridPreviewLines; anchors.fill: parent
            onPaint: {
                const ctx = getContext("2d"); ctx.reset(); ctx.clearRect(0, 0, width, height)
                if (!window.gridPreviewActive) return
                const corners = [canvas.canvasToItem(Qt.point(0,0)), canvas.canvasToItem(Qt.point(app.canvasWidth,0)),
                                 canvas.canvasToItem(Qt.point(app.canvasWidth,app.canvasHeight)), canvas.canvasToItem(Qt.point(0,app.canvasHeight))]
                ctx.save(); ctx.beginPath(); ctx.moveTo(corners[0].x,corners[0].y)
                for (let i=1;i<corners.length;i++) ctx.lineTo(corners[i].x,corners[i].y)
                ctx.closePath(); ctx.clip(); ctx.strokeStyle = "#ff9d00"; ctx.lineWidth = Math.max(1, canvas.zoom * window.gridPreviewLine)
                const ext = adjustableGridOverlay.halfExtent
                const ny = Math.ceil(ext / window.gridPreviewHeight), nx = Math.ceil(ext / window.gridPreviewWidth)
                const rows = 2*ny+1
                const pieces = Math.max(1, Math.min(256, Math.floor(18000 / Math.max(1,rows))))
                ctx.beginPath()
                for (let r=-ny;r<=ny;r++) {
                    const v=r*window.gridPreviewHeight
                    let p=adjustableGridOverlay.transformed(-ext,v); ctx.moveTo(p.x,p.y)
                    for (let k=1;k<=pieces;k++) { p=adjustableGridOverlay.transformed(-ext+2*ext*k/pieces,v); ctx.lineTo(p.x,p.y) }
                }
                for (let c=-nx;c<=nx;c++) {
                    const u=c*window.gridPreviewWidth
                    const p=adjustableGridOverlay.transformed(u,-ext), q=adjustableGridOverlay.transformed(u,ext)
                    ctx.moveTo(p.x,p.y); ctx.lineTo(q.x,q.y)
                }
                ctx.stroke(); ctx.restore()
            }
        }
        Rectangle {
            id: rotateGridHandle; objectName: "gridRotateHandle"
            readonly property real distance: Math.min(app.canvasWidth*0.3, 150 / Math.max(0.01,canvas.zoom))
            readonly property point position: { let revision = canvas.viewRevision; return adjustableGridOverlay.transformed(distance, -window.gridPreviewWave * Math.sin(2*Math.PI*distance/window.gridPreviewPeriod)) }
            x: position.x-width/2; y: position.y-height/2
            width: 34; height: 34; radius: 17; color: "#292929"; border.color: "#ffb830"; border.width: 2
            Text { anchors.centerIn: parent; text: "↻"; font.pixelSize: 22; color: "white" }
            MouseArea {
                anchors.fill: parent; anchors.margins: -8; cursorShape: Qt.OpenHandCursor; preventStealing: true
                onPositionChanged: function(mouse) {
                    if (!pressed) return
                    const p = mapToItem(canvas, mouse.x, mouse.y)
                    const q = canvas.itemToCanvas(p)
                    window.gridPreviewAngle = Math.atan2(q.y-app.canvasHeight/2, q.x-app.canvasWidth/2) * 180 / Math.PI
                }
            }
        }
        Rectangle {
            id: gridControlPanel
            objectName: "liveGridControlPanel"
            x: (parent.width-width)/2; y: Math.max(0,parent.height-height-48)
            width: Math.min(gridGrip.wantedWidth, parent.width-20)
            height: Math.min(gridGrip.wantedHeight, parent.height-60)
            PopupResizeGrip {
                id: gridGrip; popup: gridControlPanel; parent: gridControlPanel
                key: "liveGrid"; centred: false
                defaultWidth: 520; defaultHeight: 300; minWidth: 375; minHeight: 135
            }
            radius: 5; color: "#222328"; border.color: "#ffb830"
            Rectangle {
                id: gridPanelTitle
                objectName: "liveGridPanelTitle"
                anchors.left: parent.left; anchors.right: parent.right; anchors.top: parent.top
                anchors.margins: 1; height: 25; color: "#33343a"; radius: 4
                Text { anchors.left: parent.left; anchors.leftMargin: 8; anchors.verticalCenter: parent.verticalCenter; text: qsTr("Grid controls — drag to move"); color: "white" }
                MouseArea {
                    anchors.fill: parent; cursorShape: Qt.SizeAllCursor; drag.target: gridControlPanel
                    drag.minimumX: 0; drag.maximumX: Math.max(0,adjustableGridOverlay.width-gridControlPanel.width)
                    drag.minimumY: 0; drag.maximumY: Math.max(0,adjustableGridOverlay.height-gridControlPanel.height)
                }
            }
            ScrollView {
                anchors.left: parent.left; anchors.right: parent.right; anchors.top: gridPanelTitle.bottom; anchors.bottom: parent.bottom
                anchors.margins: 6; clip: true; contentWidth: availableWidth
                Column {
                    width: gridControlPanel.width-30; spacing: 4
                    Row {
                        spacing: 8
                        Column { spacing: 1; Text { text: qsTr("Column width"); color: "white" } SpinBox { objectName: "liveGridColumns"; width: 110; from: 4; to: 2048; editable: true; value: window.gridPreviewWidth; onValueModified: window.gridPreviewWidth = value } }
                        Column { spacing: 1; Text { text: qsTr("Row height"); color: "white" } SpinBox { objectName: "liveGridRows"; width: 110; from: 4; to: 2048; editable: true; value: window.gridPreviewHeight; onValueModified: window.gridPreviewHeight = value } }
                        Column { spacing: 1; Text { text: qsTr("Line width"); color: "white" } SpinBox { objectName: "liveGridLine"; width: 105; from: 1; to: Math.min(32, Math.floor(Math.min(window.gridPreviewWidth,window.gridPreviewHeight)/2)); editable: true; value: window.gridPreviewLine; onValueModified: window.gridPreviewLine = value; onValueChanged: if (value !== window.gridPreviewLine) window.gridPreviewLine = value } }
                    }
                    Row {
                        spacing: 5
                        Text { text: qsTr("Wave"); width: 72; color: "white"; anchors.verticalCenter: parent.verticalCenter }
                        Slider { objectName: "gridWaveSlider"; width: Math.min(200,window.width-260); from: -128; to: 128; value: window.gridPreviewWave; onMoved: window.gridPreviewWave = value }
                        Text { text: Math.round(window.gridPreviewWave); color: "white"; anchors.verticalCenter: parent.verticalCenter }
                    }
                    Row {
                        spacing: 5
                        Text { text: qsTr("Wave size"); width: 72; color: "white"; anchors.verticalCenter: parent.verticalCenter }
                        Slider { objectName: "gridWaveSizeSlider"; width: Math.min(200,window.width-260); from: 32; to: 1024; value: window.gridPreviewPeriod; onMoved: window.gridPreviewPeriod = value }
                        Text { text: Math.round(window.gridPreviewPeriod); color: "white"; anchors.verticalCenter: parent.verticalCenter }
                    }
                    Row {
                        spacing: 8
                        Text { text: qsTr("Area"); color: "white"; anchors.verticalCenter: parent.verticalCenter }
                        ComboBox {
                            objectName: "liveGridArea"; width: 180; model: [qsTr("Whole canvas"), qsTr("Selected area")]
                            onActivated: function(index) {
                                if (index === 1 && !app.selectionActive) {
                                    currentIndex = 0; window.gridPreviewSelection = false
                                    window.showToast(qsTr("Select an area first."))
                                } else window.gridPreviewSelection = index === 1
                            }
                        }
                        Text { text: qsTr("Drag ↻ to rotate"); color: "white"; anchors.verticalCenter: parent.verticalCenter }
                    }
                    Text { visible: window.gridPreviewSelection; text: qsTr("Applied inside your selection"); color: "white" }
                    Row {
                        spacing: 8
                        Button { objectName: "cancelGridPreview"; text: qsTr("Cancel"); onClicked: window.gridPreviewActive = false }
                        Button {
                            objectName: "applyGridPreview"; text: qsTr("Apply")
                            onClicked: {
                                if (app.gridPreviewToken() !== window.gridPreviewToken) {
                                    window.gridPreviewActive = false
                                    window.showToast(qsTr("The picture changed. Open the grid again."))
                                } else if (app.createAdjustableGrid(window.gridPreviewWidth, window.gridPreviewHeight, window.gridPreviewLine,
                                           window.gridPreviewAngle, window.gridPreviewWave, window.gridPreviewPeriod,
                                           window.gridPreviewColour, window.gridPreviewSelection)) window.gridPreviewActive = false
                            }
                        }
                    }
                }
            }
        }
    }
    Item {
        id: straightRuler
        objectName: "straightRuler"
        anchors.fill: parent
        visible: window.uiVisible && window.showStraightRuler
        readonly property point a: { let revision = canvas.viewRevision; return canvas.canvasToItem(window.straightRulerA) }
        readonly property point b: { let revision = canvas.viewRevision; return canvas.canvasToItem(window.straightRulerB) }
        Rectangle {
            x: straightRuler.a.x; y: straightRuler.a.y - height / 2
            width: Math.hypot(straightRuler.b.x - straightRuler.a.x, straightRuler.b.y - straightRuler.a.y)
            height: 3; color: "#ffb830"; transformOrigin: Item.Left
            rotation: Math.atan2(straightRuler.b.y - straightRuler.a.y, straightRuler.b.x - straightRuler.a.x) * 180 / Math.PI
        }
        Repeater {
            model: 2
            delegate: Rectangle {
                required property int index
                objectName: "straightRulerHandle_" + index
                readonly property point where: index === 0 ? straightRuler.a : straightRuler.b
                x: where.x - width / 2; y: where.y - height / 2
                width: 24; height: 24; radius: 12
                color: "#303030"; border.color: "#ffb830"; border.width: 2
                Text { anchors.centerIn: parent; text: "↔"; color: "white" }
                MouseArea {
                    anchors.fill: parent; anchors.margins: -6
                    cursorShape: Qt.SizeAllCursor; preventStealing: true
                    onPositionChanged: (mouse) => {
                        if (!pressed) return
                        const p = mapToItem(canvas, mouse.x, mouse.y)
                        const c = canvas.itemToCanvas(p)
                        if (parent.index === 0) window.straightRulerA = c
                        else window.straightRulerB = c
                    }
                }
            }
        }
    }

    // brush outline that follows the pointer
    Rectangle {
        id: brushRing
        readonly property real d: app.brushSize * canvas.zoom
        visible: prefs.showBrushOutline && canvas.cursorVisible && window.drawingTool && d >= 5
        x: canvas.cursorPos.x - d / 2
        y: canvas.cursorPos.y - d / 2
        width: d
        height: d
        radius: d / 2
        color: "transparent"
        border.color: Qt.rgba(0, 0, 0, 0.55)
        border.width: 1
        Rectangle {
            anchors.fill: parent
            anchors.margins: 1
            radius: width / 2
            color: "transparent"
            border.color: Qt.rgba(1, 1, 1, 0.8)
            border.width: 1
        }
    }

    Item {
        id: cloneSourceMarker
        objectName: "cloneSourceMarker"
        readonly property point sourcePos: canvas.canvasToItem(app.cloneSource)
        visible: app.brushes[app.brushIndex] && app.brushes[app.brushIndex].kind === "clone"
                 && app.cloneHasSource && app.cloneShowSourceMarker
        enabled: false
        x: sourcePos.x - 10
        y: sourcePos.y - 10
        width: 20
        height: 20
        Rectangle { anchors.centerIn: parent; width: 14; height: 14; radius: 7; color: "transparent"; border.color: "#ffcf56"; border.width: 2 }
        Rectangle { anchors.centerIn: parent; width: 3; height: 3; radius: 1.5; color: "#ffcf56" }
    }

    // faded SarkCore Systems logo, bottom-right. Part of the window only: it is never
    // saved into pictures, and it takes no input, so you can paint straight through it.
    Image {
        id: watermark
        objectName: "watermark"
        visible: window.showWatermark
        enabled: false
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.rightMargin: 10
        anchors.bottomMargin: 8
        // never more than 45% of the window, so it stays a corner mark on small screens
        width: Math.round(Math.max(48, Math.min(window.watermarkSize, window.width * 0.45, window.height * 0.45)))
        height: width
        source: "qrc:/qml/logo/sarkcore-logo.png"
        sourceSize.width: 640
        sourceSize.height: 640
        fillMode: Image.PreserveAspectFit
        smooth: true
        mipmap: true
        asynchronous: false
        opacity: window.watermarkOpacity
    }

    PlacementOverlay { canvas: canvas }

    Item {
        id: meshOverlay
        objectName: "meshOverlay"
        anchors.fill: parent
        visible: window.uiVisible && app.placing && app.meshTransforming
        readonly property var pointData: app.meshPoints
        readonly property int pointSide: Math.round(Math.sqrt(pointData.length))
        Canvas {
            id: meshLines
            anchors.fill: parent
            onPaint: {
                const ctx = getContext("2d")
                ctx.clearRect(0, 0, width, height)
                const pts = meshOverlay.pointData
                const side = meshOverlay.pointSide
                if (side < 4 || pts.length !== side * side) return
                ctx.strokeStyle = "#ffb830"; ctx.lineWidth = 1.5
                for (let row = 0; row < side; ++row) {
                    ctx.beginPath()
                    for (let col = 0; col < side; ++col) {
                        const p = canvas.canvasToItem(pts[row * side + col])
                        if (col === 0) ctx.moveTo(p.x, p.y); else ctx.lineTo(p.x, p.y)
                    }
                    ctx.stroke()
                }
                for (let col = 0; col < side; ++col) {
                    ctx.beginPath()
                    for (let row = 0; row < side; ++row) {
                        const p = canvas.canvasToItem(pts[row * side + col])
                        if (row === 0) ctx.moveTo(p.x, p.y); else ctx.lineTo(p.x, p.y)
                    }
                    ctx.stroke()
                }
            }
            Connections { target: app; function onPlacementChanged() { meshLines.requestPaint() } }
            Connections { target: canvas; function onViewChanged() { meshLines.requestPaint() } }
            onVisibleChanged: if (visible) requestPaint()
        }
        Repeater {
            model: app.placing && app.meshTransforming ? meshOverlay.pointSide * meshOverlay.pointSide : 0
            delegate: Rectangle {
                id: meshHandle
                required property int index
                objectName: "meshHandle_" + index
                readonly property point screenPoint: { let revision = canvas.viewRevision; return canvas.canvasToItem(meshOverlay.pointData[index]) }
                x: screenPoint.x - width / 2; y: screenPoint.y - height / 2
                width: Math.max(5, Math.min(18, app.canvasWidth * canvas.zoom / Math.max(1, meshOverlay.pointSide - 1) * 0.45))
                height: width; radius: width / 2
                color: "#303030"; border.color: "#ffb830"; border.width: 2
                MouseArea {
                    anchors.fill: parent; anchors.margins: meshOverlay.pointSide > 12 ? 0 : -5
                    cursorShape: Qt.SizeAllCursor; preventStealing: true
                    onPositionChanged: (mouse) => {
                        if (!pressed) return
                        const p = mapToItem(canvas, mouse.x, mouse.y)
                        const c = canvas.itemToCanvas(p)
                        app.moveMeshPoint(meshHandle.index, c.x, c.y)
                    }
                }
            }
        }
    }

    // perspective guides, and a handle on each vanishing point
    // GPU lines; painted lines on the software renderer, which cannot draw custom geometry
    GuideOverlay {
        objectName: "guideOverlay"
        anchors.fill: parent
        clip: true
        canvas: canvas
        session: app
        visible: (app.guideMode > 0 || app.radial > 0) && GraphicsInfo.api !== GraphicsInfo.Software
    }
    GuideOverlayPainted {
        objectName: "guideOverlayPainted"
        anchors.fill: parent
        canvas: canvas
        session: app
        visible: (app.guideMode > 0 || app.radial > 0) && GraphicsInfo.api === GraphicsInfo.Software
    }
    // The centre of radial symmetry: a pin to drag anywhere on the picture, and a padlock
    // beside it so it cannot be knocked out of place.
    Item {
        id: radialPin
        objectName: "radialPin"
        visible: window.uiVisible && app.radial > 0
        readonly property var where: {
            var dependsOn = [canvas.zoom, canvas.viewRotation, canvas.viewOffset, app.radialCenter]
            return canvas.canvasToItem(app.radialCenter)
        }
        x: where.x - 16
        y: where.y - 16
        width: 32
        height: 32
        z: 4
        Rectangle {
            anchors.fill: parent
            radius: width / 2
            color: Qt.rgba(0, 0, 0, 0.4)
            border.width: 2
            border.color: app.radialLocked ? "#9aa3ad" : "#1677ff"
            Icon { anchors.centerIn: parent; name: "pin"; size: 18; tint: "#ffffff" }
        }
        MouseArea {
            objectName: "radialPinArea"
            anchors.fill: parent
            anchors.margins: -6
            enabled: !app.radialLocked
            cursorShape: app.radialLocked ? Qt.ForbiddenCursor : Qt.SizeAllCursor
            preventStealing: true
            property point grab
            onPressed: (mouse) => {
                var p = mapToItem(window.contentItem, mouse.x, mouse.y)
                grab = Qt.point(radialPin.where.x - p.x, radialPin.where.y - p.y)
            }
            onPositionChanged: (mouse) => {
                if (!pressed) return
                var p = mapToItem(window.contentItem, mouse.x, mouse.y)
                app.radialCenter = canvas.itemToCanvas(Qt.point(p.x + grab.x, p.y + grab.y))
            }
            onDoubleClicked: app.resetRadialCenter()
        }
        IconButton {
            objectName: "radialLockButton"
            x: parent.width + 4
            y: (parent.height - height) / 2
            width: 26; height: 26; iconSize: 14
            icon: app.radialLocked ? "lock" : "unlock"
            checked: app.radialLocked
            tip: app.radialLocked ? qsTr("The centre is locked. Click to let it move again.")
                                  : qsTr("Lock the centre so it cannot be moved by accident")
            onClicked: app.radialLocked = !app.radialLocked
            Rectangle { z: -1; anchors.fill: parent; radius: Theme.radius; color: Qt.rgba(0, 0, 0, 0.45) }
        }
    }

    Repeater {
        model: app.guideMode
        delegate: Item {
            id: vpHandle
            required property int index
            objectName: "vanishingPoint_" + index
            visible: window.uiVisible
            readonly property var where: {
                var dependsOn = [canvas.zoom, canvas.viewRotation, canvas.viewOffset, app.guidePoints]
                return canvas.canvasToItem(app.guidePoints[index])
            }
            // a point far off the window is shown at the window's edge, as an arrow towards it
            readonly property real cx: Math.max(14, Math.min(window.width - 14, where.x))
            readonly property real cy: Math.max(14, Math.min(window.height - 14, where.y))
            readonly property bool offscreen: cx !== where.x || cy !== where.y
            x: cx - 14
            y: cy - 14
            width: 28
            height: 28
            z: 4
            Rectangle {
                anchors.fill: parent
                radius: width / 2
                color: Qt.rgba(0, 0, 0, 0.35)
                border.width: 2
                border.color: ["#28aaff", "#f050c8", "#46c86e"][vpHandle.index]
                Text {
                    anchors.centerIn: parent
                    text: vpHandle.offscreen ? "→" : (vpHandle.index + 1)
                    rotation: vpHandle.offscreen ? Math.atan2(vpHandle.where.y - vpHandle.cy, vpHandle.where.x - vpHandle.cx) * 180 / Math.PI : 0
                    color: "#ffffff"
                    font.pixelSize: 13
                    font.weight: Font.Bold
                }
            }
            MouseArea {
                anchors.fill: parent
                anchors.margins: -6
                enabled: !app.guideLocked
                cursorShape: app.guideLocked ? Qt.ForbiddenCursor : Qt.SizeAllCursor
                preventStealing: true
                property point grab
                onPressed: (mouse) => { grab = Qt.point(vpHandle.where.x - mapToItem(window.contentItem, mouse.x, mouse.y).x,
                                                        vpHandle.where.y - mapToItem(window.contentItem, mouse.x, mouse.y).y) }
                onPositionChanged: (mouse) => {
                    if (!pressed) return
                    var p = mapToItem(window.contentItem, mouse.x, mouse.y)
                    var c = canvas.itemToCanvas(Qt.point(p.x + grab.x, p.y + grab.y))
                    app.setGuidePoint(vpHandle.index, c.x, c.y)
                }
            }
        }
    }

    RulerOverlay {
        objectName: "rulerOverlay"
        anchors.fill: parent
        drawingCanvas: canvas
        topInset: 0
        leftInset: 0
        visible: window.uiVisible && window.showRulers
    }

    // ------------------------------------------------------------------ chrome
    Item {
        id: chrome
        anchors.fill: parent
        visible: window.uiVisible

        // options for the current tool, tucked under (or above) the toolbar
        Panel {
            id: optionsBar
            backdrop: true
            backdropX: x
            backdropY: y
            objectName: "optionsBar"
            visible: app.placing || app.tool === Session.Fill || app.tool === Session.Move || app.steadyLevel > 0
                     || app.radial > 0 || app.guideMode > 0 || app.predictive > 0 || app.editingMask
                     || app.tool === Session.SelectRectangle || app.tool === Session.SelectLasso || app.selectionActive
            x: Math.round(Math.max(8, Math.min(parent.width - width - 8, topBar.x + (topBar.width - width) / 2)))
            y: topBar.y > parent.height / 2 ? topBar.y - height - 6 : topBar.y + topBar.height + 6
            height: 46
            width: optionsRow.width + 24
            Row {
                id: optionsRow
                anchors.centerIn: parent
                spacing: 18

                // ---- an image is being placed (or a layer resized) ----
                DSlider {
                    objectName: "placeSize"
                    visible: app.placing && !app.meshTransforming
                    width: 150
                    label: qsTr("Size")
                    logScale: true
                    from: 2; to: 800; value: app.placementScale * 100
                    valueText: Math.round(app.placementScale * 100) + "%"
                    onMoved: (v) => app.setPlacement(app.placementCenter.x, app.placementCenter.y, v / 100, app.placementRotation)
                }
                DSlider {
                    objectName: "placeAngle"
                    visible: app.placing && !app.meshTransforming
                    width: 150
                    label: qsTr("Rotation")
                    from: -180; to: 180; value: app.placementRotation
                    valueText: Math.round(app.placementRotation) + "\u00b0"
                    onMoved: (v) => app.setPlacement(app.placementCenter.x, app.placementCenter.y, app.placementScale, Math.round(v))
                }
                DSlider {
                    objectName: "placeOpacity"
                    visible: app.placing && !app.meshTransforming
                    width: 130
                    label: qsTr("Opacity")
                    from: 0; to: 1; value: app.activeLayerOpacity
                    onMoved: (v) => app.setActiveLayerOpacity(v)
                }
                Row {
                    visible: app.placing && !app.meshTransforming
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: 2
                    IconButton { icon: "fit"; tip: qsTr("Fit inside the picture"); onClicked: app.fitPlacement() }
                    IconButton { icon: "reset"; tip: qsTr("Original size, no rotation"); onClicked: app.resetPlacement() }
                    IconButton { icon: "symx"; tip: qsTr("Flip left / right"); onClicked: app.flipPlacement(true) }
                    IconButton { icon: "symy"; tip: qsTr("Flip top / bottom"); onClicked: app.flipPlacement(false) }
                }
                Row {
                    visible: app.placing
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: 6
                    TextButton { objectName: "placeCancel"; text: qsTr("Cancel"); onClicked: app.cancelPlacement() }
                    TextButton { objectName: "placeCommit"; text: app.meshTransforming ? qsTr("Done") : qsTr("Place"); primary: true; onClicked: app.commitPlacement() }
                }

                // ---- move tool ----
                TextButton {
                    objectName: "transformLayerButton"
                    visible: !app.placing && app.tool === Session.Move
                    anchors.verticalCenter: parent.verticalCenter
                    text: qsTr("Resize or rotate this layer  (Ctrl+T)")
                    onClicked: app.transformActiveLayer()
                }
                TextButton {
                    objectName: "meshTransformButton"
                    visible: !app.placing && app.tool === Session.Move
                    anchors.verticalCenter: parent.verticalCenter
                    text: qsTr("Mesh transform")
                    onClicked: app.startMeshTransform(meshDensitySelector.value)
                }
                Row {
                    visible: !app.placing && app.tool === Session.Move
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: 4
                    Text { anchors.verticalCenter: parent.verticalCenter; text: qsTr("Points per side"); color: Theme.text }
                    SpinBox { id: meshDensitySelector; objectName: "meshDensitySelector"; from: 4; to: 31; value: 4; editable: true; width: 110 }
                    Text { anchors.verticalCenter: parent.verticalCenter; text: qsTr("%1 points").arg(meshDensitySelector.value * meshDensitySelector.value); color: Theme.textDim }
                }
                TextButton {
                    visible: !app.placing && app.tool === Session.Move
                    anchors.verticalCenter: parent.verticalCenter
                    text: qsTr("Add an image\u2026")
                    onClicked: importDialog.open()
                }

                DSlider {
                    visible: !app.placing && app.tool === Session.Fill
                    width: 170
                    label: qsTr("Fill tolerance")
                    from: 0; to: 255; value: app.fillTolerance
                    valueText: app.fillTolerance
                    onMoved: (v) => app.fillTolerance = Math.round(v)
                }
                Toggle {
                    visible: !app.placing && app.tool === Session.Fill
                    anchors.verticalCenter: parent.verticalCenter
                    label: qsTr("Read all layers")
                    checked: app.fillSampleAll
                    onToggled: (c) => app.fillSampleAll = c
                }
                Row {
                    visible: !app.placing && (app.tool === Session.SelectRectangle || app.tool === Session.SelectLasso || app.selectionActive)
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: 6
                    TextButton { objectName: "selectionAll"; text: qsTr("Select all"); onClicked: app.selectAll() }
                    TextButton { objectName: "selectionInvert"; text: qsTr("Invert"); onClicked: app.invertSelection() }
                    TextButton { objectName: "selectionDeselect"; text: qsTr("Deselect"); enabled: app.selectionActive; onClicked: app.deselectSelection() }
                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        text: qsTr("Document %1 MiB").arg(Math.round(app.documentMemoryBytes / 1048576))
                        color: Theme.textDim
                        font.pixelSize: Theme.fontSmall
                    }
                }
                // ---- painting on a layer mask ----
                Rectangle {
                    visible: !app.placing && app.editingMask
                    anchors.verticalCenter: parent.verticalCenter
                    width: maskNote.implicitWidth + 16
                    height: 26
                    radius: Theme.radius
                    color: Theme.accentSoft
                    border.color: Theme.accentLine
                    Text {
                        id: maskNote
                        anchors.centerIn: parent
                        text: qsTr("Painting the mask: brush hides, eraser shows")
                        color: Theme.text
                        font.pixelSize: Theme.fontSmall
                    }
                }
                TextButton {
                    visible: !app.placing && app.editingMask
                    anchors.verticalCenter: parent.verticalCenter
                    text: qsTr("Back to the layer")
                    onClicked: app.editingMask = false
                }

                // ---- radial symmetry ----
                DSlider {
                    objectName: "radialCount"
                    visible: !app.placing && app.radial > 0
                    width: 140
                    label: qsTr("Radial copies")
                    from: 2; to: 16; value: app.radial
                    valueText: app.radial
                    onMoved: (v) => app.radial = Math.round(v)
                }
                Toggle {
                    objectName: "radialMirrorToggle"
                    visible: !app.placing && app.radial > 0
                    anchors.verticalCenter: parent.verticalCenter
                    label: qsTr("Mirrored")
                    checked: app.radialMirror
                    onToggled: (c) => app.radialMirror = c
                }
                Toggle {
                    objectName: "radialLockToggle"
                    visible: !app.placing && app.radial > 0
                    anchors.verticalCenter: parent.verticalCenter
                    label: qsTr("Lock centre")
                    checked: app.radialLocked
                    onToggled: (c) => app.radialLocked = c
                }
                TextButton {
                    objectName: "radialMiddleButton"
                    visible: !app.placing && app.radial > 0
                    enabled: !app.radialLocked
                    anchors.verticalCenter: parent.verticalCenter
                    text: qsTr("Centre in the middle")
                    onClicked: app.resetRadialCenter()
                }

                // ---- perspective guides ----
                Row {
                    visible: !app.placing && app.guideMode > 0
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: 4
                    Text { anchors.verticalCenter: parent.verticalCenter; text: qsTr("Perspective"); color: Theme.textDim; font.pixelSize: Theme.fontSmall; rightPadding: 4 }
                    Repeater {
                        model: [1, 2, 3]
                        delegate: TextButton {
                            required property int modelData
                            objectName: "guideMode_" + modelData
                            text: qsTr("%1-point").arg(modelData)
                            primary: app.guideMode === modelData
                            onClicked: app.guideMode = modelData
                        }
                    }
                }
                Toggle {
                    objectName: "guideLockToggle"
                    visible: !app.placing && app.guideMode > 0
                    anchors.verticalCenter: parent.verticalCenter
                    label: qsTr("Lock guides")
                    checked: app.guideLocked
                    onToggled: (c) => app.guideLocked = c
                }
                Toggle {
                    objectName: "guideSnapToggle"
                    visible: !app.placing && app.guideMode > 0
                    anchors.verticalCenter: parent.verticalCenter
                    label: qsTr("Snap strokes to the guides")
                    checked: app.guideSnap
                    onToggled: (c) => app.guideSnap = c
                }
                ResetButton {
                    objectName: "guidesReset"
                    visible: !app.placing && app.guideMode > 0
                    anchors.verticalCenter: parent.verticalCenter
                    tip: qsTr("Put the vanishing points back")
                    what: qsTr("the vanishing points")
                    onConfirmed: app.resetGuides()
                }

                // ---- Predictive Stroke ----
                DSlider {
                    objectName: "predictiveLevel"
                    visible: !app.placing && app.predictive > 0
                    width: 150
                    label: qsTr("Predictive Stroke")
                    from: 1; to: 3; value: app.predictive
                    valueText: [qsTr("strict"), qsTr("normal"), qsTr("relaxed")][app.predictive - 1] || ""
                    onMoved: (v) => app.predictive = Math.round(v)
                }

                DSlider {
                    visible: !app.placing && app.steadyLevel > 0
                    width: 170
                    label: qsTr("Steady Stroke")
                    from: 1; to: 10; value: app.steadyLevel
                    valueText: app.steadyLevel
                    onMoved: (v) => app.steadyLevel = Math.max(1, Math.round(v))
                }
            }
        }

        FloatingPanel {
            id: brushPanel
            objectName: "brushPalette"
            panelId: "brushes"
            snapGroup: "workspace"
            title: qsTr("Brushes")
            resizable: true
            shown: window.showBrushes
            detachable: !window.onAndroid
            hostWindow: window
            chromeVisible: window.uiVisible
            minimumWidth: 206
            minimumBodyHeight: 180
            defaultWidth: 206
            defaultOffX: 8
            defaultOffY: 70
            bodyHeight: Math.min(brushBody.implicitHeight, roomH - 90)
            onShownChanged: if (shown) { collapsed = false; brushBody.prepareOpen() }
            onCloseRequested: window.togglePanel("brushes")
            BrushPalette { id: brushBody; objectName: "brushBody"; anchors.fill: parent; onLibraryRequested: libraryDialog.open() }
        }

        FloatingPanel {
            id: colorPanel
            objectName: "colorPanel"
            panelId: "color"
            snapGroup: "workspace"
            title: qsTr("Colour")
            shown: window.showColor
            detachable: !window.onAndroid
            hostWindow: window
            chromeVisible: window.uiVisible
            minimumWidth: 212
            defaultWidth: 212
            defaultRight: true
            defaultOffX: 8
            defaultOffY: window.wideWorkspace ? Math.max(72, Math.min(320, Math.round(chrome.height * 0.30))) : 58
            opaqueBody: true
            // Colour scrolls when a taller workspace would cover the default Layers position.
            readonly property real stackRoom: window.height - defaultOffY - 8 - 2 * Theme.headerHeight
                                               - layerBody.fixedHeight - 48
            readonly property real colourRoom: colourWorkspace.enabled && !detached && window.showLayers && !layerPanel.detached
                                               ? Math.min(roomH - Theme.headerHeight - 16, stackRoom)
                                               : roomH - Theme.headerHeight - 16
            bodyHeight: Math.min(colorBody.implicitHeight, Math.max(120, colourRoom))
            onCloseRequested: window.togglePanel("color")
            ColorPanel {
                id: colorBody
                anchors.fill: parent
                onImportReference: paletteImageDialog.open()
                onOpenReference: referenceImageDialog.open()
            }
        }

        FloatingPanel {
            id: layerPanel
            objectName: "layerPanel"
            panelId: "layers"
            snapGroup: "workspace"
            title: qsTr("Layers")
            resizable: true
            shown: window.showLayers
            detachable: !window.onAndroid
            hostWindow: window
            chromeVisible: window.uiVisible
            defaultWidth: 240
            minimumBodyHeight: layerBody.fixedHeight + 48
            defaultRight: true
            defaultOffX: window.wideWorkspace ? colorPanel.width + 16 : 8
            defaultOffY: window.wideWorkspace ? colorPanel.defaultOffY
                                             : colorPanel.defaultOffY + 8 + (colorPanel.userHeight || (Theme.headerHeight + colorPanel.bodyHeight))
            bodyHeight: layerBody.implicitHeight
            onCloseRequested: window.togglePanel("layers")
            LayerPanel {
                id: layerBody
                anchors.fill: parent
                onAddImageRequested: importDialog.open()
                // room left under the panel's fixed controls (buttons, blend, opacity, background row)
                maxListHeight: Math.max(48, layerPanel.roomH - layerBody.fixedHeight - Theme.headerHeight - 8 - (layerPanel.detached || layerPanel.alignBottom ? 50 : layerPanel.offY))
                fillHeight: layerPanel.userHeight > 0 ? layerPanel.height - Theme.headerHeight : 0
            }
        }

        ReferenceViewer {
            id: referenceViewer
            property bool referenceReady: false
            snapGroup: "workspace"
            defaultOffX: brushPanel.width + 16
            defaultOffY: brushPanel.defaultOffY
            detachable: !window.onAndroid
            hostWindow: window
            chromeVisible: window.uiVisible
            onChooseImage: referenceImageDialog.open()
            Component.onCompleted: Qt.callLater(function() {
                referenceViewer.panelOpen = prefs.flag("panels/referenceOpen", window.wideWorkspace)
                referenceViewer.referenceReady = true
            })
            onPanelOpenChanged: if (referenceReady) prefs.setValue("panels/referenceOpen", panelOpen)
        }

        // pucks and marking menus: one movable cluster, dragged by the grip on top
        Movable {
            id: toolCluster
            objectName: "toolCluster"
            z: 10
            panelId: "tools"
            snapGroup: "workspace"
            visible: window.showTools
            defaultRight: window.wideWorkspace
            defaultOffX: window.wideWorkspace ? layerPanel.width + colorPanel.width + 40 : 252
            defaultBottom: !window.wideWorkspace
            defaultOffY: window.wideWorkspace ? Math.max(70, Math.round(chrome.height * 0.31)) : 14
            width: clusterColumn.width
            height: clusterColumn.height

            Column {
                id: clusterColumn
                spacing: Theme.showLabels ? 20 : 8   // room for the labels under the pucks
                bottomPadding: Theme.showLabels ? 16 : 0

                Rectangle {
                    anchors.horizontalCenter: parent.horizontalCenter
                    width: 46
                    height: 16
                    radius: Theme.radius
                    color: Theme.panelFill
                    border.color: toolCluster.dragging ? Theme.accentLine : Theme.stroke
                    Icon { anchors.centerIn: parent; name: "grip"; size: 14; rotation: 90; tint: Theme.textDim }
                    DragHandle { objectName: "tools_title"; anchors.fill: parent; mover: toolCluster }
                }
                Row {
                    spacing: 8
                    z: 5
                    anchors.horizontalCenter: parent.horizontalCenter
                    RadialMenu {
                        objectName: "brushMenu"
                        PuckLabel { text: qsTr("Brushes") }
                        icon: "brush"
                        entries: app.kit.map(function(i) { return app.brushes[i].name })
                        current: app.kit.indexOf(app.brushIndex)
                        onChosen: (index) => { app.brushIndex = app.kit[index]; app.tool = Session.Brush }
                        onTapped: window.togglePanel("brushes")
                    }
                    RadialMenu {
                        objectName: "toolMenu"
                        PuckLabel { text: qsTr("Tools") }
                        icon: "move"
                        entries: [qsTr("Brush"), qsTr("Fill"), qsTr("Picker"), qsTr("Line"), qsTr("Rectangle"), qsTr("Oval"), qsTr("Mesh"), qsTr("Pan"), qsTr("Rectangle select"), qsTr("Lasso select")]
                        current: app.tool
                        onChosen: (index) => app.tool = index
                    }
                }
                BrushPuck { anchors.horizontalCenter: parent.horizontalCenter; zoom: canvas.zoom; PuckLabel { objectName: "brushPuckLabel"; text: qsTr("Size  ·  opacity") } }
                ColorPuck { anchors.horizontalCenter: parent.horizontalCenter; onTapped: window.togglePanel("color"); PuckLabel { text: qsTr("Colour") } }
            }
        }

        TopBar {
            id: topBar
            objectName: "topBar"
            canvas: canvas
            showBrushes: window.showBrushes
            showColor: window.showColor
            showLayers: window.showLayers
            referencePanelOpen: referenceViewer.panelOpen
            fullScreen: window.fullScreen
            showWindowControls: Qt.platform.os === "windows" || Qt.platform.os === "osx"
            dualScreenMode: window.dualScreenMode
            onMenuRequested: menu.open()
            onToggleBrushes: window.togglePanel("brushes")
            onToggleColor: window.togglePanel("color")
            onToggleLayers: window.togglePanel("layers")
            onToggleFullScreen: window.toggleFullScreen()
            onSettingsRequested: settingsDialog.open()
            onMinimizeRequested: window.showMinimized()
            onDualScreenRequested: window.toggleDualScreenMode()
            onExitRequested: window.close()
            onAddImageRequested: importDialog.open()
            onGalleryRequested: galleryDialog.open()
            onLibraryRequested: libraryDialog.open()
            onReferenceRequested: referenceViewer.panelOpen = !referenceViewer.panelOpen
            onTurnRequested: window.setWorkspace("toolbarVertical", !Theme.toolbarVertical)
            showClock: window.showClock
            clockText: window.clockText

            MenuPopup {
                id: menu
                showRulers: window.showRulers
                x: !Theme.toolbarVertical ? 0 : (topBar.x > chrome.width / 2 ? -width - 6 : topBar.width + 6)
                y: Theme.toolbarVertical ? 0 : (topBar.y > chrome.height / 2 ? -height - 6 : topBar.height + 6)
                fullScreen: window.fullScreen
                onChosen: (action) => window.runMenu(action)
            }
        }

        // status read-out
        Panel {
            objectName: "statusPanel"
            solid: true
            backdrop: false
            color: Theme.panel
            backdropX: x
            backdropY: y
            anchors.bottom: parent.bottom
            anchors.bottomMargin: 8
            anchors.horizontalCenter: parent.horizontalCenter
            height: 30
            width: statusRow.width + 10
            Row {
                id: statusRow
                anchors.centerIn: parent
                spacing: 4
                IconButton { width: 26; height: 26; iconSize: 15; icon: "zoomout"; tip: qsTr("Zoom out"); onClicked: canvas.zoomBy(1 / 1.25) }
                Text {
                    objectName: "statusText"
                    anchors.verticalCenter: parent.verticalCenter
                    color: Theme.text
                    font.pixelSize: Theme.fontSmall
                    text: app.canvasWidth + " × " + app.canvasHeight + "    " + Math.round(canvas.pixelZoom * 100) + "%"
                          + (Math.abs(canvas.viewRotation) > 0.05 ? "    " + Math.round(canvas.viewRotation) + "°" : "")
                          + (canvas.stylusSeen ? "    " + qsTr("pen %1%").arg(Math.round(canvas.lastPressure * 100)) : "")
                }
                IconButton { width: 26; height: 26; iconSize: 15; icon: "zoomin"; tip: qsTr("Zoom in"); onClicked: canvas.zoomBy(1.25) }
            }
        }
    }

    // shown only while the interface is hidden
    Panel {
        visible: !window.uiVisible
        anchors.top: parent.top
        anchors.right: parent.right
        anchors.margins: 8
        width: Theme.button + 4
        height: Theme.button + 4
        opacity: 0.8
        IconButton { anchors.centerIn: parent; icon: "panels"; tip: qsTr("Show the interface  (Tab)"); onClicked: window.uiVisible = true }
    }

    // ------------------------------------------------------------------ toast
    Rectangle {
        id: toast
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 50
        width: Math.min(parent.width - 32, toastText.implicitWidth + ((app.openRasterLoading || app.exportRasterBusy || app.greyscaleBusy) ? cancelOpenRasterButton.implicitWidth + 52 : 28))
        height: 40
        radius: Theme.radius
        color: Theme.dark ? "#f0f1f3" : "#23272d"
        opacity: 0
        visible: opacity > 0
        Behavior on opacity { NumberAnimation { duration: 160 } }
        Row {
            anchors.fill: parent
            anchors.margins: 10
            spacing: 10
            Text {
                id: toastText
                width: Math.max(80, toast.width - (cancelOpenRasterButton.visible ? cancelOpenRasterButton.implicitWidth + 30 : 20))
                anchors.verticalCenter: parent.verticalCenter
                color: Theme.dark ? "#16181c" : "#f3f4f6"
                font.pixelSize: Theme.fontNormal
                elide: Text.ElideRight
                maximumLineCount: 1
            }
            TextButton {
                id: cancelOpenRasterButton
                objectName: "cancelOpenRasterButton"
                visible: app.openRasterLoading || app.exportRasterBusy || app.greyscaleBusy
                anchors.verticalCenter: parent.verticalCenter
                text: qsTr("Cancel")
                onClicked: { if (app.openRasterLoading) app.cancelOpenRaster(); else if (app.exportRasterBusy) app.cancelOpenRasterExport(); else app.cancelGreyscale() }
            }
        }
        Timer { id: toastTimer; interval: 2600; onTriggered: toast.opacity = 0 }
    }

    // ------------------------------------------------------------- screen colour picker
    // While picking, every screen is covered by a still picture of itself, with a magnifier
    // under the pointer. Click takes the colour; Esc or a right-click cancels.
    Instantiator {
        model: screenPicker.active ? screenPicker.screenCount : 0
        delegate: Window {
            id: pickWin
            required property int index
            objectName: "screenPickWindow_" + index
            readonly property rect area: screenPicker.screenRect(index)
            flags: Qt.FramelessWindowHint | Qt.WindowStaysOnTopHint | Qt.Tool
            x: area.x; y: area.y; width: area.width; height: area.height
            color: "black"
            visible: screenPicker.active // hidden at once when done, before it is taken down
            Component.onCompleted: requestActivate()
            property color under: "transparent"
            function finish(take) {
                if (take && under.a > 0) { app.color = under; app.noteColorUsed(); window.showToast(qsTr("Colour picked: %1").arg(app.colorHex)) }
                screenPicker.finish()
            }
            Image {
                id: shotImage
                anchors.fill: parent
                source: screenPicker.active ? "image://screengrab/" + pickWin.index + "/" + screenPicker.revision : ""
                smooth: false
                cache: false
            }
            MouseArea {
                id: pickArea
                objectName: "screenPickArea_" + pickWin.index
                anchors.fill: parent
                hoverEnabled: true
                acceptedButtons: Qt.LeftButton | Qt.RightButton
                cursorShape: Qt.CrossCursor
                onPositionChanged: (mouse) => pickWin.under = screenPicker.colorAt(pickWin.area.x + mouse.x, pickWin.area.y + mouse.y)
                onClicked: (mouse) => {
                    pickWin.under = screenPicker.colorAt(pickWin.area.x + mouse.x, pickWin.area.y + mouse.y)
                    pickWin.finish(mouse.button === Qt.LeftButton)
                }
            }
            Shortcut { sequence: "Escape"; onActivated: pickWin.finish(false) }
            // the magnifier: the pixels round the pointer, 8 times larger, with the colour below
            Item {
                visible: pickArea.containsMouse
                readonly property real zoom: 8
                x: Math.min(pickWin.width - width - 4, pickArea.mouseX + 24)
                y: Math.min(pickWin.height - height - 4, pickArea.mouseY + 24)
                width: 136
                height: 166
                Rectangle {
                    width: 136; height: 136
                    radius: Theme.radius
                    color: "black"
                    border.width: 2
                    border.color: "white"
                    Image { // 17 x 17 pixels round the pointer, each 8 times larger
                        x: 2; y: 2; width: 132; height: 132
                        smooth: false
                        cache: false
                        source: screenPicker.active && pickArea.containsMouse
                                ? "image://screengrab/loupe/" + Math.round(pickWin.area.x + pickArea.mouseX) + "/"
                                  + Math.round(pickWin.area.y + pickArea.mouseY) + "/" + screenPicker.revision : ""
                    }
                    Rectangle { x: 64; y: 64; width: 8; height: 8; color: "transparent"; border.color: "white"; border.width: 1 }
                }
                Rectangle {
                    y: 142
                    anchors.horizontalCenter: parent.horizontalCenter
                    width: readout.implicitWidth + 30
                    height: 24
                    radius: Theme.radius
                    color: Theme.panel
                    border.color: Theme.stroke
                    Rectangle { x: 5; anchors.verticalCenter: parent.verticalCenter; width: 14; height: 14; radius: 3; color: pickWin.under; border.color: Theme.stroke }
                    Text {
                        id: readout
                        x: 24
                        anchors.verticalCenter: parent.verticalCenter
                        text: pickWin.under.a > 0 ? pickWin.under.toString().toUpperCase() : ""
                        color: Theme.text
                        font.pixelSize: Theme.fontSmall
                        font.family: "monospace"
                    }
                }
            }
            Rectangle {
                anchors.horizontalCenter: parent.horizontalCenter
                y: 24
                width: hint.implicitWidth + 28
                height: 32
                radius: Theme.radius
                color: Theme.panel
                border.color: Theme.accentLine
                Text {
                    id: hint
                    anchors.centerIn: parent
                    text: qsTr("Click the colour you want, anywhere.   Esc cancels.")
                    color: Theme.text
                    font.pixelSize: Theme.fontNormal
                }
            }
        }
    }

    // ------------------------------------------------------------------ dialogs
    Popup {
        id: gridPatchDialog
        objectName: "gridPatchDialog"
        anchors.centerIn: parent
        modal: true; focus: true
        width: Math.min(gridPatchGrip.wantedWidth, window.width - 24)
        height: Math.min(gridPatchGrip.wantedHeight, window.height - 24)
        PopupResizeGrip {
            id: gridPatchGrip; popup: gridPatchDialog; key: "gridPatch"
            defaultWidth: 430; defaultHeight: 600; minWidth: 405; minHeight: 320
        }
        padding: 14
        background: Panel { solid: true }
        Overlay.modal: Rectangle { color: Qt.rgba(0, 0, 0, 0.55) }
        property color firstColour: "#e6846b"
        property color secondColour: "#6b9ed8"
        property color outlineColour: "#202020"
        property int choosingColour: 0
        ColorDialog {
            id: patchColourDialog
            title: qsTr("Choose a pattern colour")
            onAccepted: {
                if (gridPatchDialog.choosingColour === 0) gridPatchDialog.firstColour = selectedColor
                else if (gridPatchDialog.choosingColour === 1) gridPatchDialog.secondColour = selectedColor
                else gridPatchDialog.outlineColour = selectedColor
            }
        }
        contentItem: ScrollView {
            clip: true
            contentWidth: availableWidth
            Column {
                width: gridPatchDialog.width - 44
                spacing: 9
                Text { text: qsTr("Paint grid or patchwork"); color: Theme.text; font.pixelSize: 20; font.bold: true }
                Text { text: qsTr("Pattern"); color: Theme.text }
                ComboBox {
                    id: patchStyle; objectName: "patchStyle"; width: parent.width
                    model: [qsTr("Grid lines"), qsTr("Rectangular patches"), qsTr("Triangles — fit together"), qsTr("Hexagons — fit together"), qsTr("Polygons — spaced")]
                }
                Text { text: qsTr("Area"); color: Theme.text }
                ComboBox { id: patchArea; objectName: "patchArea"; width: parent.width; model: [qsTr("Whole canvas"), qsTr("Selected area")] }
                Text { text: qsTr("Select an area first using the selection tool."); visible: patchArea.currentIndex === 1; color: Theme.textDim; wrapMode: Text.WordWrap; width: parent.width }
                Row {
                    spacing: 10
                    Column { spacing: 4; Text { text: qsTr("Width (pixels)"); color: Theme.text } SpinBox { id: patchWidth; objectName: "patchWidth"; from: 4; to: 2048; value: 64; editable: true } }
                    Column { spacing: 4; Text { text: qsTr("Height (pixels)"); color: Theme.text } SpinBox { id: patchHeight; from: 4; to: 2048; value: 64; editable: true; enabled: patchStyle.currentIndex !== 3 } }
                }
                Row {
                    spacing: 10
                    Column { spacing: 4; Text { text: qsTr("Outline width"); color: Theme.text } SpinBox { id: patchLine; from: 0; to: 32; value: 1; editable: true } }
                    Column { spacing: 4; visible: patchStyle.currentIndex === 4; Text { text: qsTr("Sides"); color: Theme.text } SpinBox { id: patchSides; objectName: "patchSides"; from: 3; to: 12; value: 5; editable: true } }
                }
                Row {
                    Column { spacing: 4; visible: patchStyle.currentIndex === 4; Text { text: qsTr("Gap"); color: Theme.text } SpinBox { id: patchGap; from: 0; to: 64; value: 4; editable: true } }
                }
                CheckBox { id: checkerReverse; objectName: "checkerReverse"; text: qsTr("Select the other checks") }
                Button {
                    objectName: "selectCheckerCells"; text: qsTr("Select checks for hand painting")
                    onClicked: {
                        if (app.createCheckerSelection(patchWidth.value, patchHeight.value, checkerReverse.checked, patchArea.currentIndex === 1))
                            gridPatchDialog.close()
                    }
                }
                Text { text: qsTr("Colours"); color: Theme.text }
                Row {
                    spacing: 8
                    Button { text: qsTr("First"); onClicked: { gridPatchDialog.choosingColour = 0; patchColourDialog.selectedColor = gridPatchDialog.firstColour; patchColourDialog.open() } }
                    Rectangle { width: 28; height: 28; color: gridPatchDialog.firstColour; border.color: "white" }
                    Button { text: qsTr("Second"); onClicked: { gridPatchDialog.choosingColour = 1; patchColourDialog.selectedColor = gridPatchDialog.secondColour; patchColourDialog.open() } }
                    Rectangle { width: 28; height: 28; color: gridPatchDialog.secondColour; border.color: "white" }
                    Button { text: qsTr("Outline"); onClicked: { gridPatchDialog.choosingColour = 2; patchColourDialog.selectedColor = gridPatchDialog.outlineColour; patchColourDialog.open() } }
                }
                Row {
                    spacing: 10
                    Button { text: qsTr("Cancel"); onClicked: gridPatchDialog.close() }
                    Button {
                        objectName: "applyGridPatch"; text: qsTr("Paint")
                        onClicked: {
                            if (app.createGridPatch(patchStyle.currentIndex, patchWidth.value,
                                    patchStyle.currentIndex === 3 ? patchWidth.value : patchHeight.value,
                                    patchLine.value, patchSides.value, patchGap.value,
                                    gridPatchDialog.firstColour, gridPatchDialog.secondColour,
                                    gridPatchDialog.outlineColour, patchArea.currentIndex === 1)) gridPatchDialog.close()
                        }
                    }
                }
            }
        }
    }
    Popup {
        id: plainGridDialog
        objectName: "plainGridDialog"
        anchors.centerIn: parent
        modal: true; focus: true
        width: Math.min(plainGridGrip.wantedWidth, window.width - 24)
        height: Math.min(plainGridGrip.wantedHeight, window.height - 24)
        PopupResizeGrip {
            id: plainGridGrip; popup: plainGridDialog; key: "plainGrid"
            defaultWidth: 420; defaultHeight: 440; minWidth: 390; minHeight: 280
        }
        padding: 16
        background: Panel { solid: true }
        Overlay.modal: Rectangle { color: Qt.rgba(0, 0, 0, 0.55) }
        contentItem: ScrollView {
            clip: true; contentWidth: availableWidth
            Column {
                width: plainGridDialog.width - 48
                spacing: 12
                Text { text: qsTr("Draw a grid"); color: Theme.text; font.pixelSize: 20; font.bold: true }
                Text {
                    width: parent.width; wrapMode: Text.WordWrap; color: Theme.text
                    text: qsTr("Draws lines in your current colour. The spaces stay unchanged for you to paint or fill.")
                }
                Text { text: qsTr("Where"); color: Theme.text }
                ComboBox { id: plainGridArea; objectName: "plainGridArea"; width: parent.width; model: [qsTr("Whole canvas"), qsTr("Selected area")] }
                Text { visible: plainGridArea.currentIndex === 1; width: parent.width; wrapMode: Text.WordWrap; color: Theme.textDim; text: qsTr("Select an area first with the selection tool.") }
                Row {
                    spacing: 10
                    Column { spacing: 4; Text { text: qsTr("Column width"); color: Theme.text } SpinBox { id: plainGridWidth; objectName: "plainGridWidth"; from: 4; to: 2048; value: 64; editable: true } }
                    Column { spacing: 4; Text { text: qsTr("Row height"); color: Theme.text } SpinBox { id: plainGridHeight; from: 4; to: 2048; value: 64; editable: true } }
                }
                Column { spacing: 4; Text { text: qsTr("Line width (pixels)"); color: Theme.text } SpinBox { id: plainGridLine; from: 1; to: 32; value: 1; editable: true } }
                Row {
                    spacing: 10
                    Button { text: qsTr("Cancel"); onClicked: plainGridDialog.close() }
                    Button {
                        objectName: "drawPlainGrid"; text: qsTr("Adjust grid")
                        onClicked: {
                            window.gridPreviewWidth = plainGridWidth.value
                            window.gridPreviewHeight = plainGridHeight.value
                            window.gridPreviewLine = plainGridLine.value
                            window.gridPreviewSelection = plainGridArea.currentIndex === 1
                            window.gridPreviewColour = app.color
                            window.gridPreviewAngle = 0
                            window.gridPreviewWave = 0
                            window.gridPreviewPeriod = 256
                            window.gridPreviewToken = app.gridPreviewToken()
                            window.gridPreviewActive = true
                            plainGridDialog.close()
                        }
                    }
                }
            }
        }
    }
    PaperWindow { id: paperWindow; transientParent: window }
    NewCanvasDialog {
        id: newDialog
        onPaperRequested: (sheet, dpi, horizontal) => paperWindow.start(sheet, dpi, horizontal)
        onCreateRequested: (width, height, background) => window.requestNewDocument(width, height, background)
    }
    Popup {
        id: closeUnsavedDialog
        modal: true
        focus: true
        anchors.centerIn: parent
        width: Math.min(430, parent ? parent.width - 24 : 430)
        padding: 16
        closePolicy: Popup.NoAutoClose
        background: Panel { solid: true }
        Overlay.modal: Rectangle { color: Qt.rgba(0, 0, 0, 0.55) }
        contentItem: Column {
            spacing: 16
            Text {
                objectName: "closeUnsavedDialog"
                width: parent.width
                text: window.pendingReplacement
                    ? (window.replacementKind === "new"
                        ? qsTr("This picture has unsaved changes. Save before creating a new picture?")
                        : qsTr("This picture has unsaved changes. Save before opening another picture?"))
                    : qsTr("This picture has unsaved changes. Save before closing Draw1?")
                color: Theme.text
                wrapMode: Text.WordWrap
                font.pixelSize: Theme.fontNormal
            }
            Row {
                width: parent.width
                spacing: 8
                layoutDirection: Qt.RightToLeft
                Button {
                    objectName: "closeCancelButton"
                    width: 92
                    text: qsTr("Cancel")
                    onClicked: window.pendingReplacement ? window.cancelPendingReplacement() : closeUnsavedDialog.close()
                }
                Button {
                    objectName: "closeDiscardButton"
                    width: 92
                    text: qsTr("Discard")
                    onClicked: window.discardAndReplace()
                }
                Button {
                    objectName: "closeSaveButton"
                    width: 92
                    text: qsTr("Save")
                    onClicked: window.saveAndReplace()
                }
            }
        }
    }
    GalleryDialog {
        id: galleryDialog
        onNewRequested: newDialog.open()
        onOpenRequested: openDialog.open()
    }
    BrushLibrary { id: libraryDialog }

    QuickColourWheel {
        id: quickColourWheel
        parent: window.contentItem
    }
    FileDialog {
        id: paletteImageDialog
        title: qsTr("Make swatches from a reference image")
        fileMode: FileDialog.OpenFile
        nameFilters: [qsTr("Reference images (*.png *.jpg *.jpeg *.bmp *.webp)")]
        onAccepted: colourWorkspace.importReference(selectedFile)
    }
    FileDialog {
        id: referenceImageDialog
        objectName: "referenceImageDialog"
        title: qsTr("Open reference image")
        fileMode: FileDialog.OpenFile
        nameFilters: [qsTr("Images (*.png *.jpg *.jpeg *.bmp *.webp *.gif *.tif *.tiff)")]
        onAccepted: referenceViewer.loadImage(selectedFile)
    }
    Connections {
        target: colourWorkspace
        function onMessage(message) { window.showToast(message) }
    }

    SettingsDialog {
        id: settingsDialog
        host: window
        showWatermark: window.showWatermark
        watermarkOpacity: window.watermarkOpacity
        watermarkSize: window.watermarkSize
        showClock: window.showClock
        clock24: window.clock24
        glass: window.glass
        sharpPixels: window.sharpPixels
        fullScreen: window.fullScreen
        showBrushes: window.showBrushes
        showColor: window.showColor
        showLayers: window.showLayers
        showTools: window.showTools
        onToggleFullScreen: window.toggleFullScreen()
        onTogglePanel: (which) => window.togglePanel(which)
        onAboutRequested: aboutDialog.open()
    }

    AboutDialog {
        id: aboutDialog
        onAboutToShow: graphics = canvas.graphicsApiName()
    }

    FileDialog {
        id: openDialog
        title: qsTr("Open a picture")
        fileMode: FileDialog.OpenFile
        nameFilters: [qsTr("Draw1 pictures, OpenRaster and images (*.draw1 *.ora *.png *.jpg *.jpeg *.bmp *.tif *.tiff *.gif)"), qsTr("All files (*)")]
        onAccepted: window.requestOpenFile(selectedFile)
    }
    FileDialog {
        id: saveDialog
        objectName: "saveDialog"
        title: qsTr("Save picture")
        fileMode: FileDialog.SaveFile
        defaultSuffix: "draw1"
        nameFilters: [qsTr("Draw1 picture with layers (*.draw1)")]
        currentFolder: "file:///" + app.galleryFolder.replace(/^\/+/, "")
        onAccepted: {
            const saved = app.saveFile(selectedFile)
            gallery.refresh()
            if (window.saveAfterReplacementAs) {
                window.saveAfterReplacementAs = false
                if (saved) window.continueWithPendingReplacement()
                else closeUnsavedDialog.open()
            }
            if (window.closeAfterSaveAs) {
                window.closeAfterSaveAs = false
                if (saved) window.finishClose()
                else closeUnsavedDialog.open()
            }
        }
        onRejected: {
            if (window.saveAfterReplacementAs) {
                window.saveAfterReplacementAs = false
                closeUnsavedDialog.open()
            }
            if (window.closeAfterSaveAs) {
                window.closeAfterSaveAs = false
                closeUnsavedDialog.open()
            }
        }
    }
    FileDialog {
        id: exportDialog
        title: qsTr("Export picture")
        fileMode: FileDialog.SaveFile
        defaultSuffix: selectedNameFilter.index === 1 ? "jpg" : (selectedNameFilter.index === 2 ? "bmp" : (selectedNameFilter.index === 3 ? "tiff" : (selectedNameFilter.index === 4 ? "pdf" : (selectedNameFilter.index === 5 ? "ora" : "png"))))
        nameFilters: [qsTr("PNG image (*.png)"), qsTr("JPEG image (*.jpg *.jpeg)"), qsTr("BMP image (*.bmp)"), qsTr("TIFF image (*.tif *.tiff)"), qsTr("PDF document (*.pdf)"), qsTr("OpenRaster layers (*.ora)")]
        onAccepted: {
            if (selectedNameFilter.index === 5 || String(selectedFile).toLowerCase().endsWith(".ora"))
                app.exportOpenRaster(selectedFile)
            else
                app.exportImage(selectedFile)
        }
    }
    FileDialog {
        id: pdfDialog
        title: qsTr("Export as PDF")
        fileMode: FileDialog.SaveFile
        defaultSuffix: "pdf"
        nameFilters: [qsTr("PDF document (*.pdf)")]
        onAccepted: app.exportImage(selectedFile)
    }
    FileDialog {
        id: importDialog
        title: qsTr("Add an image on a new layer")
        fileMode: FileDialog.OpenFile
        nameFilters: [qsTr("Images (*.png *.jpg *.jpeg *.bmp *.tif *.tiff *.gif)"), qsTr("All files (*)")]
        onAccepted: app.importLayer(selectedFile)
    }

    readonly property int editorShortcutContext: paperWindow.visible ? Qt.WindowShortcut : Qt.ApplicationShortcut
    // ------------------------------------------------------------------ keys
    // Application-wide, so they also work while a floating panel's own window is in front.
    // Plain key names on purpose: mixing them with StandardKey values registers the
    // same key twice on some systems, which Qt then treats as ambiguous and ignores.
    Shortcut { context: window.editorShortcutContext; sequence: "Ctrl+Z"; onActivated: app.undo() }
    Shortcut { context: window.editorShortcutContext; sequences: ["Ctrl+Y", "Ctrl+Shift+Z"]; onActivated: app.redo() }
    Shortcut { context: window.editorShortcutContext; sequence: "Ctrl+N"; onActivated: newDialog.open() }
    Shortcut { context: window.editorShortcutContext; sequence: "Ctrl+O"; onActivated: openDialog.open() }
    Shortcut { context: window.editorShortcutContext; sequence: "Ctrl+S"; onActivated: window.runMenu("save") }
    Shortcut { context: window.editorShortcutContext; sequence: "Ctrl+Shift+S"; onActivated: saveDialog.open() }
    Shortcut { context: window.editorShortcutContext; sequence: "Ctrl+Shift+R"; onActivated: window.toggleRulers() }
    Shortcut { context: window.editorShortcutContext; sequence: "Ctrl+Alt+R"; onActivated: window.toggleStraightRuler() }
    Shortcut { context: window.editorShortcutContext; sequence: "Ctrl+Shift+E"; onActivated: exportDialog.open() }
    Shortcut { context: window.editorShortcutContext; sequence: "Ctrl+,"; onActivated: settingsDialog.open() }
    Shortcut {
        objectName: "quickColourWheelShortcut"
        context: Qt.WindowShortcut
        sequence: "Shift+C"
        enabled: colourWorkspace.enabled && window.uiVisible
        onActivated: window.openQuickColourWheel()
    }
    // F11 belongs to the system on a Mac, where full screen is Control+Command+F
    Shortcut { context: window.editorShortcutContext; sequences: Qt.platform.os === "osx" ? ["Meta+Ctrl+F", "F11"] : ["F11"]; onActivated: window.toggleFullScreen() }
    Shortcut { objectName: "imageImportShortcut"; context: window.editorShortcutContext; sequence: "Ctrl+Shift+I"; onActivated: importDialog.open() }
    Shortcut { context: window.editorShortcutContext; sequence: "Ctrl+T"; onActivated: app.transformActiveLayer() }
    Shortcut { context: window.editorShortcutContext; sequence: "Ctrl+G"; onActivated: galleryDialog.open() }
    Shortcut { context: window.editorShortcutContext; sequence: "Shift+B"; onActivated: libraryDialog.open() }
    Shortcut { context: window.editorShortcutContext; sequence: "P"; onActivated: app.predictive = app.predictive > 0 ? 0 : 2 }
    Shortcut { context: window.editorShortcutContext; sequence: "Shift+X"; onActivated: app.radial = app.radial > 0 ? 0 : 6 }
    Shortcut { context: window.editorShortcutContext; sequence: "Shift+P"; onActivated: app.guideMode = app.guideMode > 0 ? 0 : 2 }
    Shortcut { context: window.editorShortcutContext; sequence: "Ctrl+V"; onActivated: app.pasteImage() }
    Shortcut { context: window.editorShortcutContext; sequences: ["Return", "Enter"]; enabled: app.placing; onActivated: app.commitPlacement() }
    Shortcut { context: window.editorShortcutContext; sequence: "Escape"; enabled: app.placing; onActivated: app.cancelPlacement() }
    Shortcut { context: window.editorShortcutContext; sequence: "F1"; onActivated: aboutDialog.open() }
    Shortcut { context: window.editorShortcutContext; sequence: "Ctrl+L"; onActivated: app.addLayer() }
    Shortcut { context: window.editorShortcutContext; sequence: "Ctrl+E"; onActivated: app.mergeLayerDown() }
    Shortcut { context: window.editorShortcutContext; sequence: "Ctrl+0"; onActivated: canvas.fitToView() }
    Shortcut { context: window.editorShortcutContext; sequence: "Ctrl+1"; onActivated: canvas.actualSize() }
    Shortcut { context: window.editorShortcutContext; sequences: ["Ctrl+=", "Ctrl++"]; onActivated: canvas.zoomBy(1.25) }
    Shortcut { context: window.editorShortcutContext; sequence: "Ctrl+-"; onActivated: canvas.zoomBy(1 / 1.25) }
    Shortcut { context: window.editorShortcutContext; sequence: "Delete"; onActivated: app.clearLayer() }
    Shortcut { context: window.editorShortcutContext; sequence: "Tab"; onActivated: window.uiVisible = !window.uiVisible }
    Shortcut { context: window.editorShortcutContext; sequence: "B"; onActivated: app.returnToBrush() }
    Shortcut { context: window.editorShortcutContext; sequence: "E"; onActivated: { app.selectEraser(); app.tool = Session.Brush } }
    Shortcut { context: window.editorShortcutContext; sequence: "G"; onActivated: app.tool = Session.Fill }
    Shortcut { context: window.editorShortcutContext; sequence: "I"; onActivated: app.tool = Session.Picker }
    Shortcut { context: window.editorShortcutContext; sequence: "L"; onActivated: app.tool = Session.Line }
    Shortcut { context: window.editorShortcutContext; sequence: "R"; onActivated: app.tool = Session.Rect }
    Shortcut { context: window.editorShortcutContext; sequence: "O"; onActivated: app.tool = Session.Ellipse }
    Shortcut { context: window.editorShortcutContext; sequence: "V"; onActivated: app.tool = Session.Move }
    Shortcut { context: window.editorShortcutContext; sequence: "H"; onActivated: app.tool = Session.Hand }
    Shortcut { context: window.editorShortcutContext; sequence: "Ctrl+A"; onActivated: app.selectAll() }
    Shortcut { objectName: "selectionInvertShortcut"; context: window.editorShortcutContext; sequence: "Ctrl+Alt+I"; onActivated: app.invertSelection() }
    Shortcut { context: window.editorShortcutContext; sequence: "Ctrl+D"; onActivated: app.deselectSelection() }
    Shortcut { context: window.editorShortcutContext; sequence: "X"; onActivated: app.symmetryX = !app.symmetryX }
    Shortcut { context: window.editorShortcutContext; sequence: "Y"; onActivated: app.symmetryY = !app.symmetryY }
    Shortcut { context: window.editorShortcutContext; sequence: "S"; onActivated: app.steadyLevel = app.steadyLevel > 0 ? 0 : 4 }
    Shortcut { context: window.editorShortcutContext; sequence: "["; onActivated: app.brushSize = app.brushSize / 1.15 }
    Shortcut { context: window.editorShortcutContext; sequence: "]"; onActivated: app.brushSize = Math.max(app.brushSize * 1.15, app.brushSize + 0.5) }
    Shortcut { context: window.editorShortcutContext; sequence: ","; onActivated: canvas.rotateBy(-15) }
    Shortcut { context: window.editorShortcutContext; sequence: "."; onActivated: canvas.rotateBy(15) }
    Shortcut { context: window.editorShortcutContext; sequence: "/"; onActivated: canvas.resetRotation() }

    // Frameless desktop windows still need an app-level move and resize affordance.
    // The 5 px top strip is separate from the toolbar's own drag grip.
    Item {
        id: windowChrome
        objectName: "windowChrome"
        anchors.fill: parent
        z: 100000
        visible: window.customWindowControls && !window.fullScreen && window.visibility !== Window.Maximized
        readonly property int edgeSize: 6
        MouseArea {
            objectName: "windowMoveStrip"
            x: 10; y: 0; width: Math.max(0, parent.width - 20); height: 5
            acceptedButtons: Qt.LeftButton
            cursorShape: Qt.SizeAllCursor
            onPressed: window.startSystemMove()
        }
        MouseArea {
            objectName: "windowResizeLeft"
            x: 0; y: windowChrome.edgeSize; width: windowChrome.edgeSize
            height: Math.max(0, parent.height - 2 * windowChrome.edgeSize)
            acceptedButtons: Qt.LeftButton; cursorShape: Qt.SizeHorCursor
            onPressed: window.startSystemResize(Qt.LeftEdge)
        }
        MouseArea {
            objectName: "windowResizeRight"
            x: parent.width - width; y: windowChrome.edgeSize; width: windowChrome.edgeSize
            height: Math.max(0, parent.height - 2 * windowChrome.edgeSize)
            acceptedButtons: Qt.LeftButton; cursorShape: Qt.SizeHorCursor
            onPressed: window.startSystemResize(Qt.RightEdge)
        }
        MouseArea {
            objectName: "windowResizeTopLeft"
            x: 0; y: 0; width: 10; height: windowChrome.edgeSize
            acceptedButtons: Qt.LeftButton; cursorShape: Qt.SizeFDiagCursor
            onPressed: window.startSystemResize(Qt.TopEdge | Qt.LeftEdge)
        }
        MouseArea {
            objectName: "windowResizeTopRight"
            x: parent.width - width; y: 0; width: 10; height: windowChrome.edgeSize
            acceptedButtons: Qt.LeftButton; cursorShape: Qt.SizeBDiagCursor
            onPressed: window.startSystemResize(Qt.TopEdge | Qt.RightEdge)
        }
        MouseArea {
            objectName: "windowResizeBottom"
            x: windowChrome.edgeSize; y: parent.height - height; width: Math.max(0, parent.width - 2 * windowChrome.edgeSize); height: windowChrome.edgeSize
            acceptedButtons: Qt.LeftButton; cursorShape: Qt.SizeVerCursor
            onPressed: window.startSystemResize(Qt.BottomEdge)
        }
        MouseArea {
            objectName: "windowResizeBottomLeft"
            x: 0; y: parent.height - height; width: windowChrome.edgeSize; height: windowChrome.edgeSize
            acceptedButtons: Qt.LeftButton; cursorShape: Qt.SizeBDiagCursor
            onPressed: window.startSystemResize(Qt.BottomEdge | Qt.LeftEdge)
        }
        MouseArea {
            objectName: "windowResizeBottomRight"
            x: parent.width - width; y: parent.height - height; width: windowChrome.edgeSize; height: windowChrome.edgeSize
            acceptedButtons: Qt.LeftButton; cursorShape: Qt.SizeFDiagCursor
            onPressed: window.startSystemResize(Qt.BottomEdge | Qt.RightEdge)
        }
    }
}
