// Draw1 - Copyright (c) 2025-2026 SarkCore Systems and Karl J. Fox.
// SPDX-License-Identifier: LicenseRef-Draw1-Free-Community-No-Resale
//
 
import QtQuick
import QtQuick.Controls
import Draw1 1.0

// The main toolbar. Drag it by the grip at its end. It lies flat (a row, top or bottom of
// the window) or stands upright (a column, left or right): Settings > General, or the
// turn button next to the grip.
Movable {
    id: root
    panelId: "toolbar"
    snapGroup: "workspace"
    defaultOffX: 8
    defaultOffY: 8

    property var canvas
    property bool showBrushes: true
    property bool showColor: true
    property bool showLayers: true
    property bool referencePanelOpen: false
    property bool fullScreen: false
    property bool dualScreenMode: false
    property bool showWindowControls: false
    property bool showClock: true
    property string clockText: ""
    readonly property bool vertical: Theme.toolbarVertical
    signal menuRequested()
    signal galleryRequested()
    signal libraryRequested()
    signal toggleBrushes()
    signal toggleColor()
    signal toggleLayers()
    signal toggleFullScreen()
    signal settingsRequested()
    signal minimizeRequested()
    signal dualScreenRequested()
    signal exitRequested()
    signal referenceRequested()
    signal addImageRequested()
    signal turnRequested()

    width: vertical ? row.width + 8 : Math.min(row.width + grip.width + 10, areaW - 16)
    height: vertical ? Math.min(row.height + grip.height + 10, areaH - 16) : row.height + 8

    // Strong, evenly sized group separators. The gap keeps button outlines clear.
    component Div: Item {
        width: root.vertical ? Theme.button : 26
        height: root.vertical ? 26 : Theme.button
        Rectangle {
            anchors.centerIn: parent
            width: root.vertical ? 32 : 3
            height: root.vertical ? 3 : 32
            radius: 1
            color: Theme.accent
        }
    }

    Panel {
        anchors.fill: parent
        backdrop: true
        backdropX: root.x
        backdropY: root.y
        lift: root.dragging ? 8 : 0
        border.color: root.dragging ? Theme.accentLine : Theme.stroke
    }

    Item {
        id: grip
        x: root.vertical ? (parent.width - width) / 2 : 2
        y: root.vertical ? 2 : 0
        // fixed sizes, not the bar's: the bar's size is worked out from these
        width: root.vertical ? Theme.button : 18
        height: root.vertical ? 16 : Theme.button + Theme.labelHeight + 8
        Icon { anchors.centerIn: parent; name: "grip"; size: 16; tint: Theme.textDim; opacity: 0.75; rotation: root.vertical ? 90 : 0 }
        DragHandle {
            id: gripHandle
            objectName: "toolbar_title"
            anchors.fill: parent
            mover: root
            onDoubleClicked: root.turnRequested() // stand it upright / lay it flat
        }
        ToolTip.visible: gripHandle.containsMouse && !gripHandle.pressed
        ToolTip.delay: 650
        ToolTip.text: root.vertical ? qsTr("Drag to move the toolbar. Double-click to lay it flat.")
                                    : qsTr("Drag to move the toolbar. Double-click to stand it upright.")
    }
    Flickable {
        id: flick
        objectName: "toolbarScroller"
        x: root.vertical ? 4 : grip.x + grip.width
        y: root.vertical ? grip.y + grip.height + 2 : (parent.height - height) / 2
        width: root.vertical ? row.width : parent.width - x - 4
        height: root.vertical ? parent.height - y - 4 : row.height
        contentWidth: row.width
        contentHeight: row.height
        clip: true
        flickableDirection: root.vertical ? Flickable.VerticalFlick : Flickable.HorizontalFlick
        boundsBehavior: Flickable.StopAtBounds

        Grid {
            id: row
            columns: root.vertical ? 1 : 64   // one column upright, otherwise one row
            spacing: 0
            horizontalItemAlignment: Grid.AlignHCenter
            verticalItemAlignment: Grid.AlignVCenter

            // Group 1 — Main tools
            IconButton { objectName: "menuButton"; label: qsTr("File"); icon: "menu"; tip: qsTr("File menu"); onClicked: root.menuRequested() }
            IconButton { objectName: "galleryButton"; label: qsTr("Gallery"); icon: "gallery"; tip: qsTr("Gallery  (Ctrl+G)"); onClicked: root.galleryRequested() }
            IconButton { objectName: "undoButton"; label: qsTr("Undo"); icon: "undo"; iconColor: Theme.danger; tip: qsTr("Undo  (Ctrl+Z)"); enabled: app.canUndo; onClicked: app.undo() }
            IconButton { objectName: "redoButton"; label: qsTr("Redo"); icon: "redo"; iconColor: Theme.danger; tip: qsTr("Redo  (Ctrl+Y)"); enabled: app.canRedo; onClicked: app.redo() }
            Div { objectName: "toolbarDividerHistory" }
            IconButton { objectName: "pickerButton"; label: qsTr("Picker"); icon: "picker"; tip: qsTr("Colour picker  (I, or hold Alt)"); checked: app.tool === Session.Picker; onClicked: app.tool = Session.Picker }
            IconButton {
                objectName: "eraserButton"; label: qsTr("Eraser"); icon: "eraser"; iconColor: Theme.danger; tip: qsTr("Eraser  (E)")
                checked: app.tool === Session.Brush && app.brushIsEraser
                onClicked: { if (!app.brushIsEraser) app.selectEraser(); app.tool = Session.Brush }
            }
            IconButton { objectName: "fillButton"; label: qsTr("Fill"); icon: "fill"; iconColor: Theme.danger; tip: qsTr("Flood fill  (G)"); checked: app.tool === Session.Fill; onClicked: app.tool = Session.Fill }
            Div { objectName: "toolbarDividerFill" }
            IconButton {
                objectName: "brushButton"; label: qsTr("Brush"); icon: "brush"; tip: qsTr("Brush  (B)")
                checked: app.tool === Session.Brush && !app.brushIsEraser
                onClicked: app.returnToBrush()
            }
            IconButton { objectName: "lineButton"; label: qsTr("Line"); icon: "line"; tip: qsTr("Line  (L)  -  Shift snaps the angle"); checked: app.tool === Session.Line; onClicked: app.tool = Session.Line }
            IconButton { objectName: "rectButton"; label: qsTr("Box"); icon: "rect"; tip: qsTr("Rectangle  (R)  -  Shift makes a square"); checked: app.tool === Session.Rect; onClicked: app.tool = Session.Rect }
            IconButton { objectName: "triangleButton"; label: qsTr("Triangle"); icon: "triangle"; tip: qsTr("Triangle  -  Shift constrains it to equal sides"); checked: app.tool === Session.Triangle; onClicked: app.tool = Session.Triangle }
            IconButton { objectName: "ellipseButton"; label: qsTr("Oval"); icon: "ellipse"; tip: qsTr("Oval  (O)  -  Shift makes a circle"); checked: app.tool === Session.Ellipse; onClicked: app.tool = Session.Ellipse }

            Div { objectName: "toolbarDivider1" }
            // Group 2 — Canvas and drawing controls
            IconButton { objectName: "moveButton"; label: qsTr("Mesh"); icon: "move"; tip: qsTr("Mesh and layer transforms  (V)"); checked: app.tool === Session.Move; onClicked: app.tool = Session.Move }
            IconButton { objectName: "panButton"; label: qsTr("Pan"); icon: "hand"; tip: qsTr("Pan canvas  (H, or hold Space)"); checked: app.tool === Session.Hand; onClicked: app.tool = Session.Hand }
            IconButton { objectName: "addImageButton"; label: qsTr("Image"); icon: "image"; tip: qsTr("Add an image on a new layer  (Ctrl+Shift+I)"); onClicked: root.addImageRequested() }
            IconButton { objectName: "referenceButton"; label: qsTr("Reference"); icon: "reference"; tip: qsTr("Show or hide reference panel"); checked: root.referencePanelOpen; onClicked: root.referenceRequested() }
            // the clock, in the middle of the toolbar: bright digits on a dark face, like a
            // bedside clock (Settings > General > Clock: colour, 24 hours, hide)
            Item {
                id: clock
                objectName: "clock"
                visible: root.showClock
                readonly property var look: Theme.clockColours[Theme.clockColour] || null
                readonly property color digits: look ? look.digits : Theme.text
                // upright toolbar: hours and minutes above, seconds (and AM / PM) below
                readonly property string upper: root.vertical ? root.clockText.substring(0, 5) : root.clockText
                readonly property string lower: root.vertical ? root.clockText.substring(6) : ""
                width: root.vertical ? Theme.button + 6 : clockLabel.implicitWidth + 20
                height: root.vertical ? 46 : Theme.button + Theme.labelHeight
                Rectangle {
                    objectName: "clockFace"
                    anchors.centerIn: parent
                    width: parent.width - 6
                    height: parent.height - 6
                    radius: Theme.radius
                    color: clock.look ? clock.look.face : Theme.field
                    border.color: clock.look ? Qt.rgba(clock.digits.r, clock.digits.g, clock.digits.b, 0.45) : Theme.stroke
                }
                Text { // soft glow behind the digits
                    visible: clock.look !== null && !root.vertical
                    anchors.centerIn: clockLabel
                    text: clockLabel.text
                    color: clock.look ? clock.look.glow : "transparent"
                    opacity: 0.35
                    font: clockLabel.font
                    scale: 1.04
                }
                Text {
                    id: clockLabel
                    objectName: "clockText"
                    anchors.centerIn: parent
                    anchors.verticalCenterOffset: root.vertical ? -7 : 0
                    text: clock.upper
                    color: clock.digits
                    font.pixelSize: root.vertical ? 12 : 16
                    font.family: "monospace"
                    font.weight: Font.Bold
                }
                Text {
                    visible: root.vertical
                    anchors.horizontalCenter: parent.horizontalCenter
                    anchors.top: clockLabel.bottom
                    text: clock.lower
                    color: clock.digits
                    font.pixelSize: 9
                    font.family: "monospace"
                    font.weight: Font.Bold
                }
            }
            IconButton { objectName: "mirrorXButton"; label: qsTr("Mirror X"); icon: "symx"; tip: qsTr("Mirror left / right  (X)"); checked: app.symmetryX; onClicked: app.symmetryX = !app.symmetryX }
            IconButton { objectName: "mirrorZButton"; label: qsTr("Mirror Z"); icon: "symy"; tip: qsTr("Mirror top / bottom  (Y)"); checked: app.symmetryY; onClicked: app.symmetryY = !app.symmetryY }
            IconButton { objectName: "radialButton"; label: qsTr("Radial"); icon: "radial"; tip: qsTr("Radial symmetry  (Shift+X)"); checked: app.radial > 0; onClicked: app.radial = app.radial > 0 ? 0 : 6 }
            IconButton { objectName: "guidesButton"; label: qsTr("Guides"); icon: "perspective"; tip: qsTr("Perspective guides  (Shift+P)"); checked: app.guideMode > 0; onClicked: app.guideMode = app.guideMode > 0 ? 0 : 2 }
            IconButton { objectName: "predictiveButton"; label: qsTr("Predict"); icon: "predictive"; tip: qsTr("Predictive Stroke: straight lines, circles and shapes come out clean  (P)"); checked: app.predictive > 0; onClicked: app.predictive = app.predictive > 0 ? 0 : 2 }
            IconButton { objectName: "steadyButton"; label: qsTr("Steady"); icon: "steady"; tip: qsTr("Steady Stroke  (S)"); checked: app.steadyLevel > 0; onClicked: app.steadyLevel = app.steadyLevel > 0 ? 0 : 4 }
            IconButton { objectName: "penModeButton"; label: qsTr("Pen"); icon: "pen"; tip: qsTr("Pen mode: fingers move the canvas instead of drawing"); checked: !app.fingerDraws; onClicked: app.fingerDraws = !app.fingerDraws }
            Div { objectName: "toolbarDivider2" }
            // Group 3 — Rotation
            IconButton { objectName: "turnLeftButton"; label: qsTr("Turn Left"); icon: "rotl"; tip: qsTr("Rotate view left  (,)"); onClicked: root.canvas.rotateBy(-15) }
            IconButton { objectName: "turnRightButton"; label: qsTr("Turn Right"); icon: "rotr"; tip: qsTr("Rotate view right  (.)"); onClicked: root.canvas.rotateBy(15) }
            Div { objectName: "toolbarDivider3" }
            // Group 4 — Resource panels
            IconButton { objectName: "libraryButton"; label: qsTr("Library"); icon: "library"; tip: qsTr("Brush library  (Shift+B)"); onClicked: root.libraryRequested() }
            IconButton { objectName: "brushesToggle"; label: qsTr("Brushes"); icon: "drop"; tip: qsTr("Brushes panel"); checked: root.showBrushes; onClicked: root.toggleBrushes() }
            IconButton { objectName: "colorToggle"; label: qsTr("Colour"); icon: "color"; tip: qsTr("Colour panel"); checked: root.showColor; onClicked: root.toggleColor() }
            IconButton { objectName: "layersToggle"; label: qsTr("Layers"); icon: "layers"; tip: qsTr("Layers panel"); checked: root.showLayers; onClicked: root.toggleLayers() }

            Div { objectName: "toolbarDivider4" }
            // Group 5 — Application and window controls
            IconButton { objectName: "settingsButton"; label: qsTr("Settings"); icon: "settings"; tip: qsTr("Settings  (Ctrl+,)"); onClicked: root.settingsRequested() }
            IconButton { objectName: "minimizeWindowButton"; visible: root.showWindowControls; label: qsTr("Minimise"); icon: "minimize"; tip: qsTr("Minimise window"); onClicked: root.minimizeRequested() }
            IconButton { objectName: "fitButton"; label: qsTr("Fit"); icon: "fit"; tip: qsTr("Fit to window  (Ctrl+0)"); onClicked: root.canvas.fitToView() }
            IconButton {
                objectName: "fullScreenButton"
                label: qsTr("Full")
                icon: root.fullScreen ? "windowed" : "fullscreen"
                tip: root.fullScreen ? qsTr("Leave full screen  (F11)") : qsTr("Full screen  (F11)")
                checked: root.fullScreen
                onClicked: root.toggleFullScreen()
            }
            IconButton { objectName: "exitWindowButton"; visible: root.showWindowControls; label: qsTr("Exit"); icon: "close"; tip: qsTr("Exit Draw1"); onClicked: root.exitRequested() }

            Div { objectName: "toolbarDivider5" }
            // Group 6 — Display controls
            IconButton {
                objectName: "dualScreenModeButton"
                visible: root.showWindowControls
                label: qsTr("Dual Monitor")
                icon: "screens"
                checked: root.dualScreenMode
                tip: root.dualScreenMode ? qsTr("Leave dual screen mode and bring panels back")
                                         : qsTr("Dual screen mode: move the panels to the other screen")
                onClicked: root.dualScreenRequested()
            }
        }
    }
}
