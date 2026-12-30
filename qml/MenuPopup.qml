// Draw1 - Copyright (c) 2025-2026 SarkCore Systems and Karl J. Fox.
// SPDX-License-Identifier: LicenseRef-Draw1-Free-Community-No-Resale
//
 
import QtQuick
import QtQuick.Controls

Popup {
    id: root
    property bool fullScreen: false
    property bool showRulers: false
    signal chosen(string action)
    padding: 5
    width: 286
    background: Panel { solid: true }

    readonly property var entries: [
        { icon: "new", label: qsTr("New picture…"), keys: "Ctrl+N", action: "new" },
        { icon: "open", label: qsTr("Open…"), keys: "Ctrl+O", action: "open" },
        { icon: "save", label: qsTr("Save"), keys: "Ctrl+S", action: "save" },
        { icon: "save", label: qsTr("Save as…"), keys: "Ctrl+Shift+S", action: "saveas" },
        { icon: "export", label: qsTr("Export picture…"), keys: "Ctrl+Shift+E", action: "export" },
        { icon: "export", label: qsTr("Export as PDF…"), keys: "", action: "exportpdf" },
        { icon: "gallery", label: qsTr("Gallery…"), keys: "Ctrl+G", action: "gallery" },
        { icon: "save", label: qsTr("Save to the gallery"), keys: "", action: "savegallery" },
        { icon: "library", label: qsTr("Brush library…"), keys: "", action: "library" },
        { icon: "image", label: qsTr("Add image on a new layer…"), keys: "Ctrl+Shift+I", action: "import" },
        { icon: "image", label: qsTr("Open reference image…"), keys: "", action: "reference" },
        { rule: true },
        { icon: "close", label: qsTr("Clear layer"), keys: "Del", action: "clear" },
        { icon: "", label: qsTr("Convert layer to greyscale"), keys: "", action: "greyscale" },
        { icon: "", label: qsTr("Draw a grid…"), keys: "", action: "handgrid" },
        { icon: "panels", label: qsTr("Hide the interface"), keys: "Tab", action: "hideui" },
        { icon: "", label: qsTr("Show rulers"), keys: "Ctrl+Shift+R", action: "rulers" },
        { icon: "", label: qsTr("Toggle straight ruler"), keys: "Ctrl+Alt+R", action: "straightRuler" },
        { icon: "fullscreen", label: qsTr("Full screen"), keys: "F11", action: "fullscreen" },
        { rule: true },
        { icon: "settings", label: qsTr("Settings…"), keys: "Ctrl+,", action: "settings" },
        { icon: "info", label: qsTr("About Draw1"), keys: "", action: "about" }
    ]

    contentItem: Column {
        Repeater {
            model: root.entries
            delegate: Item {
                id: entry
                required property var modelData
                readonly property bool rule: modelData.rule === true
                width: root.width - 10
                height: rule ? 9 : 30
                Rectangle {
                    visible: entry.rule
                    anchors.verticalCenter: parent.verticalCenter
                    x: 6
                    width: parent.width - 12
                    height: 1
                    color: Theme.stroke
                }
                Rectangle {
                    visible: !entry.rule
                    anchors.fill: parent
                    radius: Theme.radius
                    color: mArea.containsMouse ? Theme.hover : "transparent"
                    Icon { id: mIcon; anchors.verticalCenter: parent.verticalCenter; x: 8; name: entry.rule ? "" : entry.modelData.icon; size: 17; tint: entry.modelData.action === "save" ? Theme.success : Theme.text }
                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        anchors.left: mIcon.right; anchors.leftMargin: 10
                        text: entry.rule ? "" : (entry.modelData.action === "fullscreen" && root.fullScreen ? qsTr("Leave full screen") : entry.modelData.action === "rulers" && root.showRulers ? qsTr("Hide rulers") : entry.modelData.label)
                        color: Theme.text; font.pixelSize: Theme.fontNormal
                    }
                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        anchors.right: parent.right; anchors.rightMargin: 10
                        text: entry.rule ? "" : entry.modelData.keys; color: Theme.textDim; font.pixelSize: Theme.fontSmall
                    }
                    MouseArea {
                        id: mArea
                        objectName: entry.rule ? "" : "menu_" + entry.modelData.action
                        anchors.fill: parent
                        hoverEnabled: true
                        onClicked: { root.close(); root.chosen(entry.modelData.action) }
                    }
                }
            }
        }
    }
}
