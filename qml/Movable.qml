// Draw1 - Copyright (c) 2025-2026 SarkCore Systems and Karl J. Fox.
// SPDX-License-Identifier: LicenseRef-Draw1-Free-Community-No-Resale
//
 
import QtQuick
import QtQuick.Window

// Anything the user can drag around the window. The position is remembered
// relative to the nearest window edges, so a panel parked on the right stays
// on the right when the window is resized, and is saved between runs.
//
// A `detachable` Movable can also leave the main window: drag it past the edge
// (or press its pop-out button) and it lives in a small window of its own, which
// can sit anywhere on the desktop or on another screen. FloatingPanel supplies
// that window (`outWindow`).
Item {
    id: root
    property string panelId: ""

    // where it sits until the user moves it
    property real defaultOffX: 8
    property real defaultOffY: 8
    property bool defaultRight: false
    property bool defaultBottom: false
    property bool defaultCenterX: false

    // where it sits now
    property real offX: defaultOffX
    property real offY: defaultOffY
    property bool alignRight: defaultRight
    property bool alignBottom: defaultBottom
    property bool centerX: defaultCenterX
    property bool dragging: false

    // Optional magnetic grouping. Only items that opt into the same group attract each other.
    property string snapGroup: ""
    property real snapGap: 8
    property real snapThreshold: 20
    property bool dockPreviewVisible: false
    property real dockPreviewX: 0
    property real dockPreviewY: 0
    property bool restoredPlacement: false

    Rectangle {
        parent: root.homeParent
        x: root.dockPreviewX
        y: root.dockPreviewY
        width: root.width
        height: root.height
        z: 1000
        visible: root.dragging && !root.detached && root.dockPreviewVisible
        radius: Theme.radius
        color: "transparent"
        border.color: Theme.accent
        border.width: 2
    }

    // ---- leaving the main window --------------------------------------------------
    property bool detachable: false
    property bool detached: false
    property bool tearing: false      // being dragged outside the main window: let go and it detaches
    property var hostWindow: null     // the main window
    property var outWindow: null      // this panel's own window (FloatingPanel provides it)
    property Item homeParent: null    // where it lives inside the main window
    property real outX: 0             // position of its own window on the desktop
    property real outY: 0
    property real ghostX: 0           // where on the desktop it would land if dropped now
    property real ghostY: 0

    // the area it may move in while docked, and the height it may grow to
    readonly property real areaW: homeParent ? homeParent.width : (parent ? parent.width : 0)
    readonly property real areaH: homeParent ? homeParent.height : (parent ? parent.height : 0)
    readonly property real roomH: detached ? Math.max(240, Screen.desktopAvailableHeight - 80) : areaH
    readonly property int edge: 8

    x: detached ? 0 : Math.round(Math.max(0, Math.min(areaW - width, centerX ? (areaW - width) / 2
                                                                             : (alignRight ? areaW - width - offX : offX))))
    y: detached ? 0 : Math.round(Math.max(0, Math.min(areaH - height, alignBottom ? areaH - height - offY : offY)))

    property real _startSceneX: 0
    property real _startSceneY: 0
    property real _startX: 0
    property real _startY: 0

    // The system has taken over the drag. It also swallows the mouse release, so whatever
    // was holding the pointer has to let go by itself (see DragHandle).
    signal systemMoveStarted()

    property var _before: null   // where it sat inside the window when this drag began
    property bool _systemMove: false   // the operating system is moving the panel's window for us
    property bool _askedSystem: false
    property bool _followWindow: false // the window was last moved by the system, so its position is the truth

    // While floating in its own window the panel follows the pointer's place on the desktop
    // (see PointerTracker), and its window is moved at most every 8 ms, in one step.
    property real _gStartX: 0
    property real _gStartY: 0
    property real _winStartX: 0
    property real _winStartY: 0
    property real _wantX: 0
    property real _wantY: 0
    Timer { id: windowMover; interval: 8; onTriggered: root.applyWindowMove() }
    property bool _rescue: false
    Connections {
        target: root._rescue ? pointer : null
        function onMoved() {
            root._wantX = Math.round(root._winStartX + pointer.globalX() - root._gStartX)
            root._wantY = Math.round(root._winStartY + pointer.globalY() - root._gStartY)
            if (!windowMover.running) windowMover.start()
        }
        function onPressedChanged() {
            if (pointer.pressed) return
            root._rescue = false
            root.dragEnd()
        }
    }
    function applyWindowMove() {
        if (!detached) return
        const target = snapDetached(_wantX, _wantY)
        dockPreviewVisible = target.snapped
        if (outWindow && (outWindow.x !== target.x || outWindow.y !== target.y))
            outWindow.setGeometry(target.x, target.y, outWindow.width, outWindow.height)
        outX = target.x
        outY = target.y
    }
    function snapDetached(rawX, rawY) {
        const result = { x: rawX, y: rawY, snapped: false }
        if (snapGroup === "" || !homeParent || !dragging) return result
        const peers = []
        const siblings = homeParent.children
        for (let i = 0; i < siblings.length; ++i) {
            const other = siblings[i]
            if (other && other !== root && other.detached && other.visible && other.snapGroup === snapGroup)
                peers.push(other)
        }
        const screens = Qt.application.screens
        function onScreen(px, py) {
            for (let i = 0; i < screens.length; ++i) {
                const s = screens[i]
                if (px >= s.virtualX && py >= s.virtualY
                        && px + width <= s.virtualX + s.width
                        && py + height <= s.virtualY + s.height) return true
            }
            return screens.length === 0
        }
        function valid(px, py) {
            if (!onScreen(px, py)) return false
            for (const other of peers) {
                if (px < other.outX + other.width + snapGap && px + width + snapGap > other.outX
                        && py < other.outY + other.height + snapGap && py + height + snapGap > other.outY)
                    return false
            }
            return true
        }
        const overlap = !valid(rawX, rawY)
        const candidates = []
        for (let i = 0; i < screens.length; ++i) {
            const s = screens[i]
            candidates.push({x:s.virtualX + edge, y:rawY}, {x:s.virtualX + s.width - width - edge, y:rawY},
                            {x:rawX, y:s.virtualY + edge}, {x:rawX, y:s.virtualY + s.height - height - edge})
        }
        for (const other of peers) {
            candidates.push({x:other.outX + other.width + snapGap, y:other.outY},
                            {x:other.outX - width - snapGap, y:other.outY},
                            {x:other.outX, y:other.outY + other.height + snapGap},
                            {x:other.outX, y:other.outY - height - snapGap})
        }
        let bestDistance = Infinity
        for (const candidate of candidates) {
            if (!valid(candidate.x, candidate.y)) continue
            const distance = Math.hypot(candidate.x - rawX, candidate.y - rawY)
            if ((!overlap && distance > snapThreshold) || distance >= bestDistance) continue
            bestDistance = distance
            result.x = Math.round(candidate.x); result.y = Math.round(candidate.y); result.snapped = true
        }
        return result
    }
    function dragStart(sceneX, sceneY) {
        _startSceneX = sceneX; _startSceneY = sceneY; _startX = x; _startY = y
        _gStartX = pointer.globalX(); _gStartY = pointer.globalY()
        _winStartX = outX; _winStartY = outY
        _before = [offX, offY, alignRight, alignBottom, centerX]
        _systemMove = false
        _askedSystem = false
        _followWindow = false
        dragging = true
        dockPreviewVisible = false
    }
    function dragMove(sceneX, sceneY) {
        if (detached) {
            if (_systemMove) return
            // Nothing happens until the pointer has really moved, so a double-click still folds.
            if (!_askedSystem && (Math.abs(sceneX - _startSceneX) > 3 || Math.abs(sceneY - _startSceneY) > 3)) {
                _askedSystem = true
                // Optional (settings file, general/systemPanelMove=true): hand the drag to the
                // operating system, which then moves the window like any other. Off by default
                // because it could only be tried under Wine, where it did not let go of the window.
                if (outWindow && prefs.flag("general/systemPanelMove", false) && outWindow.startSystemMove()) {
                    _systemMove = true
                    _followWindow = true
                    dragging = false
                    systemMoveStarted()
                    return
                }
            }
            if (!_askedSystem) return
            // Move the window ourselves, by how far the pointer has gone on the desktop.
            _wantX = Math.round(_winStartX + pointer.globalX() - _gStartX)
            _wantY = Math.round(_winStartY + pointer.globalY() - _gStartY)
            if (!windowMover.running) windowMover.start()
            return
        }
        place(_startX + sceneX - _startSceneX, _startY + sceneY - _startSceneY)
        snapToGroup(false)
        if (detachable && hostWindow) {
            var slack = 28
            tearing = sceneX < -slack || sceneY < -slack || sceneX > areaW + slack || sceneY > areaH + slack
            ghostX = Math.round(hostWindow.x + sceneX - (_startSceneX - _startX))
            ghostY = Math.round(hostWindow.y + sceneY - (_startSceneY - _startY))
        }
    }
    function dragEnd() {
        if (!detached && !tearing && dockPreviewVisible)
            place(dockPreviewX, dockPreviewY)
        dockPreviewVisible = false
        dragging = false
        _systemMove = false
        if (detached) {
            if (windowMover.running) { windowMover.stop(); applyWindowMove() }
            save()
            return
        }
        if (tearing) {
            tearing = false
            // remember the place it was dragged from, so the dock button puts it back there
            if (_before !== null) {
                offX = _before[0]; offY = _before[1]
                alignRight = _before[2]; alignBottom = _before[3]; centerX = _before[4]
            }
            detachAt(ghostX, ghostY)
            return
        }
        save()
    }
    // The system took the pointer away mid-drag (for example because Draw1 stopped being the
    // active program for a moment): stay where we are, change nothing else. Taking hold of
    // the panel again carries on from there.
    function dragCancel() {
        // A floating panel's window that becomes the active window at the first click can
        // lose hold of the pointer straight away (seen under Wine). If the button is still
        // down, keep following the pointer anyway until it is let go.
        if (detached && dragging && !_systemMove && pointer.pressed) {
            _rescue = true
            return
        }
        if (windowMover.running) { windowMover.stop(); applyWindowMove() }
        dragging = false
        tearing = false
        dockPreviewVisible = false
        _systemMove = false
        save()
    }
    // The system moved the panel's own window: remember where it is now.
    // (While we move it ourselves this is ignored: the window reports each position a moment
    // late, and following those reports would pull it back to where it was a step ago.)
    function windowMoved() {
        if (!_followWindow || !detached || !outWindow || !outWindow.visible) return
        if (outWindow.x === outX && outWindow.y === outY) return
        outX = outWindow.x
        outY = outWindow.y
        settle.restart()
    }
    Timer { id: settle; interval: 400; onTriggered: root.save() }
    // Put the top-left corner at (nx, ny), snapping to the window edges.
    function place(nx, ny) {
        var maxX = Math.max(0, areaW - width), maxY = Math.max(0, areaH - height)
        nx = Math.max(0, Math.min(maxX, nx))
        ny = Math.max(0, Math.min(maxY, ny))
        if (nx < edge + 10) nx = Math.min(edge, maxX)
        if (ny < edge + 10) ny = Math.min(edge, maxY)
        if (maxX - nx < edge + 10) nx = Math.max(0, maxX - edge)
        if (maxY - ny < edge + 10) ny = Math.max(0, maxY - edge)
        centerX = false
        alignRight = (nx + width / 2) > areaW / 2
        offX = alignRight ? areaW - width - nx : nx
        alignBottom = (ny + height / 2) > areaH / 2
        offY = alignBottom ? areaH - height - ny : ny
    }

    // One solver handles panel edges, neighbouring panels and overlap avoidance.
    // The outline shows the release position without allocating another window.
    function snapToGroup(afterResize) {
        dockPreviewVisible = false
        if (snapGroup === "" || detached || !visible || !homeParent || (!dragging && !afterResize)) return
        const peers = []
        const siblings = homeParent.children
        for (let i = 0; i < siblings.length; ++i) {
            const other = siblings[i]
            if (other && other !== root && other.visible && !other.detached
                    && other.snapGroup === snapGroup && other.width > 0 && other.height > 0)
                peers.push(other)
        }
        const rawX = x, rawY = y
        const maxX = Math.max(0, areaW - width), maxY = Math.max(0, areaH - height)
        function valid(px, py) {
            if (px < 0 || py < 0 || px > maxX || py > maxY) return false
            for (const other of peers) {
                if (px < other.x + other.width + snapGap && px + width + snapGap > other.x
                        && py < other.y + other.height + snapGap && py + height + snapGap > other.y)
                    return false
            }
            return true
        }
        const overlap = !valid(rawX, rawY)
        const candidates = []
        function offer(px, py) { candidates.push({ x: Math.round(px), y: Math.round(py) }) }
        offer(edge, rawY); offer(maxX - edge, rawY)
        offer(rawX, edge); offer(rawX, maxY - edge)
        for (const other of peers) {
            const alignedY = Math.abs(rawY - other.y) <= snapThreshold ? other.y : rawY
            const alignedX = Math.abs(rawX - other.x) <= snapThreshold ? other.x : rawX
            offer(other.x + other.width + snapGap, alignedY)
            offer(other.x - width - snapGap, alignedY)
            offer(alignedX, other.y + other.height + snapGap)
            offer(alignedX, other.y - height - snapGap)
        }
        let best = null, bestDistance = Infinity
        for (const candidate of candidates) {
            if (!valid(candidate.x, candidate.y)) continue
            const distance = Math.hypot(candidate.x - rawX, candidate.y - rawY)
            if ((!overlap && distance > snapThreshold) || distance >= bestDistance) continue
            best = candidate
            bestDistance = distance
        }
        if (best) {
            dockPreviewX = best.x; dockPreviewY = best.y
            dockPreviewVisible = dragging
            if (!overlap || bestDistance <= snapThreshold || afterResize) place(best.x, best.y)
        }
    }
    function fitAfterResize() {
        if (detached || dragging || !homeParent || snapGroup === "") return
        place(x, y)
        snapToGroup(true)
    }
    onAreaWChanged: Qt.callLater(fitAfterResize)
    onAreaHChanged: Qt.callLater(fitAfterResize)

    // ---- detach / dock -------------------------------------------------------------
    // Move into a window of its own, with its top-left corner at this desktop position.
    function detachAt(globalX, globalY) {
        if (!detachable || !outWindow || !homeParent) return false
        outX = Math.round(globalX)
        outY = Math.round(globalY)
        if (!detached) {
            detached = true
            parent = outWindow.contentItem
        }
        save()
        return true
    }
    // Detach without moving: it stays where it is on screen, but is now its own window.
    function popOut() {
        if (!hostWindow) return false
        return detachAt(hostWindow.x + x, hostWindow.y + y)
    }
    function dock() {
        if (!detached || !homeParent) return
        parent = homeParent
        detached = false
        save()
    }
    // True when a window title bar at this desktop position can be reached on some screen.
    function reachable(globalX, globalY) {
        var screens = Qt.application.screens
        for (var i = 0; i < screens.length; i++) {
            var s = screens[i]
            if (globalX + width / 2 >= s.virtualX && globalX + width / 2 <= s.virtualX + s.width
                    && globalY + 10 >= s.virtualY && globalY + 10 <= s.virtualY + s.height)
                return true
        }
        return false
    }

    function save() {
        if (panelId === "") return
        prefs.setValue("layout/" + panelId, [Math.round(offX), Math.round(offY), alignRight ? 1 : 0,
                                             alignBottom ? 1 : 0, centerX ? 1 : 0].join(" "))
        if (detachable)
            prefs.setValue("layout/" + panelId + "_out", detached ? Math.round(outX) + " " + Math.round(outY) : "")
    }
    function load() {
        if (panelId === "") return
        var parts = String(prefs.value("layout/" + panelId, "")).split(" ")
        if (parts.length !== 5) return
        var ox = parseFloat(parts[0]), oy = parseFloat(parts[1])
        if (isNaN(ox) || isNaN(oy) || ox < 0 || oy < 0 || ox > 20000 || oy > 20000) return
        offX = ox; offY = oy
        alignRight = parts[2] === "1"; alignBottom = parts[3] === "1"; centerX = parts[4] === "1"
        restoredPlacement = true
    }
    // A panel that was outside the window last time goes back out, if that place still exists
    // (the second screen may have been unplugged since).
    function loadDetached() {
        if (panelId === "" || !detachable) return
        var parts = String(prefs.value("layout/" + panelId + "_out", "")).split(" ")
        if (parts.length !== 2) return
        var gx = parseFloat(parts[0]), gy = parseFloat(parts[1])
        if (isNaN(gx) || isNaN(gy) || Math.abs(gx) > 100000 || Math.abs(gy) > 100000) return
        if (!reachable(gx, gy)) return
        detachAt(gx, gy)
    }
    function resetPlacement() {
        dock()
        offX = defaultOffX; offY = defaultOffY
        alignRight = defaultRight; alignBottom = defaultBottom; centerX = defaultCenterX
    }

    Component.onCompleted: {
        homeParent = parent
        load()
        Qt.callLater(function() {
            if (!root.restoredPlacement) root.resetPlacement()
            root.loadDetached()
        })
    }
    Connections {
        target: prefs
        function onLayoutReset() { root.resetPlacement() }
    }
}
