// Draw1 - Copyright (c) 2025-2026 SarkCore Systems and Karl J. Fox.
// SPDX-License-Identifier: LicenseRef-Draw1-Free-Community-No-Resale
//
 
import QtQuick

// A small name under a puck or a round button, shown with Settings > General > "Show labels".
Rectangle {
    property alias text: label.text
    visible: Theme.showLabels
    anchors.horizontalCenter: parent.horizontalCenter
    anchors.top: parent.bottom
    anchors.topMargin: 1
    width: label.implicitWidth + 10
    height: 15
    radius: Theme.radius
    color: Theme.panelFill
    border.color: Theme.stroke
    z: 10
    Text {
        id: label
        anchors.centerIn: parent
        color: Theme.text
        font.pixelSize: 9
    }
}
