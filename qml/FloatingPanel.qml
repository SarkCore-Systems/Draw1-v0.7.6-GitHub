// Draw1 - Copyright (c) 2025-2026 SarkCore Systems and Karl J. Fox.
// SPDX-License-Identifier: LicenseRef-Draw1-Free-Community-No-Resale
//
 
import QtQuick
import QtQuick.Window

// A titled panel: drag it by the title bar, fold it with the arrow, close it with the x.
// Drag it past the edge of the main window (or press the pop-out button) and it becomes
// a small window of its own that can sit anywhere, including on a second screen.
Movable {
    id: root
    property string title: ""
    property bool collapsed: false
    property real bodyHeight: 100
    property bool shown: true          // the user has this panel open
    property bool chromeVisible: true  // false while the whole interface is hidden (Tab)
    // Top and bottom edges change height. Side edges change width.
    property bool resizable: true
    property bool opaqueBody: false
    property real defaultWidth: 240
    property real userWidth: 0
    property real minimumWidth: defaultWidth
    property real minimumBodyHeight: 120
    property real userHeight: 0        // 0 = as tall as its contents
    readonly property real minHeight: Theme.headerHeight + minimumBodyHeight
    readonly property real bodyNow: collapsed ? 0 : (userHeight > 0 ? userHeight - Theme.headerHeight : bodyHeight)
    default property alias content: body.data
    signal closeRequested()

    width: Math.min(Math.max(minimumWidth, userWidth || defaultWidth),
                    Math.max(120, detached ? Screen.desktopAvailableWidth - 24 : areaW - 16))
    height: Math.min(Math.max(minHeight, Theme.headerHeight + bodyNow),
                     Math.max(Theme.headerHeight + 80, detached ? Screen.desktopAvailableHeight - 48 : areaH - 16))

    // ---- resizing by the top or bottom edge, up to the edge of the window (or of the
    // screen, for a panel floating outside the window)
    property real _gy0: 0
    property real _top0: 0
    property real _h0: 0
    function resizeStart(globalY) {
        _gy0 = globalY
        _top0 = detached ? outY : (hostWindow ? hostWindow.y : 0) + y
        _h0 = height
        dragging = true
    }
    function resizeTo(globalY, topEdge, screenTop, screenBottom) {
        var d = globalY - _gy0
        var limTop = detached ? screenTop : (hostWindow ? hostWindow.y : 0)
        var limBottom = detached ? screenBottom : limTop + areaH
        var top = _top0, h = _h0
        if (topEdge) {
            top = Math.max(limTop, Math.min(_top0 + _h0 - minHeight, _top0 + d))
            h = _h0 - (top - _top0)
        } else {
            h = Math.max(minHeight, Math.min(limBottom - _top0, _h0 + d))
        }
        if (detached && outWindow) // top and height in one step, so the bottom edge stays still
            outWindow.setGeometry(outWindow.x, Math.round(top), outWindow.width, Math.round(h))
        userHeight = Math.round(h)
        if (detached) outY = Math.round(top)
        else place(x, top - limTop)
    }
    // back to as tall as its contents
    function resetHeight() {
        userHeight = 0
        if (panelId !== "") prefs.setValue("layout/" + panelId + "_h", 0)
        save()
    }
    function resizeEnd() {
        dragging = false
        if (panelId !== "") prefs.setValue("layout/" + panelId + "_h", Math.round(userHeight))
        save()
    }
    component Edge: MouseArea {
        property bool topEdge: false
        z: 20
        visible: root.resizable && !root.collapsed
        height: 7
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.leftMargin: 10
        anchors.rightMargin: 10
        hoverEnabled: true
        preventStealing: true
        cursorShape: Qt.SizeVerCursor
        // the pointer's place on the desktop (a window being resized under it would shift
        // positions measured inside it)
        onPressed: root.resizeStart(pointer.globalY())
        onPositionChanged: { if (pressed) root.resizeTo(pointer.globalY(), topEdge, Screen.virtualY, Screen.virtualY + Screen.height) }
        onReleased: root.resizeEnd()
        onCanceled: root.resizeEnd()
        onDoubleClicked: root.resetHeight()
        Rectangle { // a small grip line shows where to take hold
            anchors.centerIn: parent
            width: 34
            height: 2
            radius: 1
            color: Theme.textDim
            opacity: parent.containsMouse || parent.pressed ? 0.9 : 0.0
        }
    }
    component SideEdge: MouseArea {
        property bool leftEdge: false
        objectName: root.panelId + (leftEdge ? "_leftEdge" : "_rightEdge")
        z: 21
        visible: root.resizable && !root.collapsed
        width: 9
        anchors.right: leftEdge ? undefined : parent.right
        anchors.left: leftEdge ? parent.left : undefined
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        anchors.topMargin: Theme.headerHeight
        cursorShape: Qt.SizeHorCursor
        hoverEnabled: true
        preventStealing: true
        property real startPointer: 0
        property real startWidth: 0
        property real startLeft: 0
        onPressed: {
            startPointer = pointer.globalX()
            startWidth = root.width
            startLeft = root.detached ? root.outX : root.x
            root.dragging = true
        }
        onPositionChanged: {
            if (!pressed) return
            const leftLimit = root.detached ? Screen.virtualX : 0
            const rightLimit = root.detached ? Screen.virtualX + Screen.width : root.areaW
            const maximum = leftEdge ? startLeft + startWidth - leftLimit : rightLimit - startLeft
            const delta = pointer.globalX() - startPointer
            root.userWidth = Math.round(Math.max(root.minimumWidth, Math.min(maximum, startWidth + (leftEdge ? -delta : delta))))
            const left = leftEdge ? startLeft + startWidth - root.width : startLeft
            if (!root.detached) root.place(left, root.y)
            else if (leftEdge) root.outX = left
        }
        function finish() {
            root.dragging = false
            prefs.setValue("layout/" + root.panelId + "_w", root.userWidth)
            root.save()
        }
        onReleased: finish()
        onCanceled: finish()
        onDoubleClicked: { root.userWidth = 0; finish() }
        Rectangle {
            anchors.centerIn: parent
            width: 2; height: 32; radius: 1
            color: Theme.textDim
            opacity: parent.containsMouse ? 0.9 : 0.4
        }
    }
    SideEdge { leftEdge: true }
    SideEdge {}
    Edge { objectName: root.panelId + "_topEdge"; topEdge: true; anchors.top: parent.top; anchors.topMargin: -3 }
    Edge { objectName: root.panelId + "_bottomEdge"; anchors.bottom: parent.bottom; anchors.bottomMargin: -3 }
    visible: shown
    outWindow: toolWindow

    // The panel's own window, used while it is outside the main window. It belongs to the
    // main window: it stays in front of it, and hides and closes with it.
    Window {
        id: toolWindow
        objectName: root.panelId + "_window"
        transientParent: root.hostWindow
        flags: Qt.Tool | Qt.FramelessWindowHint
        title: root.title
        color: Theme.panel
        x: root.outX
        y: root.outY
        width: root.width
        height: root.height
        visible: root.detached && root.shown && root.chromeVisible && root.hostWindow !== null && root.hostWindow.visible
                 && !screenPicker.active // out of the way while a colour is picked from the screen
        onXChanged: root.windowMoved()
        onYChanged: root.windowMoved()
    }
    function setCollapsed(c) {
        collapsed = c
        if (panelId !== "") prefs.setValue("layout/" + panelId + "_folded", c)
    }
    Component.onCompleted: {
        if (panelId === "") return
        const w = Number(prefs.value("layout/" + panelId + "_w", 0))
        if (resizable && w >= minimumWidth && w < 20000) userWidth = w
        collapsed = prefs.flag("layout/" + panelId + "_folded", false)
        var h = parseInt(prefs.value("layout/" + panelId + "_h", 0))
        if (resizable && !isNaN(h) && h >= minHeight && h < 20000) userHeight = h
    }
    Connections {
        target: prefs
        function onLayoutReset() { root.collapsed = false; root.userHeight = 0; root.userWidth = 0 }
    }

    Panel {
        objectName: root.panelId + "_surface"
        anchors.fill: parent
        backdrop: !root.detached && !root.opaqueBody
        color: root.opaqueBody ? Theme.panel : (root.detached ? Theme.panel : Theme.panelFill)
        elevated: !root.detached
        radius: root.detached ? 0 : Theme.radius
        backdropX: root.x
        backdropY: root.y
        lift: root.dragging ? 8 : 0          // a panel rises a little while you carry it
        border.color: root.tearing || (root.detached && root.dockPreviewVisible)
                      ? Theme.accent : (root.dragging ? Theme.accentLine : Theme.stroke)
        border.width: root.tearing || (root.detached && root.dockPreviewVisible) ? 2 : Theme.borderWidth
    }
    // Shown while the pointer is outside the main window with the panel in hand.
    // It is drawn inside the panel on purpose: opening another window in the middle of a drag
    // can make the system end the drag.
    Rectangle {
        objectName: root.panelId + "_dropHint"
        z: 50
        visible: root.tearing
        anchors.horizontalCenter: parent.horizontalCenter
        y: Theme.headerHeight + 6
        width: Math.min(parent.width - 12, hintText.implicitWidth + 18)
        height: hintText.implicitHeight + 10
        radius: Theme.radius
        color: Theme.accent
        Text {
            id: hintText
            anchors.centerIn: parent
            width: Math.min(implicitWidth, root.width - 30)
            wrapMode: Text.Wrap
            horizontalAlignment: Text.AlignHCenter
            text: qsTr("Let go to float it outside the window")
            color: Theme.accentText
            font.pixelSize: Theme.fontSmall
            font.weight: Font.DemiBold
        }
    }

    Item { // title bar
        id: header
        x: 1
        y: 1
        width: parent.width - 2
        height: Theme.headerHeight - 1

        Rectangle { // rounded on top, square where it meets the body
            anchors.fill: parent
            radius: Math.max(0, Theme.radius - 1)
            color: root.opaqueBody ? Theme.header : Theme.headerFill
            Rectangle {
                visible: !root.collapsed && !Theme.glassy
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                height: parent.radius
                color: root.opaqueBody ? Theme.header : Theme.headerFill
            }
        }
        Rectangle {
            visible: !root.collapsed
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            height: 1
            color: Theme.stroke
        }
        DragHandle {
            objectName: root.panelId + "_title"
            anchors.fill: parent
            mover: root
            onDoubleClicked: root.setCollapsed(!root.collapsed)
        }
        Icon {
            x: 4
            anchors.verticalCenter: parent.verticalCenter
            name: "grip"
            size: 14
            tint: Theme.textDim
            opacity: 0.7
        }
        Text {
            x: 22
            anchors.verticalCenter: parent.verticalCenter
            text: root.title
            color: Theme.text
            font.pixelSize: Theme.fontTitle
            font.weight: Font.DemiBold
        }
        Row {
            anchors.right: parent.right
            anchors.rightMargin: 2
            anchors.verticalCenter: parent.verticalCenter
            IconButton {
                objectName: root.panelId + "_popout"
                visible: root.detachable
                width: 22; height: 22; iconSize: 13
                icon: root.detached ? "dock" : "popout"
                // (no pop-up hints on the title bar of a floating panel: its window is small, and a
                // hint would open on top of the buttons)
                tip: root.detached ? "" : qsTr("Float outside the window")
                onClicked: root.detached ? root.dock() : root.popOut()
            }
            IconButton {
                width: 22; height: 22; iconSize: 14
                icon: root.collapsed ? "chevron" : "chevronup"
                tip: root.detached ? "" : (root.collapsed ? qsTr("Unfold") : qsTr("Fold"))
                onClicked: root.setCollapsed(!root.collapsed)
            }
            IconButton {
                width: 22; height: 22; iconSize: 13
                icon: "close"
                tip: root.detached ? "" : qsTr("Close panel")
                onClicked: root.closeRequested()
            }
        }
    }

    Item {
        id: body
        x: 1
        y: Theme.headerHeight
        width: parent.width - 2
        height: Math.max(0, parent.height - Theme.headerHeight - 1)
        visible: !root.collapsed
        clip: true
    }
}
