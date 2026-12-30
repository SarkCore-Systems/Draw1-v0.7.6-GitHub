// Draw1 - Copyright (c) 2025-2026 SarkCore Systems and Karl J. Fox.
// SPDX-License-Identifier: LicenseRef-Draw1-Free-Community-No-Resale
//
 
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Draw1 1.0

// Contents of the Colour panel.
Item {
    id: root
    implicitHeight: column.implicitHeight + 20
    property bool editingLayout: false
    signal importReference()
    signal openReference()
    readonly property var standardTools: ["wheel", "picker", "recent", "main", "cmyk"]
    function toolRow(tool) {
        const order = colourWorkspace.enabled ? colourWorkspace.toolOrder : standardTools
        return Math.max(0, order.indexOf(tool))
    }
    function toolShown(tool) {
        return colourWorkspace.enabled ? !colourWorkspace.hiddenTools.includes(tool) : standardTools.includes(tool)
    }
    Connections {
        target: colourWorkspace
        function onEnabledChanged() {
            if (!colourWorkspace.enabled) {
                root.editingLayout = false
                colourScroll.contentY = 0
            }
        }
    }

    Flickable {
        id: colourScroll
        objectName: "colourPanelScroll"
        anchors.fill: parent
        clip: true
        contentWidth: width
        contentHeight: column.implicitHeight + 20
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar { policy: colourScroll.contentHeight > colourScroll.height ? ScrollBar.AsNeeded : ScrollBar.AlwaysOff }
        Column {
        id: column
        x: 10; y: 10
        width: Math.max(0, colourScroll.width - 20)
        spacing: 10

        Row {
            visible: colourWorkspace.enabled
            spacing: 6
            TextButton {
                width: Math.floor((column.width - 6) / 2)
                visible: root.toolShown("palettes")
                text: qsTr("Palettes")
                activeFocusOnTab: true
                Accessible.role: Accessible.Button
                Accessible.name: text
                function scrollToPalettes() {
                    const top = paletteLoader.mapToItem(column, 0, 0).y
                    colourScroll.contentY = Math.max(0, Math.min(top, colourScroll.contentHeight - colourScroll.height))
                }
                Keys.onReturnPressed: scrollToPalettes()
                Keys.onSpacePressed: scrollToPalettes()
                onClicked: scrollToPalettes()
            }
            TextButton {
                objectName: "colourEditLayoutButton"
                width: Math.floor((column.width - 6) / 2)
                text: root.editingLayout ? qsTr("Done") : qsTr("Edit layout")
                activeFocusOnTab: true
                Accessible.role: Accessible.Button
                Accessible.name: text
                Keys.onReturnPressed: root.editingLayout = !root.editingLayout
                Keys.onSpacePressed: root.editingLayout = !root.editingLayout
                onClicked: root.editingLayout = !root.editingLayout
            }
        }
        Loader {
            width: column.width
            active: colourWorkspace.enabled && root.editingLayout
            visible: active
            sourceComponent: ColourLayoutEditor {}
        }
        GridLayout {
        columns: 1
        rowSpacing: 10
        width: column.width

        ColorWheel {
            id: wheel
            objectName: "colorWheel"
            Layout.row: root.toolRow("wheel")
            Layout.fillWidth: true
            Layout.preferredHeight: 196
            visible: root.toolShown("wheel")
            hue: app.hue
            saturation: app.saturation
            value: app.value
            onEdited: (h, s, v) => app.setHsv(h, s, v)
        }

        Row {
            spacing: 8
            Layout.row: root.toolRow("picker")
            Layout.fillWidth: true
            visible: root.toolShown("picker")
            Rectangle {
                objectName: "currentColourSwatch"
                width: 40; height: 28; radius: Theme.radius
                color: app.color
                border.color: Theme.dark ? "#f5f7fb" : "#20242c"
                border.width: 2
                Accessible.name: qsTr("Selected colour: %1").arg(app.colorHex)
            }
            // the eyedropper: any colour on the screen, outside Draw1 too
            IconButton {
                objectName: "screenPickButton"
                width: 28; height: 28; iconSize: 16
                icon: "picker"
                tip: qsTr("Pick a colour from anywhere on the screen - other programs too")
                onClicked: { if (!screenPicker.capture()) app.message(qsTr("This computer does not let Draw1 read the screen.")) }
                Rectangle { z: -1; anchors.fill: parent; radius: Theme.radius; color: Theme.field; border.color: Theme.stroke }
            }
            Rectangle {
                width: column.width - 84; height: 28; radius: Theme.radius
                color: Theme.field
                border.color: hexInput.activeFocus ? Theme.accent : Theme.stroke
                TextInput {
                    id: hexInput
                    objectName: "hexInput"
                    anchors.fill: parent
                    anchors.leftMargin: 9
                    anchors.rightMargin: 9
                    verticalAlignment: TextInput.AlignVCenter
                    color: Theme.text
                    selectionColor: Theme.accent
                    selectedTextColor: Theme.accentText
                    font.pixelSize: Theme.fontNormal
                    maximumLength: 7
                    selectByMouse: true
                    inputMethodHints: Qt.ImhNoPredictiveText | Qt.ImhPreferUppercase
                    text: app.colorHex
                    onEditingFinished: {
                        app.setColorHex(text)
                        text = Qt.binding(function() { return app.colorHex })
                        focus = false
                    }
                }
            }
        }

        Column {
        Layout.row: root.toolRow("recent")
        Layout.fillWidth: true
        visible: root.toolShown("recent")
        spacing: 10
        Text { text: qsTr("Recent colours"); color: Theme.textDim; font.pixelSize: Theme.fontSmall }

        Grid {
            columns: 6
            spacing: 5
            Repeater {
                model: app.recentColors
                delegate: Rectangle {
                    required property var modelData
                    width: (column.width - 25) / 6
                    height: 24
                    radius: Theme.radius
                    color: modelData
                    border.color: Theme.dark ? "#dce4ef" : "#343940"
                    MouseArea { anchors.fill: parent; onClicked: app.color = parent.modelData }
                }
            }
        }
        }

        Column {
        Layout.row: root.toolRow("main")
        Layout.fillWidth: true
        visible: root.toolShown("main")
        spacing: 10
        Text { text: qsTr("Main colours"); color: Theme.textDim; font.pixelSize: Theme.fontSmall }
        Grid {
            objectName: "fixedColoursGrid"
            columns: 6; spacing: 5
            Repeater {
                model: [
                    { name: qsTr("Black"), colour: "#000000" }, { name: qsTr("Dark grey"), colour: "#404040" },
                    { name: qsTr("Grey"), colour: "#808080" }, { name: qsTr("Light grey"), colour: "#c0c0c0" },
                    { name: qsTr("White"), colour: "#ffffff" }, { name: qsTr("Brown"), colour: "#a65a24" },
                    { name: qsTr("Red"), colour: "#ff2d38" }, { name: qsTr("Orange"), colour: "#ff7a00" },
                    { name: qsTr("Yellow"), colour: "#ffd600" }, { name: qsTr("Green"), colour: "#21c44b" },
                    { name: qsTr("Cyan"), colour: "#00c8de" }, { name: qsTr("Blue"), colour: "#1677ff" },
                    { name: qsTr("Indigo"), colour: "#5144db" }, { name: qsTr("Purple"), colour: "#a730db" },
                    { name: qsTr("Magenta"), colour: "#e91e83" }, { name: qsTr("Pink"), colour: "#ff70b8" },
                    { name: qsTr("Light green"), colour: "#8bdc2a" }, { name: qsTr("Light brown"), colour: "#c47a44" }
                ]
                delegate: Rectangle {
                    id: swatch
                    required property int index
                    required property var modelData
                    objectName: "fixedColour_" + index
                    width: Math.max(1, (column.width - 25) / 6); height: 24; radius: Theme.radius
                    color: modelData.colour
                    border.color: activeFocus ? Theme.accent : (Theme.dark ? "#dce4ef" : "#343940")
                    border.width: activeFocus ? 2 : 1
                    activeFocusOnTab: true
                    Accessible.role: Accessible.Button
                    Accessible.name: modelData.name
                    Keys.onReturnPressed: { app.color = swatch.modelData.colour }
                    Keys.onSpacePressed: { app.color = swatch.modelData.colour }
                    MouseArea { anchors.fill: parent; hoverEnabled: true; onClicked: { swatch.forceActiveFocus(); app.color = swatch.modelData.colour } }
                    ToolTip.visible: swatchHover.hovered
                    ToolTip.text: modelData.name
                    HoverHandler { id: swatchHover }
                }
            }
        }
        }
        ColumnLayout {
            id: mixer
            objectName: "cmykMixer"
            Layout.row: root.toolRow("cmyk")
            Layout.fillWidth: true
            visible: root.toolShown("cmyk")
            property var amounts: [0, 0, 0, 0]
            property bool updating: false
            function readColour() {
                if (updating) return
                const c = app.color
                const max = Math.max(c.r, c.g, c.b)
                amounts = max === 0 ? [0, 0, 0, 100] :
                    [100*(1-c.r/max), 100*(1-c.g/max), 100*(1-c.b/max), 100*(1-max)]
            }
            function mix(channel, amount) {
                const v = amounts.slice()
                v[channel] = amount
                amounts = v
                const light = 1-v[3]/100
                updating = true
                app.color = Qt.rgba((1-v[0]/100)*light, (1-v[1]/100)*light, (1-v[2]/100)*light, app.color.a)
                updating = false
            }
            Component.onCompleted: readColour()
            Connections { target: app; function onColorChanged() { mixer.readColour() } }
            Text { text: qsTr("CMYK"); color: Theme.text; font.pixelSize: Theme.fontNormal }
            Repeater {
                model: [qsTr("Cyan"), qsTr("Magenta"), qsTr("Yellow"), qsTr("Black")]
                RowLayout {
                    id: channelRow
                    required property int index
                    required property string modelData
                    Layout.fillWidth: true
                    Text { text: channelRow.modelData; color: Theme.textDim; Layout.fillWidth: true }
                    SpinBox {
                        objectName: "cmykChannel" + channelRow.index
                        Accessible.name: channelRow.modelData + qsTr(" percent")
                        from: 0; to: 100; editable: true
                        value: Math.round(mixer.amounts[channelRow.index])
                        onValueModified: mixer.mix(channelRow.index, value)
                    }
                    Text { text: "%"; color: Theme.textDim }
                }
            }
        }
        Loader {
            id: paletteLoader
            Layout.row: root.toolRow("palettes")
            Layout.fillWidth: true
            active: root.toolShown("palettes")
            visible: active
            sourceComponent: ColourPalettes {
                onImportReference: root.importReference()
                onOpenReference: root.openReference()
            }
        }
        }
        }
    }
}
