// Draw1 - Copyright (c) 2025-2026 SarkCore Systems and Karl J. Fox.
// SPDX-License-Identifier: LicenseRef-Draw1-Free-Community-No-Resale
//

import QtQuick
import QtQuick.Controls
import Draw1 1.0

FloatingPanel {
    id: root
    objectName: "referenceViewer"
    panelId: "referenceImage"
    title: qsTr("Reference image")
    minimumWidth: 204
    defaultWidth: 210
    bodyHeight: Math.min(330, Math.max(160, roomH - Theme.headerHeight - 88))
    defaultOffX: 248
    defaultOffY: 66
    resizable: true
    property bool panelOpen: false
    shown: panelOpen
    signal chooseImage()
    onCloseRequested: panelOpen = false

    function loadImage(url) {
        if (!/^(file|content):/i.test(String(url))) return
        panelOpen = true
        collapsed = false
        view.fit()
        picture.source = url
    }

    Row {
        id: controls
        x: 8
        y: 6
        spacing: 6
        TextButton {
            objectName: "referenceOpenButton"
            text: qsTr("Open…")
            activeFocusOnTab: true
            Accessible.role: Accessible.Button
            Accessible.name: qsTr("Open reference image")
            Keys.onReturnPressed: root.chooseImage()
            Keys.onSpacePressed: root.chooseImage()
            onClicked: root.chooseImage()
        }
        TextButton {
            objectName: "referenceFitButton"
            text: qsTr("Fit")
            enabled: view.ready
            activeFocusOnTab: enabled
            Accessible.role: Accessible.Button
            Accessible.name: qsTr("Fit reference image")
            Keys.onReturnPressed: view.fit()
            Keys.onSpacePressed: view.fit()
            onClicked: view.fit()
        }
        Text {
            anchors.verticalCenter: parent.verticalCenter
            visible: view.ready
            text: qsTr("%1% of fit").arg(Math.round(view.zoom * 100))
            color: Theme.textDim
            font.pixelSize: Theme.fontSmall
        }
        Text {
            anchors.verticalCenter: parent.verticalCenter
            visible: view.ready && root.width >= 325
            text: qsTr("Right-click picks colour")
            color: Theme.textDim
            font.pixelSize: Theme.fontSmall
        }
    }

    Rectangle {
        id: view
        objectName: "referenceViewport"
        anchors.top: controls.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.margins: 6
        color: Theme.workspace
        border.color: Theme.stroke
        radius: Theme.radius
        clip: true

        readonly property bool ready: picture.status === ReferenceImage.Ready
        readonly property real fitScale: ready ? Math.min(width / Math.max(1, picture.implicitWidth),
                                                           height / Math.max(1, picture.implicitHeight)) : 0
        property real zoom: 1
        property real panX: 0
        property real panY: 0

        function fit() {
            zoom = 1
            panX = 0
            panY = 0
        }
        function panTo(x, y) {
            const limitX = Math.max(0, (picture.width - width) / 2)
            const limitY = Math.max(0, (picture.height - height) / 2)
            panX = Math.max(-limitX, Math.min(limitX, x))
            panY = Math.max(-limitY, Math.min(limitY, y))
        }
        function zoomAt(factor, x, y) {
            const next = Math.max(1, Math.min(16, zoom * factor))
            if (!ready || next === zoom) return
            const ratio = next / zoom
            const nextX = (x - width / 2) * (1 - ratio) + panX * ratio
            const nextY = (y - height / 2) * (1 - ratio) + panY * ratio
            zoom = next
            panTo(nextX, nextY)
        }
        onWidthChanged: if (ready) panTo(panX, panY)
        onHeightChanged: if (ready) panTo(panX, panY)
        onReadyChanged: if (ready) fit()

        ReferenceImage {
            id: picture
            objectName: "displayedReferenceImage"
            // The same scale in both dimensions keeps the decoded image's aspect ratio.
            width: implicitWidth * view.fitScale * view.zoom
            height: implicitHeight * view.fitScale * view.zoom
            x: (view.width - width) / 2 + view.panX
            y: (view.height - height) / 2 + view.panY
        }
        Text {
            anchors.centerIn: parent
            width: Math.max(0, parent.width - 24)
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.WordWrap
            visible: !view.ready
            text: picture.source.toString() === "" ? qsTr("Choose an image with Open above.")
                : (picture.status === ReferenceImage.Error ? qsTr("Could not open the image. Choose another file.")
                                                 : qsTr("Opening reference image…"))
            color: Theme.text
            font.pixelSize: Theme.fontNormal
        }
        MouseArea {
            objectName: "referenceMouseArea"
            anchors.fill: parent
            acceptedButtons: Qt.LeftButton | Qt.MiddleButton | Qt.RightButton
            preventStealing: true
            id: sampleArea
            Component.onCompleted: picture.setSamplingCursor(sampleArea, view.ready)
            Connections { target: view; function onReadyChanged() { picture.setSamplingCursor(sampleArea, view.ready) } }
            property real lastX: 0
            property real lastY: 0
            onPressed: (mouse) => {
                lastX = mouse.x
                lastY = mouse.y
            }
            onPositionChanged: (mouse) => {
                if (!(pressedButtons & (Qt.LeftButton | Qt.MiddleButton)) || !view.ready) return
                view.panTo(view.panX + mouse.x - lastX, view.panY + mouse.y - lastY)
                lastX = mouse.x
                lastY = mouse.y
            }
            onWheel: (wheel) => {
                const delta = wheel.pixelDelta.y !== 0 ? wheel.pixelDelta.y / 45 : wheel.angleDelta.y / 120
                if (delta !== 0) view.zoomAt(Math.pow(1.2, delta), wheel.x, wheel.y)
                wheel.accepted = true
            }
            onClicked: (mouse) => {
                if (mouse.button !== Qt.RightButton || !view.ready) return
                const point = mapToItem(picture, mouse.x, mouse.y)
                const colour = picture.colourAt(point.x, point.y)
                if (colour !== "") app.setColorHex(colour)
            }
            onDoubleClicked: (mouse) => {
                if (mouse.button !== Qt.RightButton) view.fit()
            }
        }
    }
}
