// Draw1 - Copyright (c) 2025-2026 SarkCore Systems and Karl J. Fox.
// SPDX-License-Identifier: LicenseRef-Draw1-Free-Community-No-Resale
import QtQuick
import QtQuick.Controls

MouseArea {
    id: grip
    required property QtObject popup
    required property string key
    required property real defaultWidth
    required property real defaultHeight
    required property real minWidth
    required property real minHeight
    property bool centred: true
    property real wantedWidth: defaultWidth
    property real wantedHeight: defaultHeight
    property point startPointer
    property size startSize
    readonly property real roomWidth: popup.parent ? popup.parent.width - (centred ? 24 : popup.x + 6) : defaultWidth
    readonly property real roomHeight: popup.parent ? popup.parent.height - (centred ? 24 : popup.y + 6) : defaultHeight
    parent: popup.contentItem ? popup.contentItem.parent : null
    objectName: key + "_resizeGrip"
    anchors.right: parent ? parent.right : undefined
    anchors.bottom: parent ? parent.bottom : undefined
    z: 100
    width: 16; height: 16
    preventStealing: true
    cursorShape: Qt.SizeFDiagCursor
    hoverEnabled: true
    onPressed: {
        startPointer = Qt.point(pointer.globalX(), pointer.globalY())
        startSize = Qt.size(popup.width, popup.height)
    }
    onPositionChanged: {
        if (!pressed) return
        const factor = centred ? 2 : 1
        wantedWidth = Math.max(minWidth, Math.min(roomWidth, startSize.width + factor * (pointer.globalX()-startPointer.x)))
        wantedHeight = Math.max(minHeight, Math.min(roomHeight, startSize.height + factor * (pointer.globalY()-startPointer.y)))
    }
    function save() {
        prefs.setValue("layout/" + key + "_w", Math.round(wantedWidth))
        prefs.setValue("layout/" + key + "_h", Math.round(wantedHeight))
    }
    onReleased: save()
    onDoubleClicked: { wantedWidth = defaultWidth; wantedHeight = defaultHeight; save() }
    Component.onCompleted: {
        wantedWidth = Math.max(minWidth, Number(prefs.value("layout/" + key + "_w", defaultWidth)) || defaultWidth)
        wantedHeight = Math.max(minHeight, Number(prefs.value("layout/" + key + "_h", defaultHeight)) || defaultHeight)
    }
    Connections {
        target: prefs
        function onLayoutReset() { grip.wantedWidth = grip.defaultWidth; grip.wantedHeight = grip.defaultHeight }
    }
    Rectangle {
        anchors.centerIn: parent
        rotation: -45; width: 12; height: 2; color: Theme.textDim
    }
}
