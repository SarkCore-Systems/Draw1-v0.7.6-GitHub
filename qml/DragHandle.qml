// Draw1 - Copyright (c) 2025-2026 SarkCore Systems and Karl J. Fox.
// SPDX-License-Identifier: LicenseRef-Draw1-Free-Community-No-Resale
//
 
import QtQuick

// The part of a Movable you grab. Fill it over a title bar or a grip.
MouseArea {
    id: root
    property Item mover        // the Movable to drag
    preventStealing: true
    hoverEnabled: true
    cursorShape: pressed ? Qt.ClosedHandCursor : Qt.OpenHandCursor
    acceptedButtons: Qt.LeftButton
    onPressed: (mouse) => {
        var p = mapToItem(null, mouse.x, mouse.y)
        mover.dragStart(p.x, p.y)
    }
    onPositionChanged: (mouse) => {
        if (!pressed) return
        var p = mapToItem(null, mouse.x, mouse.y)
        mover.dragMove(p.x, p.y)
    }
    onReleased: mover.dragEnd()
    onCanceled: mover.dragCancel ? mover.dragCancel() : mover.dragEnd()
    onWheel: (wheel) => { wheel.accepted = true }

    // When the operating system takes over the drag of a floating panel it also keeps the
    // mouse release to itself. Without this the title bar would go on believing it is held
    // down, and would swallow the next click meant for a button. Switching off for a moment
    // makes it let go.
    Connections {
        target: root.mover
        ignoreUnknownSignals: true
        function onSystemMoveStarted() {
            root.enabled = false
            letGo.restart()
        }
    }
    Timer { id: letGo; interval: 1; onTriggered: root.enabled = true }
}
