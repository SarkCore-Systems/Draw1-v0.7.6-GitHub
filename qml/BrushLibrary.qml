// Draw1 - Copyright (c) 2025-2026 SarkCore Systems and Karl J. Fox.
// SPDX-License-Identifier: LicenseRef-Draw1-Free-Community-No-Resale
//
 
import QtQuick
import QtQuick.Controls
import QtQuick.Window
import Draw1 1.0

// The brush library: every brush, by set. Click a brush to draw with it; click a place
// in "Your panel" to keep it there. The Brushes panel shows only those twelve.
Popup {
    id: root
    objectName: "brushLibrary"
    modal: true
    focus: true
    anchors.centerIn: parent
    width: Math.max(1, Math.min(grip.wantedWidth, grip.roomWidth))
    height: Math.max(1, Math.min(grip.wantedHeight, grip.roomHeight))
    PopupResizeGrip {
        id: grip; popup: root; key: "library"
        defaultWidth: 940; defaultHeight: 700; minWidth: 660; minHeight: 410
        centred: true
    }
    padding: 0
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
    background: Panel { solid: true }
    Overlay.modal: Rectangle { color: Qt.rgba(0, 0, 0, 0.45) }

    property string set: app.brushSet !== "" ? app.brushSet : (app.brushSets[0] || "")
    readonly property var members: {
        var out = []
        for (var i = 0; i < app.brushes.length; i++)
            if (app.brushes[i].set === root.set) out.push(i)
        return out
    }
    readonly property var current: app.brushes[app.brushIndex] || ({ name: "", kind: "paint" })
    readonly property bool currentIsEraser: current.kind === "erase"
    readonly property real dpr: Math.max(1, Screen.devicePixelRatio)

    onOpened: set = app.brushSet !== "" ? app.brushSet : (app.brushSets[0] || "")

    contentItem: Item {
        // ---- title -------------------------------------------------------------
        Item {
            id: titleBar
            width: parent.width
            height: 44
            Text {
                x: 16
                anchors.verticalCenter: parent.verticalCenter
                text: qsTr("Brush library")
                color: Theme.text
                font.pixelSize: 15
                font.weight: Font.DemiBold
            }
            Text {
                anchors.centerIn: parent
                text: qsTr("%1 brushes in %2 sets").arg(app.brushes.length).arg(app.brushSets.length)
                color: Theme.textDim
                font.pixelSize: Theme.fontSmall
            }
            IconButton {
                objectName: "libraryClose"
                anchors.right: parent.right
                anchors.rightMargin: 8
                anchors.verticalCenter: parent.verticalCenter
                width: 28; height: 28; iconSize: 15
                icon: "close"
                onClicked: root.close()
            }
            Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: Theme.stroke }
        }

        // ---- the sets ----------------------------------------------------------
        ListView {
            id: setList
            objectName: "librarySets"
            anchors.top: titleBar.bottom
            anchors.bottom: footer.top
            anchors.topMargin: 6
            x: 6
            width: 220
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            model: app.brushSets
            delegate: Rectangle {
                required property string modelData
                objectName: "librarySet_" + modelData
                width: setList.width - 6
                height: 30
                radius: Theme.radius
                readonly property bool chosen: root.set === modelData
                color: chosen ? Theme.accentSoft : (setArea.containsMouse ? Theme.hover : "transparent")
                border.color: chosen ? Theme.accentLine : "transparent"
                Text {
                    x: 10
                    width: parent.width - 16
                    anchors.verticalCenter: parent.verticalCenter
                    text: parent.modelData
                    elide: Text.ElideRight
                    color: parent.chosen ? Theme.text : Theme.textDim
                    font.pixelSize: Theme.fontNormal
                    font.weight: parent.chosen ? Font.DemiBold : Font.Normal
                }
                MouseArea { id: setArea; anchors.fill: parent; hoverEnabled: true; onClicked: root.set = parent.modelData }
            }
        }
        Rectangle { x: setList.x + setList.width + 2; anchors.top: titleBar.bottom; anchors.bottom: footer.top; width: 1; color: Theme.stroke }

        // ---- the brushes of the chosen set ------------------------------------------
        GridView {
            id: grid
            objectName: "libraryGrid"
            anchors.top: titleBar.bottom
            anchors.bottom: footer.top
            anchors.left: setList.right
            anchors.right: parent.right
            anchors.margins: 10
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            cellWidth: Math.floor(width / Math.max(1, Math.floor(width / 196)))
            cellHeight: 84
            model: root.members
            delegate: Item {
                id: cell
                required property var modelData
                readonly property var info: app.brushes[modelData]
                readonly property bool chosen: app.brushIndex === modelData
                readonly property bool inPanel: app.kit.indexOf(modelData) >= 0
                width: grid.cellWidth
                height: grid.cellHeight
                Rectangle {
                    objectName: "lib_" + cell.info.id
                    anchors.fill: parent
                    anchors.margins: 3
                    radius: Theme.radius
                    color: cell.chosen ? Theme.accentSoft : (tileArea.containsMouse ? Theme.hover : Theme.field)
                    border.color: cell.chosen ? Theme.accent : Theme.stroke
                    border.width: cell.chosen ? 2 : 1
                    Rectangle { // the stroke on a scrap of paper, as it really paints
                        x: 5; y: 5
                        width: parent.width - 10
                        height: 50
                        radius: 2
                        color: "#f6f3ea"
                        clip: true
                        Image {
                            anchors.fill: parent
                            sourceSize.width: Math.round(width * root.dpr)
                            sourceSize.height: Math.round(height * root.dpr)
                            asynchronous: false
                            cache: true
                            source: root.opened ? "image://brushprev/" + cell.info.id + "/2a2c30/lib" + (cell.chosen ? app.brushRevision : 0) : ""
                        }
                    }
                    Text {
                        x: 8
                        anchors.bottom: parent.bottom
                        anchors.bottomMargin: 5
                        width: parent.width - 34
                        text: cell.info.name
                        elide: Text.ElideRight
                        color: Theme.text
                        font.pixelSize: Theme.fontSmall
                        font.weight: cell.chosen ? Font.DemiBold : Font.Normal
                    }
                    Rectangle { // already in the panel
                        visible: cell.inPanel
                        anchors.right: parent.right
                        anchors.rightMargin: 7
                        anchors.bottom: parent.bottom
                        anchors.bottomMargin: 7
                        width: 9; height: 9; radius: 4.5
                        color: Theme.accent
                    }
                    MouseArea {
                        id: tileArea
                        anchors.fill: parent
                        hoverEnabled: true
                        onClicked: { app.brushIndex = cell.modelData; app.tool = Session.Brush }
                    }
                    IconButton { // presets can be deleted
                        objectName: "deletePreset_" + cell.info.id
                        visible: cell.info.user === true
                        anchors.right: parent.right
                        anchors.top: parent.top
                        width: 24; height: 24; iconSize: 13
                        icon: "trash"
                        tip: qsTr("Delete this preset")
                        onClicked: app.deletePreset(cell.modelData)
                    }
                }
            }
            Text {
                visible: root.members.length === 0
                anchors.centerIn: parent
                width: parent.width - 40
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.Wrap
                text: qsTr("No presets yet. Set a brush up the way you like it, then use “Save preset” at the bottom of Tip and feel in the Brushes panel.")
                color: Theme.textDim
                font.pixelSize: Theme.fontNormal
            }
        }

        // ---- your panel: the twelve places --------------------------------------------
        Item {
            id: footer
            anchors.bottom: parent.bottom
            width: parent.width
            height: 132
            Rectangle { width: parent.width; height: 1; color: Theme.stroke }
            Text {
                x: 16
                y: 10
                text: qsTr("Your panel")
                color: Theme.text
                font.pixelSize: Theme.fontNormal
                font.weight: Font.DemiBold
            }
            Text {
                objectName: "libraryHint"
                x: 110
                y: 11
                width: parent.width - 260
                elide: Text.ElideRight
                text: app.kit.indexOf(app.brushIndex) >= 0
                      ? qsTr("“%1” is in your panel.").arg(root.current.name)
                      : (root.currentIsEraser ? qsTr("Click one of the two eraser places to keep “%1” there.").arg(root.current.name)
                                              : qsTr("Click one of the ten brush places to keep “%1” there.").arg(root.current.name))
                color: Theme.textDim
                font.pixelSize: Theme.fontSmall
            }
            ResetButton {
                objectName: "resetKitButton"
                anchors.right: parent.right
                anchors.rightMargin: 12
                y: 6
                text: qsTr("Back to the standard twelve")
                what: qsTr("your panel to the standard ten brushes and two erasers")
                onConfirmed: app.resetKit()
            }
            Row {
                x: 12
                y: 42
                spacing: 4
                Repeater {
                    model: app.kit
                    delegate: Rectangle {
                        id: slot
                        required property int index
                        required property var modelData
                        readonly property bool eraserPlace: index >= 10
                        readonly property bool fits: eraserPlace === root.currentIsEraser
                        objectName: "kitSlot_" + index
                        width: Math.floor((footer.width - 24 - 11 * 4 - 10) / 12)
                        height: 76
                        radius: Theme.radius
                        color: slotArea.containsMouse && slot.fits ? Theme.hover : Theme.field
                        border.color: app.brushIndex === slot.modelData ? Theme.accent : (slot.eraserPlace ? Theme.textDim : Theme.stroke)
                        border.width: app.brushIndex === slot.modelData ? 2 : 1
                        opacity: slot.fits ? 1 : 0.5
                        // a small gap between the brushes and the erasers
                        transform: Translate { x: slot.eraserPlace ? 10 : 0 }
                        Rectangle {
                            x: 3; y: 3
                            width: parent.width - 6
                            height: 40
                            radius: 2
                            color: "#f6f3ea"
                            clip: true
                            Image {
                                anchors.fill: parent
                                sourceSize.width: Math.round(width * root.dpr)
                                sourceSize.height: Math.round(height * root.dpr)
                                source: root.opened ? "image://brushprev/" + (app.brushes[slot.modelData] || { id: "" }).id + "/2a2c30/slot" : ""
                            }
                        }
                        Text {
                            anchors.horizontalCenter: parent.horizontalCenter
                            anchors.bottom: parent.bottom
                            anchors.bottomMargin: 5
                            width: parent.width - 6
                            horizontalAlignment: Text.AlignHCenter
                            elide: Text.ElideRight
                            wrapMode: Text.Wrap
                            maximumLineCount: 2
                            text: (app.brushes[slot.modelData] || { name: "" }).name
                            color: Theme.text
                            font.pixelSize: 10
                        }
                        MouseArea {
                            id: slotArea
                            anchors.fill: parent
                            hoverEnabled: true
                            onClicked: {
                                if (!slot.fits)
                                    return
                                app.setKitSlot(slot.index, app.brushIndex)
                            }
                        }
                    }
                }
            }
        }
    }
}
