// Draw1 - Copyright (c) 2025-2026 SarkCore Systems and Karl J. Fox.
// SPDX-License-Identifier: LicenseRef-Draw1-Free-Community-No-Resale
//
 
import QtQuick

// Round control you drag: left/right changes one thing, up/down another.
Item {
    id: root
    default property alias content: holder.data
    property bool dragging: area.pressed && area.axis !== 0
    property int axis: area.axis
    signal dragStarted()
    signal dragged(real dx, real dy, int axis)   // axis 1 = horizontal, 2 = vertical
    signal tapped()

    width: 82
    height: 82

    Rectangle {
        anchors.fill: parent
        radius: width / 2
        color: Theme.panelFill
        border.color: area.pressed ? Theme.accent : Theme.stroke
        border.width: area.pressed ? 2 : 1
        Shadow { round: true }
        Rectangle { // light rim
            anchors.fill: parent; anchors.margins: 1; radius: width / 2; color: "transparent"
            visible: Theme.highlight > 0.01
            border.width: 1
            border.color: Qt.rgba(Theme.highlightLine.r, Theme.highlightLine.g, Theme.highlightLine.b, Theme.highlightLine.a * 0.6)
        }
    }
    Item { id: holder; anchors.fill: parent }

    MouseArea {
        id: area
        anchors.fill: parent
        preventStealing: true
        hoverEnabled: true
        property real sx: 0
        property real sy: 0
        property int axis: 0
        onPressed: (mouse) => { sx = mouse.x; sy = mouse.y; axis = 0; root.dragStarted() }
        onPositionChanged: (mouse) => {
            if (!pressed) return
            var dx = mouse.x - sx, dy = mouse.y - sy
            if (axis === 0 && Math.max(Math.abs(dx), Math.abs(dy)) > 6)
                axis = Math.abs(dx) >= Math.abs(dy) ? 1 : 2
            if (axis !== 0)
                root.dragged(dx, dy, axis)
        }
        onReleased: { if (axis === 0) root.tapped(); axis = 0 }
        onCanceled: axis = 0
        onWheel: (wheel) => { wheel.accepted = true }
    }
}
