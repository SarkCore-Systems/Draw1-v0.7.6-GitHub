// Draw1 - Copyright (c) 2025-2026 SarkCore Systems and Karl J. Fox.
// SPDX-License-Identifier: LicenseRef-Draw1-Free-Community-No-Resale
//
 
import QtQuick

Rectangle {
    id: root
    property string text: ""
    property bool primary: false
    signal clicked()

    implicitWidth: label.implicitWidth + 26
    implicitHeight: 30
    width: implicitWidth
    height: implicitHeight
    radius: Theme.radius
    color: primary ? (area.pressed ? Qt.darker(Theme.accent, 1.15) : Theme.accent)
                   : (area.pressed ? Theme.pressed : (area.containsMouse ? Theme.hover : Theme.field))
    border.color: primary ? Theme.accent : Theme.stroke

    Text {
        id: label
        anchors.centerIn: parent
        text: root.text
        color: root.primary ? Theme.accentText : Theme.text
        font.pixelSize: Theme.fontNormal
        font.weight: root.primary ? Font.DemiBold : Font.Normal
    }
    MouseArea {
        id: area
        anchors.fill: parent
        hoverEnabled: true
        onClicked: root.clicked()
    }
}
