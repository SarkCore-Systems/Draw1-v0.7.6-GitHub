// Draw1 - Copyright (c) 2025-2026 SarkCore Systems and Karl J. Fox.
// SPDX-License-Identifier: LicenseRef-Draw1-Free-Community-No-Resale
//
 
import QtQuick
import QtQuick.Window

// Passive pixel rulers. Values describe the canvas coordinate crossing each ruler.
Item {
    id: root
    property var drawingCanvas
    property real topInset: 0
    property real leftInset: 0
    enabled: false
    readonly property int revision: drawingCanvas ? drawingCanvas.viewRevision : 0
    readonly property point topOrigin: { let unused = revision; return drawingCanvas.itemToCanvas(Qt.point(0, topInset + 13)) }
    readonly property point topNext: { let unused = revision; return drawingCanvas.itemToCanvas(Qt.point(1, topInset + 13)) }
    readonly property point leftOrigin: { let unused = revision; return drawingCanvas.itemToCanvas(Qt.point(leftInset + 24, 0)) }
    readonly property point leftNext: { let unused = revision; return drawingCanvas.itemToCanvas(Qt.point(leftInset + 24, 1)) }
    readonly property string horizontalAxis: Math.abs(topNext.x - topOrigin.x) >= Math.abs(topNext.y - topOrigin.y) ? "X" : "Y"
    readonly property string verticalAxis: Math.abs(leftNext.y - leftOrigin.y) >= Math.abs(leftNext.x - leftOrigin.x) ? "Y" : "X"

    function spacing(value) {
        if (!isFinite(value) || value <= 0) return 1
        let power = Math.pow(10, Math.floor(Math.log(value) / Math.LN10))
        let n = value / power
        return (n <= 1 ? 1 : n <= 2 ? 2 : n <= 5 ? 5 : 10) * power
    }
    function labels(ctx, horizontal, start, delta, length) {
        if (!isFinite(start) || !isFinite(delta) || Math.abs(delta) < 1e-12) return
        let step = spacing(Math.abs(delta) * 70)
        let last = start + delta * length
        let low = Math.min(start, last), high = Math.max(start, last)
        let value = Math.ceil(low / step) * step
        let digits = Math.max(0, Math.min(6, -Math.floor(Math.log(step) / Math.LN10)))
        ctx.strokeStyle = Theme.stroke
        ctx.fillStyle = Theme.text
        ctx.font = "10px sans-serif"
        for (let i = 0; i < 2000 && value <= high + step * 1e-8; ++i, value += step) {
            let pos = (value - start) / delta
            if ((horizontal && pos < leftInset + 48) || (!horizontal && pos < topInset + 26)) continue
            let text = (Math.abs(value) < step * 1e-8 ? 0 : value).toFixed(digits)
            ctx.beginPath()
            if (horizontal) {
                ctx.moveTo(pos + 0.5, topInset + 18); ctx.lineTo(pos + 0.5, topInset + 26)
                ctx.textAlign = "left"; ctx.fillText(text, pos + 2, topInset + 15)
            } else {
                ctx.moveTo(leftInset + 40, pos + 0.5); ctx.lineTo(leftInset + 48, pos + 0.5)
                ctx.textAlign = "right"; ctx.fillText(text, leftInset + 38, pos + 4)
            }
            ctx.stroke()
        }
    }

    Canvas {
        id: paintArea
        anchors.fill: parent
        onPaint: {
            let ctx = getContext("2d")
            ctx.reset()
            ctx.clearRect(0, 0, width, height)
            ctx.fillStyle = Theme.panel
            ctx.fillRect(0, root.topInset, width, 26)
            ctx.fillRect(root.leftInset, 0, 48, height)
            ctx.fillStyle = Theme.text
            ctx.font = "9px sans-serif"
            ctx.textAlign = "left"
            ctx.fillText(root.horizontalAxis + "/" + root.verticalAxis + " px", root.leftInset + 2, root.topInset + 12)
            const topStart = root.horizontalAxis === "X" ? root.topOrigin.x : root.topOrigin.y
            const topDelta = root.horizontalAxis === "X" ? root.topNext.x - root.topOrigin.x : root.topNext.y - root.topOrigin.y
            const leftStart = root.verticalAxis === "Y" ? root.leftOrigin.y : root.leftOrigin.x
            const leftDelta = root.verticalAxis === "Y" ? root.leftNext.y - root.leftOrigin.y : root.leftNext.x - root.leftOrigin.x
            root.labels(ctx, true, topStart, topDelta, width)
            root.labels(ctx, false, leftStart, leftDelta, height)
        }
        onWidthChanged: requestPaint()
        onHeightChanged: requestPaint()
        Connections { target: root; function onRevisionChanged() { paintArea.requestPaint() } }
        Connections {
            target: root
            function onTopInsetChanged() { paintArea.requestPaint() }
            function onLeftInsetChanged() { paintArea.requestPaint() }
        }
        Connections {
            target: Theme
            function onTextChanged() { paintArea.requestPaint() }
            function onPanelChanged() { paintArea.requestPaint() }
        }
    }
}
