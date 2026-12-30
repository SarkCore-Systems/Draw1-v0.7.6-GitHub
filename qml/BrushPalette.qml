// Draw1 - Copyright (c) 2025-2026 SarkCore Systems and Karl J. Fox.
// SPDX-License-Identifier: LicenseRef-Draw1-Free-Community-No-Resale
//
 
import QtQuick
import QtQuick.Controls
import QtQuick.Window
import Draw1 1.0

// Contents of the Brushes panel: a test stroke of the current brush on paper,
// your ten brushes and two erasers (chosen in the brush library), the four main
// sliders, and "Tip and feel" for everything else.
Item {
    id: root
    signal libraryRequested()
    implicitHeight: column.implicitHeight + 16

    property bool moreOpen: false
    function prepareOpen() {
        moreOpen = false
        prefs.setValue("panels/brushMore", false)
        Qt.callLater(function() {
            if (flick.height < grid.y + 50)
                flick.contentY = Math.max(0, Math.min(grid.y - 4, flick.contentHeight - flick.height))
            else
                flick.contentY = 0
        })
    }
    readonly property var bs: app.brushSettings
    readonly property real dpr: Math.max(1, Screen.devicePixelRatio)
    Component.onCompleted: prepareOpen()

    // one brush setting as a slider: shown value = stored value x factor
    // pick one of a list by name (tip shape, surface pattern)
    component Chooser: Item {
        id: chooser
        property string label: ""
        property var names: []
        property int current: 0
        signal picked(int index)
        width: column.width
        height: 30
        Text { anchors.verticalCenter: parent.verticalCenter; text: chooser.label; color: Theme.textDim; font.pixelSize: Theme.fontSmall }
        Rectangle {
            id: chooserBox
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            width: parent.width - 60
            height: 26
            radius: Theme.radius
            color: chooserArea.containsMouse ? Theme.hover : Theme.field
            border.color: Theme.stroke
            Text {
                anchors.verticalCenter: parent.verticalCenter
                x: 8
                text: chooser.names[chooser.current] || ""
                color: Theme.text
                font.pixelSize: Theme.fontNormal
            }
            Icon { anchors.right: parent.right; anchors.rightMargin: 4; anchors.verticalCenter: parent.verticalCenter; name: "chevron"; size: 14; tint: Theme.textDim }
            MouseArea { id: chooserArea; anchors.fill: parent; hoverEnabled: true; onClicked: chooserPopup.open() }
            Popup {
                id: chooserPopup
                y: parent.height + 2
                width: parent.width
                height: Math.min(chooserList.contentHeight + 8, 300)
                padding: 4
                background: Panel { solid: true }
                contentItem: ListView {
                    id: chooserList
                    clip: true
                    model: chooser.names
                    boundsBehavior: Flickable.StopAtBounds
                    delegate: Rectangle {
                        required property int index
                        required property string modelData
                        objectName: chooser.objectName + "_" + index
                        width: chooserList.width
                        height: 24
                        radius: Theme.radius
                        color: optArea.containsMouse ? Theme.hover : "transparent"
                        Text {
                            anchors.verticalCenter: parent.verticalCenter
                            x: 6
                            text: parent.modelData
                            color: parent.index === chooser.current ? Theme.accent : Theme.text
                            font.pixelSize: Theme.fontNormal
                        }
                        MouseArea { id: optArea; anchors.fill: parent; hoverEnabled: true; onClicked: { chooser.picked(parent.index); chooserPopup.close() } }
                    }
                }
            }
        }
    }

    component Setting: DSlider {
        property string key: ""
        property real factor: 100
        property string unit: "%"
        property int decimals: 0
        objectName: "brushSetting_" + key
        width: column.width
        value: (root.bs[key] !== undefined ? root.bs[key] : 0) * factor
        valueText: value.toFixed(decimals) + unit
        onMoved: (v) => app.setBrushSetting(key, v / factor)
    }

    Flickable {
        id: flick
        objectName: "brushFlick"
        anchors.fill: parent
        anchors.margins: 8
        contentHeight: column.implicitHeight
        clip: true
        boundsBehavior: Flickable.StopAtBounds

        // thin bar on the right while there is more than fits: shows there is something to scroll to
        Rectangle {
            parent: flick
            z: 10
            visible: flick.contentHeight > flick.height + 1
            x: flick.width - 3
            y: flick.height * flick.contentY / flick.contentHeight
            width: 3
            height: Math.max(18, flick.height * flick.height / flick.contentHeight)
            radius: 1.5
            color: Theme.textDim
            opacity: 0.55
        }

        Column {
            id: column
            width: flick.width - (flick.contentHeight > flick.height + 1 ? 7 : 0)
            spacing: 2

            // ---- the current brush, tried out on a scrap of paper ----
            Rectangle {
                id: scrap
                objectName: "brushScrap"
                width: column.width
                height: 62
                radius: Theme.radius
                color: "#f6f3ea"
                border.color: Theme.stroke
                clip: true
                Image {
                    objectName: "brushScrapStroke"
                    anchors.fill: parent
                    anchors.margins: 1
                    sourceSize.width: Math.round(width * root.dpr)
                    sourceSize.height: Math.round(height * root.dpr)
                    cache: false
                    // the paper is light, so a very light paint colour is shown in dark grey instead
                    readonly property color ink: app.brushIsEraser || app.brushIsSmudge || app.value > 0.85 && app.saturation < 0.25
                                                 ? "#2a2c30" : app.color
                    source: "image://brushprev/current/" + ink.toString().substring(1) + "/" + app.brushRevision
                }
                Text {
                    x: 7
                    y: 4
                    text: app.brushName
                    color: "#4a4741"
                    font.pixelSize: Theme.fontSmall
                    font.weight: Font.DemiBold
                }
                ResetButton {
                    objectName: "brushReset"
                    fitInsidePanel: true
                    visible: app.brushModified
                    anchors.right: parent.right
                    anchors.top: parent.top
                    anchors.margins: 2
                    width: 22; height: 22; iconSize: 13
                    tip: qsTr("Put this brush back to how it came")
                    what: qsTr("“%1” to how it came").arg(app.brushName)
                    onConfirmed: app.resetBrush()
                }
            }
            Item { width: 1; height: 4 }

            // ---- the current brush, when it is not one of the panel's twelve ----
            Text {
                visible: app.kit.indexOf(app.brushIndex) < 0
                width: column.width
                text: qsTr("From the library: %1").arg(app.brushSet)
                color: Theme.textDim
                font.pixelSize: Theme.fontSmall
                elide: Text.ElideRight
                bottomPadding: 3
            }

            // ---- your brushes (10) and erasers (2) ----
            Grid {
                id: grid
                width: column.width
                columns: 2
                spacing: 4
                Repeater {
                    model: app.kit
                    delegate: Rectangle {
                        id: tile
                        required property int index      // place in the panel
                        required property var modelData  // library index
                        readonly property var info: app.brushes[modelData] || ({ id: "", name: "" })
                        objectName: "brush_" + info.id
                        width: (grid.width - grid.spacing) / 2
                        height: 44
                        radius: Theme.radius
                        readonly property bool current: app.brushIndex === tile.modelData
                        color: current ? Theme.accentSoft : (brushArea.containsMouse ? Theme.hover : Theme.field)
                        border.color: current ? Theme.accentLine : "transparent"
                        border.width: 1

                        Image {
                            x: 4
                            y: 3
                            width: parent.width - 8
                            height: 24
                            sourceSize.width: Math.round(width * root.dpr)
                            sourceSize.height: Math.round(height * root.dpr)
                            cache: false
                            // redrawn when this brush is adjusted
                            source: "image://brushprev/" + tile.info.id + "/" + Theme.text.toString().substring(1)
                                    + "/" + (tile.current ? app.brushRevision : 0)
                        }
                        Text {
                            anchors.horizontalCenter: parent.horizontalCenter
                            anchors.bottom: parent.bottom
                            anchors.bottomMargin: 3
                            width: parent.width - 6
                            horizontalAlignment: Text.AlignHCenter
                            text: tile.info.name
                            elide: Text.ElideRight
                            color: tile.current ? Theme.text : Theme.textDim
                            font.pixelSize: Theme.fontSmall
                            font.weight: tile.current ? Font.DemiBold : Font.Normal
                        }
                        MouseArea {
                            id: brushArea
                            anchors.fill: parent
                            hoverEnabled: true
                            onClicked: { app.brushIndex = tile.modelData; app.tool = Session.Brush }
                        }
                    }
                }
            }
            Item { width: 1; height: 4 }
            TextButton {
                objectName: "openLibraryButton"
                width: column.width
                text: qsTr("Brush library…  (choose your 12)")
                onClicked: root.libraryRequested()
            }

            Item { width: 1; height: 5 }
            Rectangle { width: column.width; height: 1; color: Theme.stroke }
            Item { width: 1; height: 5 }

            // ---- the four everyone uses ----
            DSlider {
                objectName: "brushSize"
                width: column.width
                label: qsTr("Size")
                from: app.brushMinSize; to: app.brushMaxSize; value: app.brushSize
                logScale: true
                valueText: (app.brushSize < 10 ? app.brushSize.toFixed(1) : Math.round(app.brushSize)) + " px"
                onMoved: (v) => app.brushSize = v
            }
            DSlider {
                width: column.width
                label: app.brushIsSmudge ? qsTr("Strength") : qsTr("Flow")
                from: 0.01; to: 1; value: app.brushFlow
                onMoved: (v) => app.brushFlow = v
            }
            DSlider {
                width: column.width
                visible: !app.brushIsSmudge
                label: qsTr("Opacity")
                from: 0.01; to: 1; value: app.brushOpacity
                onMoved: (v) => app.brushOpacity = v
            }
            DSlider {
                width: column.width
                label: qsTr("Hardness")
                from: 0; to: 1; value: app.brushHardness
                onMoved: (v) => app.brushHardness = v
            }

            Column {
                objectName: "cloneBrushSettings"
                width: column.width
                spacing: 3
                visible: app.brushes[app.brushIndex] && app.brushes[app.brushIndex].kind === "clone"
                Text {
                    width: parent.width
                    text: app.cloneHasSource ? qsTr("Source set — Alt-click the picture to move it")
                                             : qsTr("Hold Alt and click the picture to set the source")
                    color: app.cloneHasSource ? Theme.accent : Theme.textDim
                    font.pixelSize: Theme.fontSmall
                    wrapMode: Text.Wrap
                }
                Toggle { label: qsTr("Sample all visible layers"); checked: app.cloneSampleAll; onToggled: (v) => app.cloneSampleAll = v }
                Toggle { label: qsTr("Aligned source"); checked: app.cloneAligned; onToggled: (v) => app.cloneAligned = v }
                Toggle { label: qsTr("Clamp at canvas edges"); checked: app.cloneClampEdges; onToggled: (v) => app.cloneClampEdges = v }
                Toggle { label: qsTr("Show source marker"); checked: app.cloneShowSourceMarker; onToggled: (v) => app.cloneShowSourceMarker = v }
                DSlider {
                    width: column.width
                    label: qsTr("Clone scale")
                    from: 0.1; to: 4; value: app.cloneScale
                    valueText: app.cloneScale.toFixed(2) + "×"
                    onMoved: (v) => app.cloneScale = v
                }
                DSlider {
                    width: column.width
                    label: qsTr("Clone rotation")
                    from: -180; to: 180; value: app.cloneRotation
                    valueText: Math.round(app.cloneRotation) + "°"
                    onMoved: (v) => app.cloneRotation = v
                }
            }

            // ---- everything else ----
            Item { width: 1; height: 4 }
            Rectangle {
                objectName: "brushMoreToggle"
                width: column.width
                height: 26
                radius: Theme.radius
                color: moreArea.containsMouse ? Theme.hover : Theme.field
                Icon {
                    x: 6
                    anchors.verticalCenter: parent.verticalCenter
                    name: root.moreOpen ? "chevronup" : "chevron"
                    size: 14
                    tint: Theme.textDim
                }
                Text {
                    x: 26
                    anchors.verticalCenter: parent.verticalCenter
                    text: qsTr("Tip and feel")
                    color: Theme.text
                    font.pixelSize: Theme.fontNormal
                    font.weight: Font.DemiBold
                }
                MouseArea {
                    id: moreArea
                    anchors.fill: parent
                    hoverEnabled: true
                    onClicked: { root.moreOpen = !root.moreOpen; prefs.setValue("panels/brushMore", root.moreOpen) }
                }
            }
            Column {
                id: more
                objectName: "brushMore"
                width: column.width
                spacing: 2
                visible: root.moreOpen
                topPadding: 4

                Text { text: qsTr("Pen pressure"); color: Theme.textDim; font.pixelSize: Theme.fontSmall }
                DSlider {
                    objectName: "brushSetting_pressureSize"
                    width: column.width
                    label: qsTr("Press harder = wider")
                    from: 0; to: 98; value: (1 - root.bs.sizeMinRatio) * 100
                    valueText: Math.round(value) + "%"
                    onMoved: (v) => app.setBrushSetting("sizeMinRatio", 1 - v / 100)
                }
                Setting { visible: !app.brushIsSmudge; key: "pressureOpacity"; label: qsTr("Press harder = darker"); from: 0; to: 100 }

                Item { width: 1; height: 4 }
                Text { text: qsTr("Tip"); color: Theme.textDim; font.pixelSize: Theme.fontSmall }
                Setting { key: "spacing"; label: qsTr("Spacing between dabs"); from: 2; to: 100 }
                Setting { visible: !app.brushIsSmudge; key: "roundness"; label: qsTr("Roundness  (low = flat tip)"); from: 8; to: 100 }
                Setting {
                    visible: !app.brushIsSmudge && root.bs.roundness < 0.98
                    key: "angle"; factor: 1; unit: "°"
                    label: qsTr("Angle of the flat tip"); from: -90; to: 90
                }
                Toggle {
                    objectName: "brushSetting_followDirection"
                    visible: !app.brushIsSmudge && root.bs.roundness < 0.98
                    label: qsTr("Tip turns with the stroke")
                    checked: root.bs.followDirection >= 0.5
                    onToggled: (c) => app.setBrushSetting("followDirection", c ? 1 : 0)
                }

                Item { width: 1; height: 4; visible: !app.brushIsSmudge }
                Text { visible: !app.brushIsSmudge; text: qsTr("Surface"); color: Theme.textDim; font.pixelSize: Theme.fontSmall }
                Setting { visible: !app.brushIsSmudge; key: "grain"; label: qsTr("Paper grain"); from: 0; to: 100 }
                Setting {
                    visible: !app.brushIsSmudge && root.bs.grain > 0.005
                    key: "grainScale"; label: qsTr("Grain size"); from: 50; to: 400
                }
                Setting { visible: !app.brushIsSmudge; key: "bristles"; label: qsTr("Bristle streaks"); from: 0; to: 100 }
                Setting {
                    visible: !app.brushIsSmudge && root.bs.bristles > 0.005
                    key: "load"; factor: 1; unit: ""
                    label: qsTr("Paint runs out after  (0 = never)"); from: 0; to: 60
                    valueText: value < 0.5 ? qsTr("never") : qsTr("%1 widths").arg(Math.round(value))
                }

                Item { width: 1; height: 4; visible: !app.brushIsSmudge }
                Text { visible: !app.brushIsSmudge; text: qsTr("Liveliness"); color: Theme.textDim; font.pixelSize: Theme.fontSmall }
                Setting { visible: !app.brushIsSmudge; key: "scatter"; label: qsTr("Scatter"); from: 0; to: 100 }
                Setting { visible: !app.brushIsSmudge; key: "sizeJitter"; label: qsTr("Uneven size"); from: 0; to: 100 }
                Setting { visible: !app.brushIsSmudge; key: "flowJitter"; label: qsTr("Uneven strength"); from: 0; to: 100 }
                Setting {
                    visible: !app.brushIsSmudge
                    key: "taperIn"; factor: 1; unit: ""; decimals: 1
                    label: qsTr("Pointed start"); from: 0; to: 6
                    valueText: value < 0.05 ? qsTr("off") : qsTr("%1 widths").arg(value.toFixed(1))
                }
                Setting {
                    objectName: "taperOutSetting"
                    visible: !app.brushIsSmudge
                    key: "taperOut"; factor: 1; unit: ""; decimals: 1
                    label: qsTr("Pointed finish"); from: 0; to: 6
                    valueText: value < 0.05 ? qsTr("off") : qsTr("%1 widths").arg(value.toFixed(1))
                }
                Setting { visible: !app.brushIsSmudge; key: "speedThin"; label: qsTr("Thinner when fast"); from: 0; to: 90 }

                Item { width: 1; height: 4; visible: !app.brushIsSmudge }
                Text { visible: !app.brushIsSmudge; text: qsTr("Shape and pattern"); color: Theme.textDim; font.pixelSize: Theme.fontSmall }
                Chooser {
                    objectName: "brushTipChooser"
                    visible: !app.brushIsSmudge
                    label: qsTr("Tip")
                    names: app.tipNames
                    current: Math.round(root.bs.tip || 0)
                    onPicked: (i) => app.setBrushSetting("tip", i)
                }
                Setting {
                    objectName: "tipVarietySetting"
                    visible: !app.brushIsSmudge && root.bs.tip > 0
                    key: "tipVariety"
                    label: qsTr("Every dab different (shape, size, turn)"); from: 0; to: 100
                }
                Chooser {
                    objectName: "brushTextureChooser"
                    visible: !app.brushIsSmudge
                    label: qsTr("Surface")
                    names: app.textureNames
                    current: Math.round(root.bs.texture || 0)
                    onPicked: (i) => { app.setBrushSetting("texture", i); if ((root.bs.grain || 0) < 0.3) app.setBrushSetting("grain", 0.8) }
                }
                Setting { visible: !app.brushIsSmudge && root.bs.grain > 0.005; key: "grainPressure"; label: qsTr("Pressing fills the surface"); from: 0; to: 100 }
                Setting {
                    visible: !app.brushIsSmudge && root.bs.bristles > 0.005
                    key: "bristleCount"; factor: 1; unit: ""
                    label: qsTr("Number of hairs"); from: 2; to: 64
                }

                Item { width: 1; height: 6 }
                // ---- keep these settings as a brush of your own ----
                Row {
                    width: column.width
                    spacing: 6
                    TextField {
                        id: presetName
                        objectName: "presetName"
                        width: column.width - savePreset.width - 6
                        height: 28
                        placeholderText: qsTr("Name for a preset")
                        maximumLength: 40
                        color: Theme.text
                        placeholderTextColor: Theme.textDim
                        font.pixelSize: Theme.fontNormal
                        selectByMouse: true
                        background: Rectangle { radius: Theme.radius; color: Theme.field; border.color: presetName.activeFocus ? Theme.accentLine : Theme.stroke }
                        onAccepted: savePreset.clicked()
                    }
                    TextButton {
                        id: savePreset
                        objectName: "savePresetButton"
                        text: qsTr("Save preset")
                        onClicked: { app.savePreset(presetName.text); presetName.text = "" }
                    }
                }
                TextButton {
                    objectName: "deletePresetButton"
                    visible: app.brushIsUser
                    width: column.width
                    text: qsTr("Delete this preset")
                    onClicked: app.deletePreset(app.brushIndex)
                }
            }
        }
    }
}
