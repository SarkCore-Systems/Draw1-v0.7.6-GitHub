// Draw1 - Copyright (c) 2025-2026 SarkCore Systems and Karl J. Fox.
// SPDX-License-Identifier: LicenseRef-Draw1-Free-Community-No-Resale
//
 
import QtQuick
import QtQuick.Controls

Popup {
    id: root
    modal: true
    focus: true
    anchors.centerIn: parent
    width: Math.max(1, Math.min(grip.wantedWidth, grip.roomWidth))
    height: Math.max(1, Math.min(grip.wantedHeight, grip.roomHeight))
    PopupResizeGrip {
        id: grip; popup: root; key: "settings"
        defaultWidth: 610; defaultHeight: 640; minWidth: 560; minHeight: 390
        centred: true
    }
    padding: 0
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
    background: Panel { solid: true }
    // a light veil only, so appearance changes can be judged against the real workspace
    Overlay.modal: Rectangle { color: Qt.rgba(0, 0, 0, root.page === 1 ? 0.12 : 0.45) }

    property var host            // the main window: setThemeValue(), resetTheme(), setWatermark() ...
    property int page: 0         // 0 = General, 1 = Appearance
    property bool fullScreen: false
    property bool showBrushes: true
    property bool showColor: true
    property bool showLayers: true
    property bool showTools: true
    property bool showWatermark: true
    property real watermarkOpacity: 0.28
    property int watermarkSize: 170
    property bool glass: false
    property bool showClock: true
    property bool clock24: false
    property bool sharpPixels: false
    signal toggleFullScreen()
    signal togglePanel(string which)
    signal aboutRequested()

    component Section: Text {
        color: Theme.text
        font.pixelSize: Theme.fontNormal
        font.weight: Font.DemiBold
        topPadding: 4
    }
    component Rule: Rectangle { width: parent ? parent.width : 0; height: 1; color: Theme.stroke }
    component ThemeSlider: DSlider {
        property string key: ""
        property real scale: 1          // stored value = shown value / scale
        objectName: "slider_" + key
        width: (parent ? parent.width : 400) / 2 - 12
        value: Theme[key] * scale
        onMoved: (v) => root.host.setThemeValue(key, Math.round(v) / scale)
        // bold label when this value differs from the theme's own
        Rectangle { visible: Theme.has(parent.key); x: -8; y: 5; width: 4; height: 4; radius: 2; color: Theme.accent }
    }
    // one glass value (the same for every theme)
    component GlassSlider: DSlider {
        property string key: ""
        objectName: "glass_" + key
        width: (parent ? parent.width : 400) / 2 - 12
        value: (Theme.glassHas(key) ? Number(Theme.glassSettings[key]) : Theme.glassDefaults[key]) * 100
        onMoved: (v) => root.host.setGlassValue(key, Math.round(v) / 100)
        Rectangle { visible: Theme.glassHas(parent.key); x: -8; y: 5; width: 4; height: 4; radius: 2; color: Theme.accent }
    }
    component ThemeColor: ColorField {
        property string key: ""
        objectName: "color_" + key
        width: 234
        changed: Theme.has(key)
        onEdited: (hex) => root.host.setThemeValue(key, hex)
    }

    contentItem: Item {
        Item {
            id: titleBar
            width: parent.width
            height: 44
            Text {
                x: 16
                anchors.verticalCenter: parent.verticalCenter
                text: qsTr("Settings")
                color: Theme.text
                font.pixelSize: 15
                font.weight: Font.DemiBold
            }
            Row { // page tabs
                anchors.horizontalCenter: parent.horizontalCenter
                anchors.verticalCenter: parent.verticalCenter
                spacing: 4
                Repeater {
                    model: [qsTr("General"), qsTr("Appearance")]
                    delegate: Rectangle {
                        required property int index
                        required property string modelData
                        objectName: "settingsTab_" + index
                        width: tabLabel.implicitWidth + 26
                        height: 28
                        radius: Theme.radius
                        color: root.page === index ? Theme.accentSoft : (tabArea.containsMouse ? Theme.hover : "transparent")
                        border.width: root.page === index ? 1 : 0
                        border.color: Theme.accentLine
                        Text {
                            id: tabLabel
                            anchors.centerIn: parent
                            text: parent.modelData
                            color: root.page === parent.index ? Theme.text : Theme.textDim
                            font.pixelSize: Theme.fontNormal
                            font.weight: root.page === parent.index ? Font.DemiBold : Font.Normal
                        }
                        MouseArea { id: tabArea; anchors.fill: parent; hoverEnabled: true; onClicked: root.page = parent.index }
                    }
                }
            }
            IconButton {
                anchors.right: parent.right
                anchors.rightMargin: 6
                anchors.verticalCenter: parent.verticalCenter
                width: 28; height: 28; iconSize: 15
                icon: "close"
                onClicked: root.close()
            }
            Rule { anchors.bottom: parent.bottom }
        }

        // ------------------------------------------------------------ General
        Flickable {
            objectName: "generalFlick"
            visible: root.page === 0
            anchors.top: titleBar.bottom
            anchors.bottom: footer.top
            width: parent.width
            contentHeight: general.implicitHeight + 28
            clip: true
            boundsBehavior: Flickable.StopAtBounds

            Column {
                id: general
                x: 16
                y: 12
                width: parent.width - 32
                spacing: 10

                Section { text: qsTr("Window and panels") }
                Toggle { objectName: "setFullScreen"; label: qsTr("Full screen - hides the title bar and taskbar  (F11)"); checked: root.fullScreen; onToggled: root.toggleFullScreen() }
                Toggle { label: qsTr("Start Draw1 in full screen"); checked: prefs.startFullScreen; onToggled: (c) => prefs.startFullScreen = c }
                Flow {
                    width: parent.width
                    spacing: 18
                    Toggle { label: qsTr("Brushes"); checked: root.showBrushes; onToggled: root.togglePanel("brushes") }
                    Toggle { label: qsTr("Colour"); checked: root.showColor; onToggled: root.togglePanel("color") }
                    Toggle { label: qsTr("Layers"); checked: root.showLayers; onToggled: root.togglePanel("layers") }
                    Toggle { label: qsTr("Pucks"); checked: root.showTools; onToggled: root.togglePanel("tools") }
                }
                Toggle {
                    objectName: "toolbarVerticalToggle"
                    label: qsTr("Stand the toolbar upright - a column at the side of the window")
                    checked: Theme.toolbarVertical
                    onToggled: (c) => root.host.setWorkspace("toolbarVertical", c)
                }
                Toggle {
                    objectName: "labelsToggle"
                    label: qsTr("Show labels under the toolbar buttons and the pucks")
                    checked: Theme.showLabels
                    onToggled: (c) => root.host.setWorkspace("showLabels", c)
                }
                Row {
                    spacing: 10
                    ResetButton { objectName: "resetLayoutButton"; text: qsTr("Reset workspace layout"); what: qsTr("the panel layout (every panel, the toolbar and the pucks)"); onConfirmed: prefs.resetLayout() }
                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        text: qsTr("Drag a panel by its title bar. Double-click to fold it.")
                        color: Theme.textDim
                        font.pixelSize: Theme.fontSmall
                    }
                }

                Rule {}
                Toggle {
                    objectName: "customColourWorkspaceToggle"
                    label: qsTr("Custom colour workspace")
                    checked: colourWorkspace.enabled
                    activeFocusOnTab: true
                    Accessible.role: Accessible.CheckBox
                    Accessible.name: label
                    Accessible.checked: checked
                    Keys.onSpacePressed: colourWorkspace.enabled = !checked
                    onToggled: (enabled) => colourWorkspace.enabled = enabled
                }

                Rule {}
                Section { text: qsTr("Two screens") }
                Text {
                    objectName: "screensNote"
                    width: parent.width
                    wrapMode: Text.Wrap
                    text: Qt.application.screens.length > 1
                          ? qsTr("%1 screens are connected. Put the panels on the other screen so this one shows only the picture, or stretch Draw1 across all of them.").arg(Qt.application.screens.length)
                          : qsTr("Only one screen is connected. Connect a second screen to use these.")
                    color: Theme.textDim
                    font.pixelSize: Theme.fontSmall
                }
                Flow {
                    width: parent.width
                    spacing: 8
                    TextButton { objectName: "twoScreensButton"; text: qsTr("Panels on the other screen"); enabled: Qt.application.screens.length > 1; onClicked: root.host.useTwoScreens() }
                    TextButton { objectName: "stretchScreensButton"; text: qsTr("Stretch across all screens"); enabled: Qt.application.screens.length > 1; onClicked: root.host.stretchAcrossScreens() }
                    TextButton { objectName: "gatherPanelsButton"; text: qsTr("Bring the panels back"); onClicked: root.host.gatherPanels() }
                }

                Rule {}
                Section { text: qsTr("Clock") }
                Row {
                    spacing: 24
                    Toggle {
                        objectName: "clockToggle"
                        label: qsTr("Show the time on the toolbar")
                        checked: root.showClock
                        onToggled: (c) => root.host.setClock(c, root.clock24)
                    }
                    Toggle {
                        objectName: "clock24Toggle"
                        label: qsTr("24-hour clock")
                        checked: root.clock24
                        onToggled: (c) => root.host.setClock(root.showClock, c)
                    }
                }
                Row {
                    spacing: 8
                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        text: qsTr("Digits")
                        color: Theme.text
                        font.pixelSize: Theme.fontNormal
                    }
                    Repeater {
                        model: ["red", "blue", "green", "amber", "white", "theme"]
                        delegate: Rectangle {
                            required property string modelData
                            readonly property var look: Theme.clockColours[modelData] || null
                            objectName: "clockColour_" + modelData
                            width: 46
                            height: 26
                            radius: Theme.radius
                            color: look ? look.face : Theme.field
                            border.width: Theme.clockColour === modelData ? 2 : 1
                            border.color: Theme.clockColour === modelData ? Theme.accent : Theme.stroke
                            Text {
                                anchors.centerIn: parent
                                text: parent.modelData === "theme" ? qsTr("Plain") : "12:00"
                                color: parent.look ? parent.look.digits : Theme.text
                                font.pixelSize: 11
                                font.family: "monospace"
                                font.weight: Font.Bold
                            }
                            MouseArea { anchors.fill: parent; onClicked: root.host.setWorkspace("clockColour", parent.modelData) }
                        }
                    }
                }

                Rule {}
                Section { text: qsTr("Drawing") }
                Toggle { label: qsTr("Pen mode - fingers move the canvas, only the pen draws"); checked: !app.fingerDraws; onToggled: (c) => app.fingerDraws = !c }
                Toggle { label: qsTr("Show the brush outline under the pointer"); checked: prefs.showBrushOutline; onToggled: (c) => prefs.showBrushOutline = c }
                Toggle {
                    objectName: "sharpPixelsToggle"
                    label: qsTr("Square pixels when zoomed in past 400%  (off = always smooth)")
                    checked: root.sharpPixels
                    onToggled: (c) => root.host.setSharpPixels(c)
                }

                Rule {}
                Section { text: qsTr("Speed") }
                Toggle {
                    objectName: "glassStillToggle"
                    label: qsTr("Glass panels: keep the blurred picture behind them still while painting, panning or zooming (faster)")
                    checked: Theme.glassStill
                    onToggled: (c) => root.host.setWorkspace("glassStill", c)
                }
                Text {
                    width: parent.width
                    wrapMode: Text.Wrap
                    text: qsTr("Draw1 is drawing with: %1. On a slow computer, switch Glass panels off (Appearance) for the quickest response.").arg(root.host ? root.host.graphicsName() : "")
                    color: Theme.textDim
                    font.pixelSize: Theme.fontSmall
                }

                Rule {}
                Section { text: qsTr("Files") }
                Toggle { label: qsTr("Reopen my last picture when Draw1 starts"); checked: prefs.restoreSession; onToggled: (c) => prefs.restoreSession = c }
                Text {
                    width: parent.width
                    wrapMode: Text.WrapAnywhere
                    text: qsTr("Settings are stored in %1\n\nIf you open a picture from outside Draw1 while another has unsaved changes, the unsaved one is kept in %2").arg(prefs.filePath).arg(app.recoveredFolder())
                    color: Theme.textDim
                    font.pixelSize: Theme.fontSmall
                }

                Rule {}
                Section { text: qsTr("Scratch disk") }
                Text {
                    width: parent.width
                    wrapMode: Text.Wrap
                    text: Qt.platform.os === "windows"
                          ? qsTr("Older undo steps can use local scratch storage on C: and D:. Active canvas pixels stay in memory. Scratch is temporary and is not a recovery copy.")
                          : qsTr("Older undo steps use a local per-user scratch folder. Active canvas pixels stay in memory. Scratch is temporary and is not a recovery copy.")
                    color: Theme.textDim
                    font.pixelSize: Theme.fontSmall
                }
                Column {
                    width: parent.width
                    spacing: 6
                    TextField {
                        id: scratchRootOne
                        objectName: "scratchRootOne"
                        Accessible.name: qsTr("Primary scratch folder")
                        width: parent.width
                        placeholderText: qsTr("Primary scratch folder")
                        text: app.scratchRoots.length > 0 ? app.scratchRoots[0] : ""
                    }
                    TextField {
                        id: scratchRootTwo
                        objectName: "scratchRootTwo"
                        Accessible.name: qsTr("Secondary scratch folder")
                        visible: Qt.platform.os === "windows"
                        width: parent.width
                        placeholderText: qsTr("Secondary scratch folder on D:")
                        text: app.scratchRoots.length > 1 ? app.scratchRoots[1] : ""
                    }
                    Row {
                        spacing: 8
                        TextButton {
                            objectName: "applyScratchRootsButton"
                            text: qsTr("Apply scratch folders")
                            onClicked: {
                                var roots = [scratchRootOne.text.trim()]
                                if (Qt.platform.os === "windows" && scratchRootTwo.text.trim().length > 0)
                                    roots.push(scratchRootTwo.text.trim())
                                if (app.configureScratchRoots(roots))
                                    prefs.setValue("scratch/roots", roots)
                            }
                        }
                        TextButton {
                            objectName: "defaultScratchRootsButton"
                            text: qsTr("Use defaults")
                            onClicked: {
                                var roots = app.defaultScratchRoots()
                                if (app.configureScratchRoots(roots)) {
                                    prefs.setValue("scratch/roots", roots)
                                    scratchRootOne.text = roots.length > 0 ? roots[0] : ""
                                    scratchRootTwo.text = roots.length > 1 ? roots[1] : ""
                                }
                            }
                        }
                    }
                    Text {
                        width: parent.width
                        wrapMode: Text.Wrap
                        text: qsTr("%1 — %2 MB used").arg(app.scratchStatus).arg(Math.round(app.scratchBytes / 1048576))
                        color: Theme.textDim
                        font.pixelSize: Theme.fontSmall
                    }
                }
            }
        }

        // --------------------------------------------------------- Appearance
        Flickable {
            id: lookFlick
            objectName: "appearanceFlick"
            visible: root.page === 1
            anchors.top: titleBar.bottom
            anchors.bottom: footer.top
            width: parent.width
            contentHeight: look.implicitHeight + 28
            clip: true
            boundsBehavior: Flickable.StopAtBounds

            Column {
                id: look
                x: 16
                y: 12
                width: parent.width - 32
                spacing: 10

                Section { text: qsTr("Theme") }
                Flow {
                    width: parent.width
                    spacing: 6
                    Repeater {
                        model: Theme.themeOrder
                        delegate: Rectangle {
                            id: themeChip
                            required property string modelData
                            readonly property var spec: Theme.themes[modelData]
                            readonly property bool current: Theme.name === modelData
                            readonly property bool glass: Theme.glass   // the miniature shows glass when it is on
                            objectName: "theme_" + modelData
                            width: 76
                            height: 58
                            radius: Theme.radius
                            color: "transparent"
                            border.width: current ? 2 : 1
                            border.color: current ? Theme.accent : Theme.stroke
                            Rectangle { // miniature: workspace, a slice of picture, a panel
                                x: 4; y: 4
                                width: parent.width - 8
                                height: 30
                                radius: 2
                                color: themeChip.spec.workspace
                                clip: true
                                Rectangle { x: 14; y: 5; width: 50; height: 20; color: "#ffffff" }
                                Rectangle { x: 14; y: 13; width: 50; height: 6; color: "#e8a23c"; visible: themeChip.glass }
                                Rectangle {
                                    x: 4; y: 4; width: 26; height: 22; radius: 2
                                    color: themeChip.spec.panel
                                    opacity: themeChip.glass ? 0.62 : 1
                                    border.color: themeChip.spec.stroke
                                }
                                Rectangle { x: 8; y: 9; width: 14; height: 2; color: themeChip.spec.text }
                                Rectangle { x: 8; y: 14; width: 18; height: 2; color: themeChip.spec.textDim }
                                Rectangle { x: 8; y: 19; width: 10; height: 3; radius: 1; color: themeChip.spec.dark ? Theme.a.onDark : Theme.a.onLight }
                            }
                            Text {
                                anchors.horizontalCenter: parent.horizontalCenter
                                anchors.bottom: parent.bottom
                                anchors.bottomMargin: 5
                                text: themeChip.spec.label
                                color: themeChip.current ? Theme.text : Theme.textDim
                                font.pixelSize: Theme.fontSmall
                                font.weight: themeChip.current ? Font.DemiBold : Font.Normal
                            }
                            MouseArea { anchors.fill: parent; onClicked: prefs.theme = themeChip.modelData }
                        }
                    }
                }

                Section { text: qsTr("Accent colour") }
                Flow {
                    width: parent.width
                    spacing: 6
                    Repeater {
                        model: Theme.accentOrder
                        delegate: Rectangle {
                            id: accentChip
                            required property string modelData
                            readonly property var spec: Theme.accents[modelData]
                            readonly property bool current: Theme.accentName === modelData && !Theme.customAccent
                            objectName: "accent_" + modelData
                            width: accentLabel.implicitWidth + 32
                            height: 28
                            radius: Theme.radius
                            color: current ? Theme.accentSoft : "transparent"
                            border.width: 1
                            border.color: current ? Theme.accentLine : Theme.stroke
                            Rectangle {
                                x: 6
                                anchors.verticalCenter: parent.verticalCenter
                                width: 12; height: 12; radius: 2
                                color: Theme.dark ? accentChip.spec.onDark : accentChip.spec.onLight
                            }
                            Text {
                                id: accentLabel
                                x: 24
                                anchors.verticalCenter: parent.verticalCenter
                                text: accentChip.spec.label
                                color: Theme.text
                                font.pixelSize: Theme.fontSmall
                            }
                            MouseArea {
                                anchors.fill: parent
                                onClicked: { root.host.setThemeValue("accent", ""); prefs.accent = accentChip.modelData }
                            }
                        }
                    }
                }

                Rule {}
                Section { text: qsTr("Glass") }
                Text {
                    width: parent.width
                    wrapMode: Text.Wrap
                    text: qsTr("See-through panels with the picture blurred behind them. Works with every theme: pick the colours above, the glass here.")
                    color: Theme.textDim
                    font.pixelSize: Theme.fontSmall
                }
                Row {
                    spacing: 10
                    Toggle {
                        objectName: "glassToggle"
                        anchors.verticalCenter: parent.verticalCenter
                        label: qsTr("Glass panels")
                        checked: root.glass
                        onToggled: (c) => root.host.setGlass(c)
                    }
                    ResetButton {
                        objectName: "glassReset"
                        visible: root.glass && (Theme.glassHas("panelAlpha") || Theme.glassHas("controlAlpha") || Theme.glassHas("blur"))
                        text: qsTr("Reset glass")
                        what: qsTr("the glass settings")
                        onConfirmed: root.host.resetGlass()
                    }
                }
                Flow {
                    width: parent.width
                    spacing: 24
                    enabled: root.glass
                    opacity: root.glass ? 1 : 0.4
                    GlassSlider { key: "panelAlpha"; label: qsTr("Panels  (lower = more see-through)"); from: 15; to: 100; valueText: Math.round(Theme.glassNum("panelAlpha", 0.15, 1) * 100) + "%" }
                    GlassSlider { key: "controlAlpha"; label: qsTr("Sliders and boxes  (lower = more see-through)"); from: 15; to: 100; valueText: Math.round(Theme.glassNum("controlAlpha", 0.15, 1) * 100) + "%" }
                    GlassSlider { key: "blur"; label: qsTr("Blur of the picture behind"); from: 0; to: 100; valueText: Math.round(Theme.glassNum("blur", 0, 1) * 100) + "%" }
                }
                Text {
                    visible: root.glass && GraphicsInfo.api === GraphicsInfo.Software
                    width: parent.width
                    wrapMode: Text.Wrap
                    text: qsTr("This computer is drawing Draw1 without a graphics card, so panels are see-through but not blurred.")
                    color: Theme.textDim
                    font.pixelSize: Theme.fontSmall
                }

                Rule {}
                Section { text: qsTr("Panels") }
                Flow {
                    width: parent.width
                    spacing: 24
                    ThemeSlider { key: "radius"; label: qsTr("Corner radius"); from: 0; to: 16; valueText: Theme.radius + " px" }
                    ThemeSlider { key: "borderWidth"; label: qsTr("Outline width"); from: 0; to: 3; valueText: Theme.borderWidth + " px" }
                    ThemeSlider { key: "highlight"; scale: 100; label: qsTr("Light edge"); from: 0; to: 100; valueText: Math.round(Theme.highlight * 100) + "%" }
                }

                Section { text: qsTr("Shadows") }
                Flow {
                    width: parent.width
                    spacing: 24
                    ThemeSlider { key: "elevation"; label: qsTr("Height above the canvas"); from: 0; to: 32; valueText: Math.round(Theme.elevation) + " px" }
                    ThemeSlider { key: "shadowAlpha"; scale: 100; label: qsTr("Shadow strength"); from: 0; to: 100; valueText: Math.round(Theme.shadowAlpha * 100) + "%" }
                }

                Rule {}
                Section { text: qsTr("Colours") }
                Text {
                    width: parent.width
                    wrapMode: Text.Wrap
                    text: qsTr("Type a colour code (#RRGGBB, or #AARRGGBB for see-through), or press the dropper to use your current paint colour.")
                    color: Theme.textDim
                    font.pixelSize: Theme.fontSmall
                }
                Flow {
                    width: parent.width
                    spacing: 6
                    ThemeColor { key: "workspace"; label: qsTr("Workspace"); value: Theme.workspace }
                    ThemeColor { key: "panel"; label: qsTr("Panel"); value: Theme.panel }
                    ThemeColor { key: "header"; label: qsTr("Title bar"); value: Theme.header }
                    ThemeColor { key: "field"; label: qsTr("Controls"); value: Theme.fieldBase }
                    ThemeColor { key: "hover"; label: qsTr("Hover"); value: Theme.hover }
                    ThemeColor { key: "pressed"; label: qsTr("Pressed"); value: Theme.pressed }
                    ThemeColor { key: "stroke"; label: qsTr("Outline"); value: Theme.stroke }
                    ThemeColor { key: "text"; label: qsTr("Text"); value: Theme.text }
                    ThemeColor { key: "textDim"; label: qsTr("Quiet text"); value: Theme.textDim }
                    ThemeColor { key: "accent"; label: qsTr("Accent"); value: Theme.accent }
                    ThemeColor { key: "shadowColor"; label: qsTr("Shadow"); value: Theme.shadowColor }
                }

                Rule {}
                Section { text: qsTr("Logo watermark") }
                Toggle {
                    objectName: "watermarkToggle"
                    label: qsTr("Show the SarkCore Systems logo in the bottom-right corner")
                    checked: root.showWatermark
                    onToggled: (c) => root.host.setWatermark(c, root.watermarkOpacity, root.watermarkSize)
                }
                Row {
                    width: parent.width
                    spacing: 24
                    DSlider {
                        objectName: "watermarkOpacity"
                        width: (parent.width - 24) / 2
                        label: qsTr("Strength")
                        from: 3; to: 60; value: root.watermarkOpacity * 100
                        valueText: Math.round(root.watermarkOpacity * 100) + "%"
                        onMoved: (v) => root.host.setWatermark(root.showWatermark, Math.round(v) / 100, root.watermarkSize)
                    }
                    DSlider {
                        objectName: "watermarkSize"
                        width: (parent.width - 24) / 2
                        label: qsTr("Size")
                        from: 60; to: 400; value: root.watermarkSize
                        valueText: Math.round(root.watermarkSize) + " px"
                        onMoved: (v) => root.host.setWatermark(root.showWatermark, root.watermarkOpacity, Math.round(v))
                    }
                }

                Rule {}
                Row {
                    spacing: 10
                    ResetButton {
                        objectName: "resetThemeButton"
                        text: qsTr("Reset “%1” to its original look").arg(Theme.t.label)
                        what: qsTr("every adjustment you made to “%1”").arg(Theme.t.label)
                        onConfirmed: root.host.resetTheme()
                    }
                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        text: qsTr("Changes are saved per theme.")
                        color: Theme.textDim
                        font.pixelSize: Theme.fontSmall
                    }
                }
            }
        }

        Item {
            id: footer
            anchors.bottom: parent.bottom
            width: parent.width
            height: 50
            Rule {}
            TextButton {
                x: 16
                anchors.verticalCenter: parent.verticalCenter
                objectName: "settingsAboutButton"
                text: qsTr("About Draw1")
                onClicked: { root.close(); root.aboutRequested() }
            }
            TextButton {
                anchors.right: parent.right
                anchors.rightMargin: 16
                anchors.verticalCenter: parent.verticalCenter
                objectName: "settingsCloseButton"
                text: qsTr("Done")
                primary: true
                onClicked: root.close()
            }
        }
    }
}
