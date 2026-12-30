// Draw1 - Copyright (c) 2025-2026 SarkCore Systems and Karl J. Fox.
// SPDX-License-Identifier: LicenseRef-Draw1-Free-Community-No-Resale
//
 
import QtQuick

// A surface that floats over the canvas: soft shadow underneath, optional
// see-through "glass" body that blurs the picture behind it, light top edge.
// Swallows input so nothing leaks through to the canvas.
Rectangle {
    id: root
    property bool elevated: true
    property bool solid: false        // menus and dialogs stay nearly opaque so they are easy to read
    property bool backdrop: false     // true for panels that sit over the canvas
    property real backdropX: 0        // this panel's position in the window
    property real backdropY: 0
    property real lift: 0             // extra height while being dragged

    color: solid ? Theme.popupFill : Theme.panelFill
    radius: Theme.radius
    border.color: Theme.stroke
    border.width: Theme.borderWidth

    readonly property bool blurOn: backdrop && !solid && Theme.glassy && Theme.blur > 0.01
                                   && Theme.backdropSource !== null
                                   && GraphicsInfo.api !== GraphicsInfo.Software

    Shadow { visible: root.elevated && Theme.shadowAlpha > 0.005 && height3d > 0.2; cornerRadius: root.radius; lift: root.lift }

    // Glass: the sharp picture is hidden by a workspace-coloured sheet, then a
    // shrunken (= blurred) copy of the canvas is drawn on top, then the tint.
    Rectangle {
        z: -0.6
        visible: root.blurOn
        anchors.fill: parent
        radius: root.radius
        color: Theme.workspace
    }
    ShaderEffectSource {
        z: -0.5
        visible: root.blurOn
        anchors.fill: parent
        anchors.margins: Math.max(1, Math.round(root.radius / 3))
        sourceItem: root.blurOn ? Theme.backdropSource : null
        sourceRect: Qt.rect(root.backdropX + anchors.margins, root.backdropY + anchors.margins, width, height)
        readonly property real shrink: 1 + Theme.blur * 17
        textureSize: Qt.size(Math.max(2, Math.round(width / shrink)), Math.max(2, Math.round(height / shrink)))
        smooth: true
        // keep still while the picture is being worked on; catches up a moment after
        live: !(Theme.glassStill && Theme.backdropSource && Theme.backdropSource.interacting)
        recursive: false
    }
    Rectangle { // light edge: makes the panel read as a raised sheet
        visible: Theme.highlight > 0.01
        anchors.fill: parent
        anchors.margins: root.border.width
        radius: Math.max(0, root.radius - root.border.width)
        color: "transparent"
        border.width: 1
        border.color: Qt.rgba(Theme.highlightLine.r, Theme.highlightLine.g, Theme.highlightLine.b, Theme.highlightLine.a * 0.45)
        Rectangle {
            x: root.radius
            y: 0
            width: Math.max(0, parent.width - 2 * root.radius)
            height: 1
            color: Theme.highlightLine
        }
    }
    MouseArea {
        anchors.fill: parent
        acceptedButtons: Qt.AllButtons
        hoverEnabled: true
        preventStealing: true
        onWheel: (wheel) => { wheel.accepted = true }
    }
}
