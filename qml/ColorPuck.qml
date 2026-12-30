// Draw1 - Copyright (c) 2025-2026 SarkCore Systems and Karl J. Fox.
// SPDX-License-Identifier: LicenseRef-Draw1-Free-Community-No-Resale
//
 
import QtQuick

// Drag left / right = saturation. Drag up / down = brightness. Tap = colour panel.
Puck {
    id: root
    property real startS: 0
    property real startV: 0
    objectName: "colorPuck"

    onDragStarted: { startS = app.saturation; startV = app.value }
    onDragged: (dx, dy, axis) => {
        if (axis === 1)
            app.setHsv(app.hue, startS + dx / 160, app.value)
        else
            app.setHsv(app.hue, app.saturation, startV - dy / 160)
    }

    Rectangle {
        anchors.centerIn: parent
        width: 58
        height: 58
        radius: 29
        color: app.color
        border.color: Theme.stroke
        border.width: 1
    }

    Rectangle {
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
            text: root.axis === 1 ? qsTr("Saturation %1%").arg(Math.round(app.saturation * 100))
                                  : qsTr("Brightness %1%").arg(Math.round(app.value * 100))
        }
    }
}
