// Draw1 - Copyright (c) 2025-2026 SarkCore Systems and Karl J. Fox.
// SPDX-License-Identifier: LicenseRef-Draw1-Free-Community-No-Resale
//
 
import QtQuick
import QtQuick.Controls
import QtQuick.Window

// Every reset in Draw1: a red button that first asks. The warning says what will be put
// back and that it cannot be undone; if it is left alone it fades away after five
// seconds and nothing happens.
Item {
    id: root
    property string text: ""        // empty = a small round-arrow button
    property string what: ""        // what goes back, for the warning ("the panel layout")
    property string tip: ""
    property int iconSize: 14
    property bool fitInsidePanel: false
    readonly property bool asking: warning.opened
    signal confirmed()

    implicitWidth: text !== "" ? label.implicitWidth + 34 : 26
    implicitHeight: text !== "" ? 30 : 26
    width: implicitWidth
    height: implicitHeight

    Rectangle {
        anchors.fill: parent
        radius: Theme.radius
        color: area.pressed ? "#9e1c1c" : (area.containsMouse || warning.opened ? "#e53935" : "#c62828")
        border.color: "#ef5350"
    }
    Icon {
        x: root.text !== "" ? 9 : (parent.width - size) / 2
        anchors.verticalCenter: parent.verticalCenter
        name: "reset"
        size: root.text !== "" ? 13 : root.iconSize
        tint: "#ffffff"
    }
    Text {
        id: label
        visible: root.text !== ""
        x: 26
        anchors.verticalCenter: parent.verticalCenter
        text: root.text
        color: "#ffffff"
        font.pixelSize: Theme.fontNormal
        font.weight: Font.DemiBold
    }
    MouseArea {
        id: area
        anchors.fill: parent
        hoverEnabled: true
        onClicked: warning.open()
    }
    ToolTip.visible: area.containsMouse && root.tip !== "" && !warning.opened
    ToolTip.delay: 650
    ToolTip.text: root.tip

    Popup {
        id: warning
        objectName: root.objectName + "_warning"
        y: root.height + 6
        x: root.fitInsidePanel ? root.width - width : 0
        width: root.fitInsidePanel ? Math.min(208, root.Window.window ? Math.max(140, root.Window.window.width - 16) : 208) : 300
        margins: 8
        padding: 12
        closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
        // five seconds to answer, then it fades away by itself (the pointer over it holds it)
        property real left: 1.0
        onAboutToShow: { opacity = 1.0; left = 1.0; countdown.restart() }
        onClosed: { countdown.stop(); fadeOut.stop() }
        NumberAnimation on left {
            id: countdown
            running: false
            from: 1.0; to: 0.0
            duration: 5000
            paused: hold.hovered && running
            onFinished: fadeOut.start()
        }
        NumberAnimation {
            id: fadeOut
            target: warning
            property: "opacity"
            to: 0.0
            duration: 900
            onFinished: warning.close()
        }
        background: Rectangle {
            radius: Theme.radius
            color: Theme.panel
            border.width: 2
            border.color: "#e53935"
            Rectangle { // time left
                anchors.bottom: parent.bottom
                anchors.bottomMargin: 3
                x: 3
                height: 3
                radius: 1.5
                width: (parent.width - 6) * warning.left
                color: "#e53935"
            }
        }
        contentItem: Column {
            spacing: 10
            HoverHandler { id: hold }
            Row {
                spacing: 10
                Rectangle {
                    width: 26; height: 26; radius: 13
                    color: "#c62828"
                    Text { anchors.centerIn: parent; text: "!"; color: "white"; font.pixelSize: 15; font.weight: Font.Bold }
                }
                Text {
                    width: Math.max(0, warning.availableWidth - 36)
                    wrapMode: Text.Wrap
                    text: (root.what !== "" ? qsTr("Reset %1?").arg(root.what) : qsTr("Reset this?"))
                          + "\n" + qsTr("This cannot be undone.")
                    color: Theme.text
                    font.pixelSize: Theme.fontNormal
                }
            }
            Row {
                spacing: 8
                anchors.right: parent.right
                TextButton {
                    objectName: root.objectName + "_cancel"
                    text: qsTr("Keep it")
                    onClicked: warning.close()
                }
                Rectangle {
                    objectName: root.objectName + "_confirm"
                    width: yes.implicitWidth + 26
                    height: 30
                    radius: Theme.radius
                    color: yesArea.pressed ? "#9e1c1c" : (yesArea.containsMouse ? "#e53935" : "#c62828")
                    Text { id: yes; anchors.centerIn: parent; text: qsTr("Reset"); color: "white"; font.pixelSize: Theme.fontNormal; font.weight: Font.DemiBold }
                    MouseArea {
                        id: yesArea
                        anchors.fill: parent
                        hoverEnabled: true
                        onClicked: { warning.close(); root.confirmed() }
                    }
                }
            }
        }
    }
}
