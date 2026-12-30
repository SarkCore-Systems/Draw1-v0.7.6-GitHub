// Draw1 - Copyright (c) 2025-2026 SarkCore Systems and Karl J. Fox.
// SPDX-License-Identifier: LicenseRef-Draw1-Free-Community-No-Resale
//

import QtQuick
import QtQuick.Controls

Column {
    id: root
    objectName: "colourLayoutEditor"
    spacing: 4
    property int dropRow: -1
    property string draggedTool: ""
    readonly property int rowHeight: 30
    readonly property var names: ({
        wheel: qsTr("Colour wheel"),
        picker: qsTr("Hex and eyedropper"),
        recent: qsTr("Recent colours"),
        main: qsTr("Main colours"),
        palettes: qsTr("Palettes"), cmyk: qsTr("CMYK")
    })
    component ReorderButton: IconButton {
        width: 22; height: 25; iconSize: 13
        activeFocusOnTab: enabled
        Accessible.role: Accessible.Button
        Accessible.name: tip
        Keys.onReturnPressed: clicked()
        Keys.onSpacePressed: clicked()
    }

    Text {
        width: parent.width
        wrapMode: Text.WordWrap
        text: qsTr("Drag tools into order. Tick the ones you want to show.")
        color: Theme.textDim
        font.pixelSize: Theme.fontSmall
    }
    Column {
        id: rows
        width: parent.width
        spacing: root.spacing
        Repeater {
            model: colourWorkspace.toolOrder
            delegate: Rectangle {
                id: tool
                required property string modelData
                required property int index
                width: rows.width
                height: root.rowHeight
                radius: Theme.radius
                color: index === root.dropRow ? Theme.accentSoft : Theme.field
                border.color: index === root.dropRow ? Theme.accentLine : Theme.stroke
                Row {
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    anchors.margins: 3
                    spacing: 3

                    Item {
                        width: 22
                        height: 25
                        Icon { anchors.centerIn: parent; name: "grip"; size: 14; tint: Theme.textDim }
                        MouseArea {
                            objectName: "colourToolGrip_" + tool.modelData
                            anchors.fill: parent
                            hoverEnabled: true
                            preventStealing: true
                            cursorShape: pressed ? Qt.ClosedHandCursor : Qt.OpenHandCursor
                            onPressed: {
                                root.draggedTool = tool.modelData
                                root.dropRow = tool.index
                            }
                            onPositionChanged: (mouse) => {
                                if (pressed) {
                                    const p = mapToItem(rows, mouse.x, mouse.y)
                                    root.dropRow = Math.max(0, Math.min(colourWorkspace.toolOrder.length - 1,
                                                                     Math.floor(p.y / (root.rowHeight + rows.spacing))))
                                }
                            }
                            onReleased: (mouse) => {
                                const p = mapToItem(rows, mouse.x, mouse.y)
                                const id = root.draggedTool
                                const to = root.dropRow
                                root.dropRow = -1
                                root.draggedTool = ""
                                if (p.x >= 0 && p.x <= rows.width && p.y >= 0 && p.y <= rows.height)
                                    colourWorkspace.moveTool(id, to, true)
                            }
                            onCanceled: {
                                root.dropRow = -1
                                root.draggedTool = ""
                            }
                        }
                    }
                    CheckBox {
                        objectName: "colourToolVisible_" + tool.modelData
                        width: rows.width - 85
                        height: 25
                        text: root.names[tool.modelData]
                        font.pixelSize: Theme.fontSmall
                        palette.windowText: Theme.text
                        palette.text: Theme.text
                        leftPadding: 0
                        spacing: 4
                        checked: !colourWorkspace.hiddenTools.includes(tool.modelData)
                        onToggled: colourWorkspace.setToolShown(tool.modelData, checked)
                    }
                    ReorderButton {
                        enabled: tool.index > 0
                        icon: "up"
                        tip: qsTr("Move %1 up").arg(root.names[tool.modelData])
                        onClicked: colourWorkspace.moveTool(tool.modelData, tool.index - 1, false)
                    }
                    ReorderButton {
                        enabled: tool.index + 1 < colourWorkspace.toolOrder.length
                        icon: "down"
                        tip: qsTr("Move %1 down").arg(root.names[tool.modelData])
                        onClicked: colourWorkspace.moveTool(tool.modelData, tool.index + 1, false)
                    }
                }
            }
        }
    }
    TextButton {
        text: qsTr("Reset tools")
        onClicked: colourWorkspace.resetTools()
    }
}
