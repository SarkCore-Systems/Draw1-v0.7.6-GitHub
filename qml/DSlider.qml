// Draw1 - Copyright (c) 2025-2026 SarkCore Systems and Karl J. Fox.
// SPDX-License-Identifier: LicenseRef-Draw1-Free-Community-No-Resale
//
 
import QtQuick

// Labelled slider. Emits moved(value) while dragging; never changes value itself.
Item {
    id: root
    property string label: ""
    property real from: 0
    property real to: 1
    property real value: 0
    property bool logScale: false
    property string valueText: Math.round(value * 100) + "%"
    signal moved(real value)

    implicitHeight: 36
    height: implicitHeight

    function fraction() {
        if (to <= from) return 0
        var f = logScale ? (Math.log(Math.max(value, from)) - Math.log(from)) / (Math.log(to) - Math.log(from))
                         : (value - from) / (to - from)
        return Math.max(0, Math.min(1, f))
    }
    function valueAt(f) {
        f = Math.max(0, Math.min(1, f))
        return logScale ? Math.exp(Math.log(from) + f * (Math.log(to) - Math.log(from))) : from + f * (to - from)
    }

    Text {
        anchors.left: parent.left
        anchors.top: parent.top
        text: root.label
        color: Theme.textDim
        font.pixelSize: Theme.fontSmall
    }
    Text {
        anchors.right: parent.right
        anchors.top: parent.top
        text: root.valueText
        color: Theme.text
        font.pixelSize: Theme.fontSmall
    }
    Item {
        id: track
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        height: 20

        Rectangle {
            anchors.verticalCenter: parent.verticalCenter
            width: parent.width
            height: 4
            radius: 2
            color: Theme.field
            border.color: Theme.stroke
        }
        Rectangle {
            anchors.verticalCenter: parent.verticalCenter
            width: Math.max(4, root.fraction() * parent.width)
            height: 4
            radius: 2
            color: Theme.accent
        }
        Rectangle {
            x: root.fraction() * (parent.width - width)
            anchors.verticalCenter: parent.verticalCenter
            width: 12
            height: 16
            radius: Theme.radius - 1
            color: dragArea.pressed ? Theme.accent : Theme.text
            border.color: Theme.panel
            border.width: 2
        }
        MouseArea {
            id: dragArea
            anchors.fill: parent
            anchors.margins: -6
            preventStealing: true
            function send(mx) { root.moved(root.valueAt((mx - 6 - 6) / Math.max(1, track.width - 12))) }
            onPressed: (mouse) => send(mouse.x)
            onPositionChanged: (mouse) => { if (pressed) send(mouse.x) }
        }
    }
}
