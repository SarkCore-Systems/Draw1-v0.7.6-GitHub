// Draw1 - Copyright (c) 2025-2026 SarkCore Systems and Karl J. Fox.
// SPDX-License-Identifier: LicenseRef-Draw1-Free-Community-No-Resale
//
 
import QtQuick

// Soft drop shadow for the item it is placed in. Size and offset follow the
// theme's "height above the canvas" (elevation); `lift` adds to it.
BorderImage {
    id: root
    property real cornerRadius: Theme.radius
    property real lift: 0
    property bool round: false      // circles (pucks) get an exact-size shadow, not a stretched tile
    readonly property real height3d: Theme.elevation + lift
    readonly property int blurPx: Math.round(Math.min(56, 1 + height3d * 1.7))
    readonly property int offsetPx: Math.round(Math.min(32, height3d * 0.6))
    readonly property int corner: Math.max(0, Math.min(96, Math.round(cornerRadius)))
    readonly property int edge: round ? 0 : blurPx + corner + offsetPx + 2      // must match ShadowProvider::render

    z: -1
    visible: Theme.shadowAlpha > 0.005 && height3d > 0.2
    x: -blurPx
    y: -blurPx + offsetPx
    width: parent.width + 2 * blurPx
    height: parent.height + 2 * blurPx
    border.left: edge; border.right: edge; border.top: edge; border.bottom: edge
    source: (round ? "image://shadow/round/" + Math.round(parent.width) : "image://shadow/" + corner)
            + "/" + blurPx + "/" + offsetPx + "/" + Theme.shadowColor.toString().substring(1)
    opacity: Theme.shadowAlpha
    smooth: true
    cache: true
}
