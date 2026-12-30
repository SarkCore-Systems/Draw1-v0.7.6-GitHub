// Draw1 - Copyright (c) 2025-2026 SarkCore Systems and Karl J. Fox.
// SPDX-License-Identifier: LicenseRef-Draw1-Free-Community-No-Resale
//
 
import QtQuick
import QtQuick.Controls
import QtQuick.Window

Popup {
    id: root
    modal: true
    focus: true
    anchors.centerIn: parent
    width: Math.min(400, parent ? parent.width - 24 : 400)
    padding: 16
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
    background: Panel { solid: true }
    Overlay.modal: Rectangle { color: Qt.rgba(0, 0, 0, 0.55) }

    property int canvasW: 1920
    property int canvasH: 1080
    property int backgroundChoice: 0   // 0 white, 1 paper, 2 current colour
    property int presetIndex: 1
    signal paperRequested(string sheet, int dpi, bool horizontal)
    signal createRequested(int width, int height, color background)

    readonly property var presets: [
        { name: qsTr("This screen"), w: Math.round(Screen.width * Screen.devicePixelRatio), h: Math.round(Screen.height * Screen.devicePixelRatio) },
        { name: qsTr("HD 16:9"), w: 1920, h: 1080 },
        { name: qsTr("Sketch pad 4:3"), w: 2048, h: 1536 },
        { name: qsTr("Square"), w: 2048, h: 2048 },
        { name: qsTr("A4, 300 dpi"), w: 2480, h: 3508 },
        { name: qsTr("4K 16:9"), w: 3840, h: 2160 }
    ]

    function clampSize(v) { v = parseInt(v); return isNaN(v) ? 1024 : Math.max(16, Math.min(8192, v)) }
    function orientInputs() {
        const w = clampSize(wInput.text), h = clampSize(hInput.text)
        const horizontal = standardLayout.currentIndex === 0
        wInput.text = horizontal ? Math.max(w, h) : Math.min(w, h)
        hInput.text = horizontal ? Math.min(w, h) : Math.max(w, h)
    }
    function create() {
        var bg = backgroundChoice === 0 ? "#ffffff" : (backgroundChoice === 1 ? "#f6f1e7" : app.color)
        orientInputs()
        var requestedWidth = clampSize(wInput.text)
        var requestedHeight = clampSize(hInput.text)
        close()
        createRequested(requestedWidth, requestedHeight, bg)
    }
    // On a screen with more pixels than HD, "This screen" is offered first: a picture smaller
    // than the screen has to be stretched to fill the window, which makes it look soft.
    Component.onCompleted: {
        if (presets[0].w > 1920 || presets[0].h > 1200) {
            presetIndex = 0
            canvasW = Math.min(8192, presets[0].w)
            canvasH = Math.min(8192, presets[0].h)
        }
    }
    onOpened: { standardLayout.currentIndex = canvasW >= canvasH ? 0 : 1; wInput.text = canvasW; hInput.text = canvasH }

    contentItem: Column {
        spacing: 12

        Text { text: qsTr("New picture"); color: Theme.text; font.pixelSize: 15; font.weight: Font.DemiBold }

        Row {
            spacing: 4
            ComboBox { id: paperSize; objectName: "printPaperSize"; width: 70; model: ["A3", "A2"]; Accessible.name: qsTr("Print paper size") }
            ComboBox { id: paperDpi; objectName: "printPaperDpi"; width: 112; model: ["300", "600", "1200", "2400"]; displayText: currentText + " DPI"; Accessible.name: qsTr("Print resolution") }
            TextButton {
                objectName: "startPaperButton"
                text: qsTr("Start paper picture")
                onClicked: { root.close(); root.paperRequested(paperSize.currentText, Number(paperDpi.currentText), standardLayout.currentIndex === 0) }
            }
        }

        Column {
            width: parent.width
            spacing: 2
            Repeater {
                model: root.presets
                delegate: Rectangle {
                    required property int index
                    required property var modelData
                    width: parent.width
                    height: 28
                    radius: Theme.radius
                    color: root.presetIndex === index ? Theme.accentSoft : (pArea.containsMouse ? Theme.hover : "transparent")
                    border.color: root.presetIndex === index ? Theme.accentLine : "transparent"
                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        anchors.left: parent.left; anchors.leftMargin: 10
                        text: parent.modelData.name; color: Theme.text; font.pixelSize: Theme.fontNormal
                    }
                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        anchors.right: parent.right; anchors.rightMargin: 10
                        text: (standardLayout.currentIndex === 0 ? Math.max(parent.modelData.w, parent.modelData.h) : Math.min(parent.modelData.w, parent.modelData.h))
                              + " × " + (standardLayout.currentIndex === 0 ? Math.min(parent.modelData.w, parent.modelData.h) : Math.max(parent.modelData.w, parent.modelData.h))
                        color: Theme.textDim; font.pixelSize: Theme.fontNormal
                    }
                    MouseArea {
                        id: pArea
                        anchors.fill: parent
                        hoverEnabled: true
                        onClicked: { root.presetIndex = parent.index; wInput.text = parent.modelData.w; hInput.text = parent.modelData.h; root.orientInputs() }
                    }
                }
            }
        }

        Row {
            spacing: 8
            Text { anchors.verticalCenter: parent.verticalCenter; text: qsTr("Picture layout (also paper)"); color: Theme.textDim; font.pixelSize: Theme.fontNormal }
            ComboBox {
                id: standardLayout
                objectName: "newPictureLayout"
                width: 132
                model: [qsTr("Horizontal"), qsTr("Vertical")]
                Accessible.name: qsTr("Picture layout")
                onActivated: root.orientInputs()
            }
        }

        Row {
            spacing: 8
            Text { anchors.verticalCenter: parent.verticalCenter; text: qsTr("Width"); color: Theme.textDim; font.pixelSize: Theme.fontNormal }
            Rectangle {
                width: 84; height: 32; radius: Theme.radius; color: Theme.field
                border.color: wInput.activeFocus ? Theme.accent : Theme.stroke
                TextInput {
                    id: wInput
                    objectName: "newWidth"
                    anchors.fill: parent; anchors.margins: 8
                    color: Theme.text; font.pixelSize: Theme.fontNormal
                    validator: IntValidator { bottom: 1; top: 8192 }
                    inputMethodHints: Qt.ImhDigitsOnly
                    selectByMouse: true
                    onTextEdited: root.presetIndex = -1
                }
            }
            Text { anchors.verticalCenter: parent.verticalCenter; text: qsTr("Height"); color: Theme.textDim; font.pixelSize: Theme.fontNormal }
            Rectangle {
                width: 84; height: 32; radius: Theme.radius; color: Theme.field
                border.color: hInput.activeFocus ? Theme.accent : Theme.stroke
                TextInput {
                    id: hInput
                    objectName: "newHeight"
                    anchors.fill: parent; anchors.margins: 8
                    color: Theme.text; font.pixelSize: Theme.fontNormal
                    validator: IntValidator { bottom: 1; top: 8192 }
                    inputMethodHints: Qt.ImhDigitsOnly
                    selectByMouse: true
                    onTextEdited: root.presetIndex = -1
                }
            }
            Text { anchors.verticalCenter: parent.verticalCenter; text: qsTr("px (max 8192)"); color: Theme.textDim; font.pixelSize: Theme.fontSmall }
        }

        Row {
            spacing: 8
            Text { anchors.verticalCenter: parent.verticalCenter; text: qsTr("Paper"); color: Theme.textDim; font.pixelSize: Theme.fontNormal }
            Repeater {
                model: [ { label: qsTr("White"), c: "#ffffff" }, { label: qsTr("Cream"), c: "#f6f1e7" }, { label: qsTr("Current colour"), c: "" } ]
                delegate: Rectangle {
                    required property int index
                    required property var modelData
                    height: 32
                    width: chipRow.width + 20
                    radius: Theme.radius
                    color: Theme.field
                    border.color: root.backgroundChoice === index ? Theme.accent : Theme.stroke
                    Row {
                        id: chipRow
                        anchors.centerIn: parent
                        spacing: 6
                        Rectangle { width: 14; height: 14; radius: 7; anchors.verticalCenter: parent.verticalCenter; color: modelData.c === "" ? app.color : modelData.c; border.color: Theme.stroke }
                        Text { anchors.verticalCenter: parent.verticalCenter; text: modelData.label; color: Theme.text; font.pixelSize: Theme.fontSmall + 1 }
                    }
                    MouseArea { anchors.fill: parent; onClicked: root.backgroundChoice = parent.index }
                }
            }
        }

        Text {
            width: parent.width
            wrapMode: Text.WordWrap
            text: qsTr("Starting a new picture replaces the one that is open. Save it first if you want to keep it.")
            color: Theme.textDim
            font.pixelSize: Theme.fontSmall
        }

        Row {
            spacing: 8
            anchors.right: parent.right
            TextButton { text: qsTr("Cancel"); onClicked: root.close() }
            TextButton { objectName: "createCanvasButton"; text: qsTr("Create"); primary: true; onClicked: root.create() }
        }
    }
}
