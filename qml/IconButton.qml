// Draw1 - Copyright (c) 2025-2026 SarkCore Systems and Karl J. Fox.
// SPDX-License-Identifier: LicenseRef-Draw1-Free-Community-No-Resale
//
 
import QtQuick
import QtQuick.Controls

Item {
    id: root
    property string icon: ""
    property string tip: ""
    property bool checked: false
    property color iconColor: Theme.text
    property int iconSize: 20
    // a word under the icon, shown when Settings > General > "Show labels" is on
    property string label: ""
    readonly property bool labelled: Theme.showLabels && label !== ""
    signal clicked()

    width: labelled ? Math.max(Theme.button, Math.min(46, labelText.implicitWidth + 6)) : Theme.button
    height: Theme.button + (labelled ? Theme.labelHeight : 0)
    opacity: enabled ? 1.0 : 0.38
    Accessible.role: Accessible.Button
    Accessible.name: tip !== "" ? tip : label
    Accessible.checked: checked

    Rectangle {
        objectName: root.objectName + "_highlight"
        anchors.fill: parent
        anchors.margins: 2
        radius: Theme.radius
        color: root.checked ? Qt.rgba(Theme.accent.r, Theme.accent.g, Theme.accent.b, Theme.dark ? 0.38 : 0.24)
                            : (area.pressed ? Theme.pressed : (area.containsMouse ? Theme.hover : "transparent"))
        border.width: root.checked ? 2 : (area.containsMouse ? 1 : 0)
        border.color: root.checked ? Theme.accent : Theme.stroke
    }
    Icon {
        anchors.horizontalCenter: parent.horizontalCenter
        y: ((root.labelled ? root.height - Theme.labelHeight : root.height) - size) / 2
        name: root.icon
        size: root.iconSize
        tint: root.iconColor
    }
    Text {
        id: labelText
        visible: root.labelled
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 3
        width: Math.min(implicitWidth, 44)
        elide: Text.ElideRight
        horizontalAlignment: Text.AlignHCenter
        text: root.label
        color: root.checked ? Theme.text : Theme.textDim
        font.pixelSize: 9
    }
    // The hint goes away as soon as the button is pressed and stays away until the pointer
    // has left. (A hint still open while its button moves into another window - the pop-out
    // button of a panel does exactly that - would close in the middle of the next drag and
    // end that drag.)
    property bool tipSpent: false
    MouseArea {
        id: area
        anchors.fill: parent
        hoverEnabled: true
        onPressed: root.tipSpent = true
        onContainsMouseChanged: if (!containsMouse) root.tipSpent = false
        onClicked: root.clicked()
    }
    ToolTip.visible: area.containsMouse && root.tip !== "" && !root.tipSpent
    ToolTip.delay: 650
    ToolTip.text: root.tip
}
