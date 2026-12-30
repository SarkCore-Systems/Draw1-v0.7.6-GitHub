// Draw1 - Copyright (c) 2025-2026 SarkCore Systems and Karl J. Fox.
// SPDX-License-Identifier: LicenseRef-Draw1-Free-Community-No-Resale
//
 
import QtQuick

// Drag left / right = brush size. Drag up / down = opacity (or flow).
Puck {
    id: root
    property real zoom: 1
    property real startSize: 1
    property real startOpacity: 1
    objectName: "brushPuck"

    onDragStarted: { startSize = app.brushSize; startOpacity = app.brushIsSmudge ? app.brushFlow : app.brushOpacity }
    onDragged: (dx, dy, axis) => {
        if (axis === 1) {
            app.brushSize = startSize * Math.exp(dx * 0.012)
        } else if (app.brushIsSmudge) {
            app.brushFlow = startOpacity - dy / 180
        } else {
            app.brushOpacity = startOpacity - dy / 180
        }
    }

    Rectangle {
        anchors.centerIn: parent
        anchors.verticalCenterOffset: -6
        width: Math.max(3, Math.min(46, app.brushSize * root.zoom))
        height: width
        radius: width / 2
        color: Theme.text
        opacity: 0.25 + 0.75 * (app.brushIsSmudge ? app.brushFlow : app.brushOpacity)
    }
    Text {
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 9
        text: (app.brushSize < 10 ? app.brushSize.toFixed(1) : Math.round(app.brushSize))
        color: Theme.textDim
        font.pixelSize: Theme.fontSmall
    }

    Rectangle { // read-out while dragging
        visible: root.dragging
        anchors.bottom: parent.top
        anchors.bottomMargin: 8
        anchors.horizontalCenter: parent.horizontalCenter
        width: readout.implicitWidth + 20
        height: 26
        radius: Theme.radius
        color: Theme.accent
        Text {
            id: readout
            anchors.centerIn: parent
            color: Theme.accentText
            font.pixelSize: Theme.fontNormal
            font.weight: Font.DemiBold
            text: root.axis === 1 ? qsTr("Size %1 px").arg(app.brushSize < 10 ? app.brushSize.toFixed(1) : Math.round(app.brushSize))
                                  : (app.brushIsSmudge ? qsTr("Strength %1%").arg(Math.round(app.brushFlow * 100))
                                                       : qsTr("Opacity %1%").arg(Math.round(app.brushOpacity * 100)))
        }
    }
}
