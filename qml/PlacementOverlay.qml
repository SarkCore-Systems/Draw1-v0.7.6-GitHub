// Draw1 - Copyright (c) 2025-2026 SarkCore Systems and Karl J. Fox.
// SPDX-License-Identifier: LicenseRef-Draw1-Free-Community-No-Resale
//
 
import QtQuick

// Handles shown around an image that is being placed:
//   drag inside the box   move
//   drag a corner         resize (keeps the proportions)
//   drag the round knob   rotate (hold Shift for 15-degree steps)
Item {
    id: root
    property var canvas
    anchors.fill: parent
    visible: app.placing && !app.meshTransforming

    // centre of the image on screen; the extra terms make it follow pan / zoom / rotate of the view
    readonly property point centre: {
        var dependsOn = [canvas.zoom, canvas.viewRotation, canvas.viewOffset]
        return canvas.canvasToItem(app.placementCenter)
    }
    function here(area, mouse) { return area.mapToItem(root, mouse.x, mouse.y) }
    function distance(p) { return Math.max(1, Math.sqrt((p.x - centre.x) * (p.x - centre.x) + (p.y - centre.y) * (p.y - centre.y))) }
    function angle(p) { return Math.atan2(p.y - centre.y, p.x - centre.x) * 180 / Math.PI }

    Item {
        id: box
        objectName: "placementBox"
        width: Math.max(2, app.placementWidth * app.placementScale * canvas.zoom)
        height: Math.max(2, app.placementHeight * app.placementScale * canvas.zoom)
        x: root.centre.x - width / 2
        y: root.centre.y - height / 2
        rotation: app.placementRotation + canvas.viewRotation

        Rectangle { // outline: dark + light so it shows on any picture
            anchors.fill: parent
            color: "transparent"
            border.color: Qt.rgba(0, 0, 0, 0.55)
            border.width: 1
            Rectangle {
                anchors.fill: parent
                anchors.margins: 1
                color: "transparent"
                border.color: Theme.accent
                border.width: 1
            }
        }

        MouseArea { // move
            objectName: "placeMove"
            anchors.fill: parent
            cursorShape: pressed ? Qt.ClosedHandCursor : Qt.SizeAllCursor
            preventStealing: true
            property point start
            property point startCentre
            onPressed: (mouse) => { start = root.here(this, mouse); startCentre = app.placementCenter }
            onPositionChanged: (mouse) => {
                if (!pressed) return
                var p = root.here(this, mouse)
                var d = canvas.itemDeltaToCanvas(Qt.point(p.x - start.x, p.y - start.y))
                app.setPlacement(startCentre.x + d.x, startCentre.y + d.y, app.placementScale, app.placementRotation)
            }
            onWheel: (wheel) => { wheel.accepted = false }
        }

        Rectangle { // stem to the rotate knob
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.bottom: parent.top
            width: 1
            height: 26
            color: Theme.accent
        }
        Rectangle { // rotate knob
            id: knob
            objectName: "placeRotate"
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.bottom: parent.top
            anchors.bottomMargin: 20
            width: 16
            height: 16
            radius: 8
            color: rotateArea.pressed ? Theme.accent : "#ffffff"
            border.color: Qt.rgba(0, 0, 0, 0.7)
            border.width: 1
            MouseArea {
                id: rotateArea
                anchors.fill: parent
                anchors.margins: -9
                cursorShape: Qt.CrossCursor
                preventStealing: true
                property real startAngle: 0
                property real startRotation: 0
                onPressed: (mouse) => { startAngle = root.angle(root.here(this, mouse)); startRotation = app.placementRotation }
                onPositionChanged: (mouse) => {
                    if (!pressed) return
                    var r = startRotation + root.angle(root.here(this, mouse)) - startAngle
                    if (mouse.modifiers & Qt.ShiftModifier) r = Math.round(r / 15) * 15
                    app.setPlacement(app.placementCenter.x, app.placementCenter.y, app.placementScale, r)
                }
            }
        }

        Repeater { // corner handles
            model: 4
            delegate: Rectangle {
                required property int index
                objectName: "placeCorner" + index
                x: (index % 2 === 0 ? 0 : box.width) - width / 2
                y: (index < 2 ? 0 : box.height) - height / 2
                width: 12
                height: 12
                radius: Math.min(Theme.radius, 3)
                color: cornerArea.pressed ? Theme.accent : "#ffffff"
                border.color: Qt.rgba(0, 0, 0, 0.7)
                border.width: 1
                MouseArea {
                    id: cornerArea
                    anchors.fill: parent
                    anchors.margins: -10
                    cursorShape: (parent.index === 0 || parent.index === 3) ? Qt.SizeFDiagCursor : Qt.SizeBDiagCursor
                    preventStealing: true
                    property real startDistance: 1
                    property real startScale: 1
                    onPressed: (mouse) => { startDistance = root.distance(root.here(this, mouse)); startScale = app.placementScale }
                    onPositionChanged: (mouse) => {
                        if (!pressed) return
                        var s = startScale * root.distance(root.here(this, mouse)) / startDistance
                        app.setPlacement(app.placementCenter.x, app.placementCenter.y, s, app.placementRotation)
                    }
                }
            }
        }
    }
}
