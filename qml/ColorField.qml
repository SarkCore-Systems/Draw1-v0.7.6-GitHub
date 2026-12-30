// Draw1 - Copyright (c) 2025-2026 SarkCore Systems and Karl J. Fox.
// SPDX-License-Identifier: LicenseRef-Draw1-Free-Community-No-Resale
//
 
import QtQuick

// One theme colour: a swatch, an editable hex code, and a button that copies
// the current paint colour into it. Emits edited("#rrggbb" or "#aarrggbb").
Item {
    id: root
    property string label: ""
    property color value: "#000000"
    property bool changed: false       // true when the user has overridden the theme's own value
    signal edited(string hex)

    implicitHeight: 28
    height: implicitHeight

    function hexOf(c) {
        var s = c.toString()
        return s.toUpperCase()
    }
    function accept(text) {
        var t = text.trim()
        if (t.charAt(0) !== "#") t = "#" + t
        if (/^#([0-9a-fA-F]{6}|[0-9a-fA-F]{8})$/.test(t)) { root.edited(t.toLowerCase()); return true }
        return false
    }

    Text {
        anchors.verticalCenter: parent.verticalCenter
        width: 84
        text: root.label
        elide: Text.ElideRight
        color: root.changed ? Theme.text : Theme.textDim
        font.pixelSize: Theme.fontNormal
        font.weight: root.changed ? Font.DemiBold : Font.Normal
    }
    Rectangle { // swatch on a checker so see-through colours read correctly
        id: swatch
        x: 88
        anchors.verticalCenter: parent.verticalCenter
        width: 26
        height: 22
        radius: Math.min(Theme.radius, 6)
        color: "#ffffff"
        border.color: Theme.stroke
        clip: true
        Rectangle { x: 13; y: 0; width: 13; height: 11; color: "#c8c8c8" }
        Rectangle { x: 0; y: 11; width: 13; height: 11; color: "#c8c8c8" }
        Rectangle { anchors.fill: parent; radius: parent.radius; color: root.value; border.color: Theme.stroke }
    }
    Rectangle {
        x: 120
        anchors.verticalCenter: parent.verticalCenter
        width: 84
        height: 24
        radius: Theme.radius
        color: Theme.field
        border.color: input.activeFocus ? Theme.accent : Theme.stroke
        TextInput {
            id: input
            objectName: root.objectName !== "" ? root.objectName + "_hex" : ""
            anchors.fill: parent
            anchors.leftMargin: 7
            anchors.rightMargin: 4
            verticalAlignment: TextInput.AlignVCenter
            color: Theme.text
            selectionColor: Theme.accent
            selectedTextColor: Theme.accentText
            font.pixelSize: Theme.fontSmall
            maximumLength: 9
            selectByMouse: true
            clip: true
            inputMethodHints: Qt.ImhNoPredictiveText
            text: root.hexOf(root.value)
            onEditingFinished: {
                root.accept(text)
                text = Qt.binding(function() { return root.hexOf(root.value) })
                focus = false
            }
        }
    }
    IconButton {
        x: 206
        anchors.verticalCenter: parent.verticalCenter
        width: 26; height: 26; iconSize: 15
        icon: "picker"
        tip: qsTr("Use the current paint colour")
        onClicked: root.edited(app.colorHex.toLowerCase())
    }
}
