// Draw1 - Copyright (c) 2025-2026 SarkCore Systems and Karl J. Fox.
// SPDX-License-Identifier: LicenseRef-Draw1-Free-Community-No-Resale
//
 
import QtQuick
import QtQuick.Controls

Popup {
    id: root
    modal: true
    focus: true
    anchors.centerIn: parent
    width: Math.min(440, parent ? parent.width - 24 : 440)
    height: Math.min(implicitHeight, parent ? parent.height - 24 : implicitHeight)
    padding: 0
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
    background: Panel { solid: true }
    Overlay.modal: Rectangle { color: Qt.rgba(0, 0, 0, 0.5) }

    property string graphics: ""
    property var info: ({})
    onAboutToShow: info = app.buildInfo()
    onClosed: setAllOpen(false) // folded again next time

    property int openCount: 0
    function countOpen() {
        var n = 0
        for (var i = 0; i < historyList.count; ++i)
            if (historyList.itemAt(i) && historyList.itemAt(i).open) ++n
        openCount = n
    }
    function setAllOpen(on) {
        for (var i = 0; i < historyList.count; ++i)
            if (historyList.itemAt(i)) historyList.itemAt(i).open = on
        countOpen()
    }

    readonly property var history: [
        { version: "0.7.3", date: "11 December 2026", title: qsTr("Workspace and colour controls"),
          notes: qsTr("Revised ribbon, reference-image sampling cursor, adjustable panels, CMYK colour controls and single-use tools.") },
        { version: "0.7.2", date: "11 December 2026", title: qsTr("A3 and A2 paper pictures"),
          notes: qsTr("Start a paper picture at 300, 600, 1200 or 2400 DPI. Save editable strokes and export a print PDF at the selected paper size.") },
        { version: "0.7.1a", date: "7 December 2026", title: qsTr("Custom colour workspace"),
          notes: qsTr("Arrange your Colour panel tools, create palette tabs and make swatches from reference images. Press Shift+C for the quick colour wheel. Turn off Custom colour workspace in Settings to use the standard panel.") },
        { version: "0.6.0", date: "13 October 2026", title: qsTr("Faster, toolbar upright, eyedropper, radial pin"),
          notes: qsTr("Much quicker with a pen: the picture is redrawn once per screen frame, mirrored and radial strokes redraw only where they paint, moving a layer or a placed image no longer stalls, floating panels follow the pen without jumping, glass waits while you work. Toolbar can stand upright or lie flat. Labels for buttons and pucks. Panels on a second screen, or one window across all screens. Bigger clock with red, blue, green, amber or white digits. Radial symmetry centre pin, movable and lockable. Eyedropper that picks a colour from anywhere on the screen. Pointed finish. Drops, flakes and splashes differ from dab to dab. Red reset buttons that ask first. Version history folded.") },
        { version: "0.5.0", title: qsTr("Brush library, presets, Predictive Stroke, masks, gallery, PDF"), date: "12 October 2026",
          notes: qsTr("Brush library: about a hundred brushes in 21 sets, ten brushes and two erasers of your choice in the panel, saved presets. Predictive Stroke. Radial symmetry. Perspective guides. Clipping masks and layer masks. Gallery. PDF export. Clock and DEMO mark on the toolbar. Taller floating panels. Everything kept between runs.") },
        { version: "0.4.0", title: qsTr("Realistic brushes, floating panels, smooth picture, glass switch"), date: "12 October 2026",
          notes: qsTr("Realistic brushes with paper grain, bristles and flat tips, and a control for every brush value. Panels can float outside the window. The picture is shown smoothly at every zoom. Glass is now a switch that works with every colour theme.") },
        { version: "0.3.3", title: qsTr("One-step Mac install"), date: "11 October 2026",
          notes: qsTr("One-step install on a Mac: a script that fetches the tools, builds Draw1 and puts it in Applications.") },
        { version: "0.3.2", title: qsTr("SarkCore Systems logo"), date: "11 October 2026",
          notes: qsTr("SarkCore Systems logo: corner watermark with a size control, About box, and the program, installer, Mac and Android icons.") },
        { version: "0.3.1", title: qsTr("Windows installer, open from outside, Mac build"), date: "10 October 2026",
          notes: qsTr("Windows installer with Start menu entry and uninstaller. Double-click a .draw1 picture to open it. Mac app bundle and DMG build.") },
        { version: "0.3.0", title: qsTr("Add images, shadows, glass, appearance editor"), date: "10 October 2026",
          notes: qsTr("Soft shadows with adjustable height above the canvas. Glass and Frost see-through themes. Appearance editor for every theme value. Logo watermark. Add an image on its own layer and place, resize, rotate and fade it.") },
        { version: "0.2.0", title: qsTr("Movable panels, full screen, settings, themes, About"), date: "10 October 2026",
          notes: qsTr("Movable, foldable panels. Full screen (F11). Settings. Five themes and six accent colours. Tighter, 4-pixel-corner interface.") },
        { version: "0.1.0", title: qsTr("First working prototype"), date: "10 October 2026",
          notes: qsTr("First working prototype: brush engine, pucks, marking menus, layers, symmetry, shapes, fill, files.") }
    ]
    readonly property var details: [
        [qsTr("Draw1"), (info.version || "") + (app.demo ? qsTr("  (DEMO, prototype)") : qsTr("  (prototype)"))],
        [qsTr("Built"), info.built || ""],
        [qsTr("Qt toolkit"), (info.qtRuntime || "") + (info.qtBuild && info.qtBuild !== info.qtRuntime ? qsTr("  (built with %1)").arg(info.qtBuild) : "")],
        [qsTr("Compiler"), info.compiler || ""],
        [qsTr("Graphics"), graphics],
        [qsTr("System"), (info.system || "") + "  " + (info.cpu || "")],
        [qsTr("Picture files"), info.fileFormat || ""]
    ]
    function detailsText() {
        var lines = []
        for (var i = 0; i < details.length; ++i) lines.push(details[i][0] + ": " + details[i][1])
        return lines.join("\n")
    }

    contentItem: Item {
        implicitHeight: flick.contentHeight + footer.height

        Flickable {
            id: flick
            anchors.top: parent.top
            anchors.bottom: footer.top
            width: parent.width
            contentHeight: body.implicitHeight + 32
            clip: true
            boundsBehavior: Flickable.StopAtBounds

            Column {
                id: body
                x: 18
                y: 16
                width: parent.width - 36
                spacing: 12

                Row {
                    spacing: 14
                    Image {
                        objectName: "aboutLogo"
                        width: 84
                        height: 84
                        source: "qrc:/qml/logo/sarkcore-logo.png"
                        sourceSize.width: 256
                        sourceSize.height: 256
                        smooth: true
                        mipmap: true
                    }
                    Column {
                        anchors.verticalCenter: parent.verticalCenter
                        spacing: 2
                        Text { text: "Draw1"; color: Theme.text; font.pixelSize: 22; font.weight: Font.DemiBold }
                        Text { objectName: "aboutVersion"; text: qsTr("Version %1").arg(app.version) + (app.demo ? qsTr("  -  demonstration version") : ""); color: Theme.text; font.pixelSize: Theme.fontNormal }
                        Text { text: qsTr("Sketching and painting for desktop and Android"); color: Theme.textDim; font.pixelSize: Theme.fontSmall }
                    }
                }

                Rectangle { width: parent.width; height: 1; color: Theme.stroke }

                Text { text: qsTr("Made by"); color: Theme.textDim; font.pixelSize: Theme.fontSmall }
                Column {
                    spacing: 2
                    Text { objectName: "aboutMaker"; text: "SarkCore Systems"; color: Theme.text; font.pixelSize: 14; font.weight: Font.DemiBold }
                    Text { text: qsTr("Designed and developed by Karl J Fox, New Zealand"); color: Theme.text; font.pixelSize: Theme.fontNormal }
                    Text { text: qsTr("© 2025–2026 SarkCore Systems and Karl J. Fox. Draw1 Free Community and No-Resale Licence v1.0."); color: Theme.textDim; font.pixelSize: Theme.fontSmall }
                }

                Rectangle { width: parent.width; height: 1; color: Theme.stroke }

                Text { text: qsTr("Versions on this device"); color: Theme.textDim; font.pixelSize: Theme.fontSmall }
                Column {
                    width: parent.width
                    spacing: 3
                    Repeater {
                        model: root.details
                        delegate: Row {
                            required property var modelData
                            spacing: 8
                            Text { width: 96; text: modelData[0]; color: Theme.textDim; font.pixelSize: Theme.fontNormal }
                            Text { width: body.width - 104; text: modelData[1]; color: Theme.text; font.pixelSize: Theme.fontNormal; wrapMode: Text.Wrap }
                        }
                    }
                }

                Rectangle { width: parent.width; height: 1; color: Theme.stroke }

                // Every version, folded: click one to read what it brought.
                Item {
                    width: parent.width
                    height: 18
                    Text { text: qsTr("Version history"); color: Theme.textDim; font.pixelSize: Theme.fontSmall }
                    Text {
                        objectName: "historyAll"
                        anchors.right: parent.right
                        text: root.openCount === root.history.length ? qsTr("Fold all") : qsTr("Open all")
                        color: Theme.accent
                        font.pixelSize: Theme.fontSmall
                        MouseArea {
                            anchors.fill: parent
                            anchors.margins: -4
                            cursorShape: Qt.PointingHandCursor
                            onClicked: root.setAllOpen(root.openCount !== root.history.length)
                        }
                    }
                }
                Column {
                    width: parent.width
                    spacing: 2
                    Repeater {
                        id: historyList
                        model: root.history
                        delegate: Column {
                            id: entry
                            required property var modelData
                            required property int index
                            property bool open: false
                            onOpenChanged: root.countOpen()
                            width: body.width
                            Rectangle {
                                objectName: "history_" + entry.modelData.version
                                width: parent.width
                                height: 30
                                radius: Theme.radius
                                color: headArea.containsMouse ? Theme.hover : (entry.open ? Theme.field : "transparent")
                                Icon {
                                    x: 6
                                    anchors.verticalCenter: parent.verticalCenter
                                    name: "chevron"
                                    size: 14
                                    tint: Theme.textDim
                                    rotation: entry.open ? 0 : -90
                                    Behavior on rotation { NumberAnimation { duration: 120 } }
                                }
                                Text {
                                    x: 26
                                    anchors.verticalCenter: parent.verticalCenter
                                    text: entry.modelData.version
                                    color: Theme.text
                                    font.pixelSize: Theme.fontNormal
                                    font.weight: Font.DemiBold
                                }
                                Text {
                                    x: 86
                                    anchors.verticalCenter: parent.verticalCenter
                                    text: entry.modelData.date
                                    color: Theme.textDim
                                    font.pixelSize: Theme.fontNormal
                                }
                                Text {
                                    visible: !entry.open
                                    x: 200
                                    width: parent.width - x - 8
                                    anchors.verticalCenter: parent.verticalCenter
                                    elide: Text.ElideRight
                                    text: entry.modelData.title || ""
                                    color: Theme.textDim
                                    font.pixelSize: Theme.fontSmall
                                }
                                MouseArea {
                                    id: headArea
                                    anchors.fill: parent
                                    hoverEnabled: true
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: entry.open = !entry.open
                                }
                            }
                            Text {
                                objectName: "historyNotes_" + entry.modelData.version
                                visible: entry.open
                                x: 26
                                width: parent.width - 32
                                topPadding: 4
                                bottomPadding: 10
                                text: entry.modelData.notes
                                color: Theme.text
                                font.pixelSize: Theme.fontNormal
                                wrapMode: Text.Wrap
                            }
                        }
                    }
                }

                Rectangle { width: parent.width; height: 1; color: Theme.stroke }

                Text {
                    objectName: "aboutLegalText"
                    width: parent.width
                    wrapMode: Text.Wrap
                    color: Theme.textDim
                    font.pixelSize: Theme.fontSmall
                    text: qsTr("Built with the Qt toolkit (qt.io), used under the GNU LGPL v3. See THIRD-PARTY-NOTICES in the project folder.")
                }
            }
        }

        TextEdit { id: clip; visible: false } // only used to reach the clipboard

        Item {
            id: footer
            anchors.bottom: parent.bottom
            width: parent.width
            height: 50
            Rectangle { width: parent.width; height: 1; color: Theme.stroke }
            TextButton {
                x: 18
                anchors.verticalCenter: parent.verticalCenter
                text: copied.running ? qsTr("Copied") : qsTr("Copy version details")
                onClicked: { clip.text = root.detailsText(); clip.selectAll(); clip.copy(); copied.restart() }
                Timer { id: copied; interval: 1600 }
            }
            TextButton {
                anchors.right: parent.right
                anchors.rightMargin: 18
                anchors.verticalCenter: parent.verticalCenter
                objectName: "aboutCloseButton"
                text: qsTr("Close")
                primary: true
                onClicked: root.close()
            }
        }
    }
}

