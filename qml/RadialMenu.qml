// Draw1 - Copyright (c) 2025-2026 SarkCore Systems and Karl J. Fox.
// SPDX-License-Identifier: LicenseRef-Draw1-Free-Community-No-Resale
//
 
import QtQuick

// Marking menu: press the button, flick toward an entry, let go.
// You never need to land on the entry - the direction alone chooses it.
Item {
    id: root
    property string icon: ""
    property var entries: []      // list of labels
    property int current: -1      // entry shown as selected
    property real spread: 104
    signal chosen(int index)
    signal tapped()

    readonly property bool open: area.pressed
    property int hot: -1

    width: 46
    height: 46
    z: open ? 50 : 0

    Rectangle {
        anchors.fill: parent
        radius: width / 2
        color: Theme.panelFill
        Shadow { round: true }
        border.color: root.open ? Theme.accent : Theme.stroke
        border.width: root.open ? 2 : 1
    }
    Icon { anchors.centerIn: parent; name: root.icon; size: 20 }

    Item {
        visible: root.open
        anchors.centerIn: parent
        Rectangle { // faint guide ring
            anchors.centerIn: parent
            width: root.spread * 2
            height: width
            radius: width / 2
            color: Qt.rgba(0, 0, 0, Theme.dark ? 0.30 : 0.12)
            border.color: Theme.stroke
        }
        Repeater {
            model: root.entries
            delegate: Rectangle {
                required property int index
                required property string modelData
                readonly property real ang: (index / Math.max(1, root.entries.length)) * 2 * Math.PI - Math.PI / 2
                x: Math.cos(ang) * root.spread - width / 2
                y: Math.sin(ang) * root.spread - height / 2
                width: entryLabel.implicitWidth + 18
                height: 26
                radius: Theme.radius
                color: root.hot === index ? Theme.accent : Theme.popupFill
                border.color: root.current === index ? Theme.accentLine : Theme.stroke
                scale: root.hot === index ? 1.12 : 1.0
                Text {
                    id: entryLabel
                    anchors.centerIn: parent
                    text: parent.modelData
                    color: root.hot === parent.index ? Theme.accentText : Theme.text
                    font.pixelSize: Theme.fontSmall + 1
                    font.weight: root.hot === parent.index ? Font.DemiBold : Font.Normal
                }
            }
        }
    }

    MouseArea {
        id: area
        anchors.fill: parent
        preventStealing: true
        property bool moved: false
        onPressed: { root.hot = -1; moved = false }
        onPositionChanged: (mouse) => {
            if (!pressed) return
            var dx = mouse.x - width / 2, dy = mouse.y - height / 2
            if (Math.sqrt(dx * dx + dy * dy) < 26) { root.hot = -1; return }
            moved = true
            var n = root.entries.length
            var a = Math.atan2(dy, dx) + Math.PI / 2
            if (a < 0) a += 2 * Math.PI
            root.hot = Math.round(a / (2 * Math.PI) * n) % n
        }
        onReleased: {
            if (root.hot >= 0) root.chosen(root.hot)
            else if (!moved) root.tapped()
            root.hot = -1
        }
        onCanceled: root.hot = -1
        onWheel: (wheel) => { wheel.accepted = true }
    }
}
