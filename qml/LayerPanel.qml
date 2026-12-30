// Draw1 - Copyright (c) 2025-2026 SarkCore Systems and Karl J. Fox.
// SPDX-License-Identifier: LicenseRef-Draw1-Free-Community-No-Resale
//
 
import QtQuick
import QtQuick.Controls
import QtQuick.Window
import Draw1 1.0

// Contents of the Layers panel.
Item {
    id: root
    property real maxListHeight: 260
    property real fillHeight: 0   // when the panel has been stretched: the height to fill
    // everything in the panel except the layer list (none of it depends on the list)
    readonly property real fixedHeight: toolsRow.height + blendRow.height + maskRow.height + opacitySlider.height
                                        + 1 + bgRow.height + column.spacing * 6 + 20
    signal addImageRequested()
    implicitHeight: column.implicitHeight + 20

    Column {
        id: column
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.margins: 10
        spacing: 8

        Item {
            id: toolsRow
            width: column.width
            height: 28
            Row {
                anchors.left: parent.left
                anchors.leftMargin: -2
                anchors.verticalCenter: parent.verticalCenter
                spacing: 1
                IconButton { objectName: "addLayerButton"; width: 30; height: 28; iconSize: 17; icon: "plus"; tip: qsTr("New layer  (Ctrl+L)"); onClicked: app.addLayer() }
                IconButton { objectName: "layerAddImageButton"; width: 30; height: 28; iconSize: 17; icon: "image"; tip: qsTr("Add an image on a new layer"); onClicked: root.addImageRequested() }
                IconButton { width: 30; height: 28; iconSize: 17; icon: "duplicate"; tip: qsTr("Duplicate layer"); onClicked: app.duplicateLayer() }
                IconButton { width: 30; height: 28; iconSize: 17; icon: "merge"; tip: qsTr("Merge down  (Ctrl+E)"); enabled: app.activeLayer > 0; onClicked: app.mergeLayerDown() }
                IconButton { width: 30; height: 28; iconSize: 17; icon: "up"; tip: qsTr("Move layer up"); enabled: app.activeLayer < app.layerCount - 1; onClicked: app.moveLayerUp() }
                IconButton { width: 30; height: 28; iconSize: 17; icon: "down"; tip: qsTr("Move layer down"); enabled: app.activeLayer > 0; onClicked: app.moveLayerDown() }
                IconButton { width: 30; height: 28; iconSize: 17; icon: "trash"; tip: qsTr("Delete layer"); enabled: app.layerCount > 1; onClicked: app.deleteLayer() }
            }
        }

        Row {
            id: blendRow
            width: column.width
            spacing: 8
            Rectangle { // blend mode chooser
                id: blendButton
                objectName: "blendButton"
                width: column.width - 42
                height: 28
                radius: Theme.radius
                color: blendArea.containsMouse ? Theme.hover : Theme.field
                border.color: Theme.stroke
                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    anchors.left: parent.left
                    anchors.leftMargin: 10
                    text: app.blendModes[app.activeLayerBlend]
                    color: Theme.text
                    font.pixelSize: Theme.fontNormal
                }
                Icon { anchors.right: parent.right; anchors.rightMargin: 6; anchors.verticalCenter: parent.verticalCenter; name: "chevron"; size: 16; tint: Theme.textDim }
                MouseArea { id: blendArea; anchors.fill: parent; hoverEnabled: true; onClicked: blendPopup.open() }

                Popup {
                    id: blendPopup
                    y: parent.height + 4
                    width: parent.width
                    padding: 4
                    background: Panel { solid: true }
                    contentItem: Column {
                        Repeater {
                            model: app.blendModes
                            delegate: Rectangle {
                                required property int index
                                required property string modelData
                                objectName: "blend_" + index
                                width: blendPopup.width - 8
                                height: 26
                                radius: Theme.radius
                                color: itemArea.containsMouse ? Theme.hover : "transparent"
                                Text {
                                    anchors.verticalCenter: parent.verticalCenter
                                    anchors.left: parent.left
                                    anchors.leftMargin: 8
                                    text: parent.modelData
                                    color: app.activeLayerBlend === parent.index ? Theme.accent : Theme.text
                                    font.pixelSize: Theme.fontNormal
                                }
                                MouseArea {
                                    id: itemArea
                                    anchors.fill: parent
                                    hoverEnabled: true
                                    onClicked: { app.setActiveLayerBlend(parent.index); blendPopup.close() }
                                }
                            }
                        }
                    }
                }
            }
            IconButton {
                width: 34; height: 28; iconSize: 17
                icon: app.activeLayerLock ? "lock" : "unlock"
                checked: app.activeLayerLock
                tip: qsTr("Lock transparency: paint only where the layer already has paint")
                onClicked: app.setActiveLayerLock(!app.activeLayerLock)
            }
        }

        // clipping mask and layer mask
        Row {
            id: maskRow
            width: column.width
            height: 28
            spacing: 1
            IconButton {
                objectName: "clipButton"
                width: 30; height: 28; iconSize: 17
                icon: "clip"
                checked: app.activeLayerClipped
                enabled: app.activeLayer > 0 || app.activeLayerClipped
                tip: qsTr("Clipping mask: show this layer only where the layer below has paint")
                onClicked: app.setActiveLayerClipped(!app.activeLayerClipped)
            }
            IconButton {
                objectName: "allLayersVisibilityButton"
                width: 26; height: 28; iconSize: 17
                icon: app.allLayersVisible ? "eyeoff" : "eye"
                tip: app.allLayersVisible ? qsTr("Hide all layers") : qsTr("Show all layers")
                enabled: app.layerCount > 0
                onClicked: app.toggleAllLayerVisibility()
            }
            Item { width: 6; height: 1 }
            IconButton {
                objectName: "addMaskButton"
                visible: !app.activeLayerHasMask
                width: 30; height: 28; iconSize: 17
                icon: "mask"
                tip: qsTr("Add a layer mask: paint on it to hide parts of this layer")
                onClicked: app.addLayerMask()
            }
            IconButton {
                objectName: "editMaskButton"
                visible: app.activeLayerHasMask
                width: 30; height: 28; iconSize: 17
                icon: "mask"
                checked: app.editingMask
                tip: app.editingMask ? qsTr("Painting the mask - click to paint the layer again") : qsTr("Paint the mask (brush hides, eraser shows)")
                onClicked: app.editingMask = !app.editingMask
            }
            IconButton {
                objectName: "invertMaskButton"
                visible: app.activeLayerHasMask
                width: 30; height: 28; iconSize: 17
                icon: "invert"
                tip: qsTr("Invert the mask")
                onClicked: app.invertLayerMask()
            }
            IconButton {
                objectName: "applyMaskButton"
                visible: app.activeLayerHasMask
                width: 30; height: 28; iconSize: 17
                icon: "merge"
                tip: qsTr("Apply the mask: hidden parts are removed for good")
                onClicked: app.deleteLayerMask(true)
            }
            IconButton {
                objectName: "deleteMaskButton"
                visible: app.activeLayerHasMask
                width: 30; height: 28; iconSize: 17
                icon: "trash"
                tip: qsTr("Delete the mask: everything shows again")
                onClicked: app.deleteLayerMask(false)
            }
            Text {
                visible: !app.activeLayerHasMask
                anchors.verticalCenter: parent.verticalCenter
                leftPadding: 6
                text: app.activeLayerClipped ? qsTr("Clipped to the layer below") : qsTr("Clip  ·  Mask")
                color: Theme.textDim
                font.pixelSize: Theme.fontSmall
            }
        }

        DSlider {
            id: opacitySlider
            width: column.width
            label: qsTr("Layer opacity")
            from: 0; to: 1; value: app.activeLayerOpacity
            onMoved: (v) => app.setActiveLayerOpacity(v)
        }

        ListView {
            id: list
            objectName: "layerList"
            width: column.width
            height: root.fillHeight > 0 ? Math.max(48, root.fillHeight - root.fixedHeight)
                                        : Math.min(contentHeight, root.maxListHeight)
            clip: true
            spacing: 2
            boundsBehavior: Flickable.StopAtBounds
            model: app.layers

            delegate: Rectangle {
                id: row
                required property int index
                required property string name
                required property bool layerVisible
                required property bool active
                required property string thumb
                required property bool clipped
                required property bool hasMask
                required property string maskThumb
                readonly property bool onMask: row.active && app.editingMask
                width: list.width
                height: 46
                radius: Theme.radius
                color: active ? Theme.accentSoft : (rowArea.containsMouse ? Theme.hover : "transparent")
                border.color: active ? Theme.accentLine : "transparent"
                border.width: 1

                MouseArea {
                    id: rowArea
                    anchors.fill: parent
                    hoverEnabled: true
                    onClicked: app.selectLayerRow(row.index)
                    onDoubleClicked: { app.selectLayerRow(row.index); nameEdit.text = row.name; nameEdit.visible = true; nameEdit.forceActiveFocus(); nameEdit.selectAll() }
                }
                IconButton {
                    id: eye
                    objectName: "layerEye_" + row.index
                    anchors.left: parent.left
                    anchors.leftMargin: 2
                    anchors.verticalCenter: parent.verticalCenter
                    width: 30; height: 30; iconSize: 17
                    icon: row.layerVisible ? "eye" : "eyeoff"
                    iconColor: row.layerVisible ? Theme.success : Theme.danger
                    tip: qsTr("Show / hide layer")
                    onClicked: app.setLayerRowVisible(row.index, !row.layerVisible)
                }
                Icon { // a clipped layer is indented, with an arrow down to the layer it is clipped to
                    id: clipMark
                    visible: row.clipped
                    anchors.left: eye.right
                    anchors.verticalCenter: parent.verticalCenter
                    width: row.clipped ? 14 : 0
                    name: "clip"
                    size: 14
                    tint: Theme.accent
                    rotation: 0
                }
                Rectangle {
                    id: thumbFrame
                    objectName: "layerThumb_" + row.index
                    anchors.left: clipMark.right
                    anchors.leftMargin: 2
                    anchors.verticalCenter: parent.verticalCenter
                    width: row.hasMask ? 40 : 50; height: 36
                    radius: 2
                    color: "#f4f4f4"
                    border.color: row.active && row.hasMask && !row.onMask ? Theme.accent : Theme.stroke
                    border.width: row.active && row.hasMask && !row.onMask ? 2 : 1
                    clip: true
                    MouseArea { // with a mask: click the picture to paint the layer itself
                        anchors.fill: parent
                        enabled: row.hasMask
                        onClicked: { app.selectLayerRow(row.index); app.editingMask = false }
                    }
                    Image {
                        anchors.fill: parent
                        anchors.margins: 1
                        source: row.thumb
                        cache: false
                        sourceSize.width: Math.round(48 * Math.max(1, Screen.devicePixelRatio))
                        sourceSize.height: Math.round(34 * Math.max(1, Screen.devicePixelRatio))
                        opacity: row.layerVisible ? 1 : 0.35
                    }
                }
                Rectangle { // the layer mask: white = shown, black = hidden. Click it to paint on it.
                    id: maskFrame
                    objectName: "maskThumb_" + row.index
                    visible: row.hasMask
                    anchors.left: thumbFrame.right
                    anchors.leftMargin: 3
                    anchors.verticalCenter: parent.verticalCenter
                    width: row.hasMask ? 40 : 0; height: 36
                    radius: 2
                    color: "#000000"
                    border.color: row.onMask ? Theme.accent : Theme.stroke
                    border.width: row.onMask ? 2 : 1
                    clip: true
                    Image {
                        anchors.fill: parent
                        anchors.margins: 1
                        source: row.hasMask ? row.maskThumb : ""
                        cache: false
                        sourceSize.width: Math.round(38 * Math.max(1, Screen.devicePixelRatio))
                        sourceSize.height: Math.round(34 * Math.max(1, Screen.devicePixelRatio))
                    }
                    MouseArea {
                        anchors.fill: parent
                        onClicked: { app.selectLayerRow(row.index); app.editingMask = true }
                    }
                }
                Text {
                    anchors.left: row.hasMask ? maskFrame.right : thumbFrame.right
                    anchors.leftMargin: 10
                    anchors.right: parent.right
                    anchors.rightMargin: 8
                    anchors.verticalCenter: parent.verticalCenter
                    visible: !nameEdit.visible
                    text: row.name
                    elide: Text.ElideRight
                    color: row.layerVisible ? Theme.text : Theme.textDim
                    font.pixelSize: Theme.fontNormal
                }
                TextInput {
                    id: nameEdit
                    visible: false
                    anchors.left: thumbFrame.right
                    anchors.leftMargin: 10
                    anchors.right: parent.right
                    anchors.rightMargin: 8
                    anchors.verticalCenter: parent.verticalCenter
                    color: Theme.text
                    selectionColor: Theme.accent
                    selectedTextColor: Theme.accentText
                    font.pixelSize: Theme.fontNormal
                    maximumLength: 64
                    selectByMouse: true
                    clip: true
                    onEditingFinished: { if (visible) { visible = false; app.renameActiveLayer(text) } }
                    Keys.onEscapePressed: visible = false
                }
            }
        }

        Rectangle { width: column.width; height: 1; color: Theme.stroke }

        Item { // background colour "layer"
            id: bgRow
            width: column.width
            height: 40
            IconButton {
                id: bgEye
                anchors.left: parent.left
                anchors.leftMargin: 2
                anchors.verticalCenter: parent.verticalCenter
                width: 30; height: 30; iconSize: 17
                icon: app.backgroundVisible ? "eye" : "eyeoff"
                tip: qsTr("Show / hide the background colour (hidden = transparent)")
                onClicked: app.backgroundVisible = !app.backgroundVisible
            }
            Rectangle {
                id: bgSwatch
                objectName: "backgroundSwatch"
                anchors.left: bgEye.right
                anchors.leftMargin: 2
                anchors.verticalCenter: parent.verticalCenter
                width: 50; height: 28
                radius: 2
                color: app.backgroundColor
                border.color: Theme.stroke
                MouseArea {
                    anchors.fill: parent
                    onClicked: app.backgroundColor = app.color
                }
            }
            Column {
                anchors.left: bgSwatch.right
                anchors.leftMargin: 10
                anchors.verticalCenter: parent.verticalCenter
                Text { text: qsTr("Background"); color: Theme.text; font.pixelSize: Theme.fontNormal }
                Text { text: qsTr("tap swatch to recolour"); color: Theme.textDim; font.pixelSize: Theme.fontSmall }
            }
        }
    }
}
