// Draw1 - Copyright (c) 2025-2026 SarkCore Systems and Karl J. Fox.
// SPDX-License-Identifier: LicenseRef-Draw1-Free-Community-No-Resale
//
 
import QtQuick

// Labelled on/off switch.
Item {
    id: root
    property string label: ""
    property bool checked: false
    signal toggled(bool checked)

    implicitHeight: 26
    implicitWidth: row.width
    height: implicitHeight

    Row {
        id: row
        spacing: 9
        anchors.verticalCenter: parent.verticalCenter
        Rectangle {
            width: 32
            height: 18
            radius: Theme.radius
            anchors.verticalCenter: parent.verticalCenter
            color: root.checked ? Theme.accent : Theme.field
            border.color: root.checked ? Theme.accent : Theme.stroke
            Rectangle {
                width: 12
                height: 12
                radius: Theme.radius - 1
                y: 3
                x: root.checked ? 17 : 3
                color: root.checked ? Theme.accentText : Theme.textDim
                Behavior on x { NumberAnimation { duration: 90 } }
            }
        }
        Text {
            anchors.verticalCenter: parent.verticalCenter
            text: root.label
            color: Theme.text
            font.pixelSize: Theme.fontNormal
        }
    }
    MouseArea {
        anchors.fill: parent
        onClicked: root.toggled(!root.checked)
    }
}
