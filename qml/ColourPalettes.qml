// Draw1 - Copyright (c) 2025-2026 SarkCore Systems and Karl J. Fox.
// SPDX-License-Identifier: LicenseRef-Draw1-Free-Community-No-Resale
//

import QtQuick
import QtQuick.Controls

Column {
    id: root
    objectName: "customPalettes"
    spacing: 6
    signal importReference()
    signal openReference()
    readonly property int currentIndex: colourWorkspace.activeIndex
    readonly property var current: colourWorkspace.palettes[currentIndex] || null
    property int selectedSwatch: -1
    onCurrentIndexChanged: {
        selectedSwatch = -1
        removeDialog.close()
        Qt.callLater(tabs.revealActive)
    }

    component PaletteButton: Button {
        id: button
        implicitHeight: 28
        leftPadding: 8
        rightPadding: 8
        font.pixelSize: Theme.fontSmall
        contentItem: Text {
            text: button.text
            textFormat: Text.PlainText
            font: button.font
            elide: Text.ElideRight
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            color: button.enabled ? Theme.text : Theme.textDim
        }
        background: Rectangle {
            radius: Theme.radius
            color: button.checked ? Theme.accentSoft : (button.hovered ? Theme.hover : Theme.field)
            border.color: button.visualFocus || button.checked ? Theme.accentLine : Theme.stroke
        }
    }

    Text { text: qsTr("Palettes"); color: Theme.textDim; font.pixelSize: Theme.fontSmall }
    Row {
        spacing: 5
        PaletteButton {
            objectName: "newColourPaletteButton"
            text: qsTr("New palette")
            onClicked: colourWorkspace.addPalette()
        }
        PaletteButton {
            objectName: "referenceSwatchesButton"
            text: colourWorkspace.importing ? qsTr("Reading image…") : qsTr("From image")
            enabled: !colourWorkspace.importing
            onClicked: root.importReference()
        }
    }
    PaletteButton {
        objectName: "openReferenceImageButton"
        text: qsTr("Open reference image…")
        onClicked: root.openReference()
    }
    Flickable {
        id: tabs
        width: root.width
        height: visible ? 36 : 0
        visible: root.current !== null
        contentWidth: tabRow.implicitWidth
        contentHeight: height
        clip: true
        flickableDirection: Flickable.HorizontalFlick
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.horizontal: ScrollBar { policy: ScrollBar.AsNeeded }
        function revealActive() {
            const selected = tabItems.itemAt(root.currentIndex)
            if (!selected) return
            if (selected.x < contentX)
                contentX = selected.x
            else if (selected.x + selected.width > contentX + width)
                contentX = selected.x + selected.width - width
        }
        Row {
            id: tabRow
            spacing: 4
            Repeater {
                id: tabItems
                model: colourWorkspace.palettes
                delegate: PaletteButton {
                    required property int index
                    required property var modelData
                    objectName: "colourPaletteTab_" + index
                    text: modelData.name
                    width: Math.min(145, implicitWidth)
                    checked: index === root.currentIndex
                    Accessible.role: Accessible.PageTab
                    onClicked: colourWorkspace.activeIndex = index
                    onActiveFocusChanged: {
                        if (activeFocus && x < tabs.contentX)
                            tabs.contentX = x
                        else if (activeFocus && x + width > tabs.contentX + tabs.width)
                            tabs.contentX = x + width - tabs.width
                    }
                }
            }
        }
        Component.onCompleted: Qt.callLater(revealActive)
    }
    Row {
        visible: root.current !== null
        spacing: 4
        TextField {
            id: nameField
            objectName: "colourPaletteName"
            width: Math.max(60, root.width - 62)
            height: 28
            padding: 5
            selectByMouse: true
            maximumLength: 48
            color: Theme.text
            font.pixelSize: Theme.fontSmall
            Accessible.name: qsTr("Palette name")
            text: root.current ? root.current.name : ""
            background: Rectangle {
                radius: Theme.radius
                color: Theme.field
                border.color: nameField.activeFocus ? Theme.accentLine : Theme.stroke
            }
            function applyName() {
                colourWorkspace.renamePalette(text)
                text = Qt.binding(function() { return root.current ? root.current.name : "" })
            }
            onAccepted: applyName()
        }
        IconButton {
            width: 26; height: 28; iconSize: 14
            icon: "check"
            tip: qsTr("Save palette name")
            activeFocusOnTab: true
            Accessible.role: Accessible.Button
            Accessible.name: tip
            Keys.onReturnPressed: nameField.applyName()
            Keys.onSpacePressed: nameField.applyName()
            onClicked: nameField.applyName()
        }
        IconButton {
            width: 26; height: 28; iconSize: 14
            icon: "trash"
            tip: qsTr("Delete this palette")
            activeFocusOnTab: true
            Accessible.role: Accessible.Button
            Accessible.name: tip
            Keys.onReturnPressed: removeDialog.open()
            Keys.onSpacePressed: removeDialog.open()
            onClicked: removeDialog.open()
        }
    }
    Grid {
        columns: 6
        spacing: 5
        visible: root.current !== null && count > 0
        readonly property int count: swatchItems.count
        Repeater {
            id: swatchItems
            model: root.current ? root.current.swatches : []
            delegate: Button {
                id: swatch
                required property string modelData
                required property int index
                objectName: "customColourSwatch_" + index
                width: Math.max(1, (root.width - 25) / 6)
                height: 24
                Accessible.name: qsTr("Colour %1").arg(modelData)
                ToolTip.visible: hovered
                ToolTip.text: modelData
                background: Rectangle {
                    color: swatch.modelData
                    radius: Theme.radius
                    border.width: swatch.visualFocus || swatch.index === root.selectedSwatch ? 2 : 1
                    border.color: border.width === 2 ? Theme.accent : Theme.stroke
                }
                onClicked: {
                    root.selectedSwatch = index
                    app.color = modelData
                }
            }
        }
    }
    Row {
        visible: root.current !== null
        spacing: 4
        PaletteButton {
            objectName: "addPaletteSwatchButton"
            text: qsTr("Add current colour")
            onClicked: colourWorkspace.addSwatch(app.color)
        }
        IconButton {
            objectName: "removePaletteSwatchButton"
            width: 26; height: 28; iconSize: 14
            icon: "trash"
            enabled: root.selectedSwatch >= 0
            tip: qsTr("Remove selected swatch")
            activeFocusOnTab: true
            Accessible.role: Accessible.Button
            Accessible.name: tip
            function removeSelected() {
                colourWorkspace.removeSwatch(root.selectedSwatch)
                root.selectedSwatch = -1
            }
            Keys.onReturnPressed: removeSelected()
            Keys.onSpacePressed: removeSelected()
            onClicked: removeSelected()
        }
    }
    Dialog {
        id: removeDialog
        parent: Overlay.overlay
        anchors.centerIn: parent
        width: Math.min(208, parent ? parent.width - 16 : 208)
        modal: true
        title: qsTr("Delete this palette?")
        standardButtons: Dialog.Cancel | Dialog.Yes
        onAccepted: {
            root.selectedSwatch = -1
            colourWorkspace.removePalette()
        }
    }
}
