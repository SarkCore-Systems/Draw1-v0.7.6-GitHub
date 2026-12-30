// Draw1 - Copyright (c) 2025-2026 SarkCore Systems and Karl J. Fox.
// SPDX-License-Identifier: LicenseRef-Draw1-Free-Community-No-Resale
//

import QtQuick
import QtQuick.Controls
import Draw1 1.0

Popup {
    id: root
    objectName: "quickColourWheelPopup"
    width: Math.max(1, Math.min(grip.wantedWidth, grip.roomWidth))
    height: Math.max(1, Math.min(grip.wantedHeight, grip.roomHeight))
    PopupResizeGrip {
        id: grip; popup: root; key: "quickWheel"
        defaultWidth: 224; defaultHeight: 238; minWidth: 194; minHeight: 200
        centred: false
    }
    padding: 8
    focus: !pinned
    modal: !pinned
    dim: false
    closePolicy: pinned ? Popup.NoAutoClose : Popup.CloseOnEscape | Popup.CloseOnPressOutside
    background: Panel { solid: true }
    property bool pinned: prefs.flag("colourWorkspace/wheelPinned", false)
    readonly property real edge: 6

    function placeAt(px, py) {
        if (!parent) return
        if (!Number.isFinite(px)) px = edge
        if (!Number.isFinite(py)) py = edge
        x = Math.max(0, Math.min(Math.max(0, parent.width - width - edge), px))
        y = Math.max(0, Math.min(Math.max(0, parent.height - height - edge), py))
    }
    function openAt(point) {
        if (!parent || !colourWorkspace.enabled) return
        if (pinned && opened) {
            close()
            return
        }
        if (pinned) {
            placeAt(Number(prefs.value("colourWorkspace/wheelX", edge)),
                    Number(prefs.value("colourWorkspace/wheelY", edge)))
        } else {
            const inside = point.x >= 0 && point.x < parent.width && point.y >= 0 && point.y < parent.height
            const px = inside ? point.x : parent.width / 2
            const py = inside ? point.y : parent.height / 2
            // Keep the grip away from the tip so the wheel itself is near it.
            placeAt(px - width / 2, py - height / 2)
        }
        open()
    }
    function savePosition() {
        if (pinned) {
            prefs.setValue("colourWorkspace/wheelX", Math.round(x))
            prefs.setValue("colourWorkspace/wheelY", Math.round(y))
        }
    }
    Connections {
        target: root.parent
        function onWidthChanged() { if (root.visible) root.placeAt(root.x, root.y) }
        function onHeightChanged() { if (root.visible) root.placeAt(root.x, root.y) }
    }
    Connections {
        target: colourWorkspace
        function onEnabledChanged() { if (!colourWorkspace.enabled) root.close() }
    }
    contentItem: Column {
        spacing: 4
        Item {
            height: 24
            width: parent.width
            Text {
                x: 17
                anchors.verticalCenter: parent.verticalCenter
                text: qsTr("Quick colour wheel")
                font.pixelSize: Theme.fontSmall
                color: Theme.text
            }
            Icon { anchors.verticalCenter: parent.verticalCenter; name: "grip"; size: 13; tint: Theme.textDim }
            MouseArea {
                objectName: "quickWheelGrip"
                anchors.left: parent.left
                anchors.right: controls.left
                height: parent.height
                enabled: root.pinned
                preventStealing: true
                cursorShape: pressed ? Qt.ClosedHandCursor : Qt.OpenHandCursor
                property point pressPoint: Qt.point(0, 0)
                property point start: Qt.point(0, 0)
                onPressed: (mouse) => {
                    pressPoint = mapToItem(root.parent, mouse.x, mouse.y)
                    start = Qt.point(root.x, root.y)
                }
                onPositionChanged: (mouse) => {
                    if (!pressed) return
                    const point = mapToItem(root.parent, mouse.x, mouse.y)
                    root.placeAt(start.x + point.x - pressPoint.x, start.y + point.y - pressPoint.y)
                }
                onReleased: root.savePosition()
                onCanceled: root.savePosition()
            }
            Row {
                id: controls
                anchors.right: parent.right
                IconButton {
                    id: pinButton
                    objectName: "quickWheelPin"
                    width: 25; height: 24; iconSize: 15
                    icon: "pin"
                    checked: root.pinned
                    tip: checked ? qsTr("Unpin colour wheel") : qsTr("Pin colour wheel")
                    activeFocusOnTab: true
                    Accessible.role: Accessible.Button
                    Accessible.name: tip
                    function togglePin() {
                        root.pinned = !root.pinned
                        prefs.setValue("colourWorkspace/wheelPinned", root.pinned)
                        root.savePosition()
                    }
                    Keys.onReturnPressed: togglePin()
                    Keys.onSpacePressed: togglePin()
                    onClicked: togglePin()
                }
                IconButton {
                    objectName: "quickWheelClose"
                    width: 25; height: 24; iconSize: 15
                    icon: "close"
                    tip: qsTr("Close colour wheel")
                    activeFocusOnTab: true
                    Accessible.role: Accessible.Button
                    Accessible.name: tip
                    Keys.onReturnPressed: root.close()
                    Keys.onSpacePressed: root.close()
                    onClicked: root.close()
                }
            }
        }
        ColorWheel {
            objectName: "quickColourWheel"
            width: parent.width
            height: root.availableHeight - 28
            hue: app.hue
            saturation: app.saturation
            value: app.value
            onEdited: (h, s, v) => app.setHsv(h, s, v)
            onEditFinished: if (!root.pinned) root.close()
        }
    }
}
