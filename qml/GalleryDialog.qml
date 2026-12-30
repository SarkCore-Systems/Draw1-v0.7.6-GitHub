// Draw1 - Copyright (c) 2025-2026 SarkCore Systems and Karl J. Fox.
// SPDX-License-Identifier: LicenseRef-Draw1-Free-Community-No-Resale
//
 
import QtQuick
import QtQuick.Controls
import QtQuick.Window

// The gallery: every picture in the gallery folder, newest first. Click one to open it
// (a picture open with unsaved changes is first set aside in the Recovered folder).
Popup {
    id: root
    objectName: "galleryDialog"
    modal: true
    focus: true
    anchors.centerIn: parent
    width: Math.max(1, Math.min(grip.wantedWidth, grip.roomWidth))
    height: Math.max(1, Math.min(grip.wantedHeight, grip.roomHeight))
    PopupResizeGrip {
        id: grip; popup: root; key: "gallery"
        defaultWidth: 1000; defaultHeight: 720; minWidth: 520; minHeight: 360
        centred: true
    }
    padding: 0
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
    background: Panel { solid: true }
    Overlay.modal: Rectangle { color: Qt.rgba(0, 0, 0, 0.55) }
    signal newRequested()
    signal openRequested()

    readonly property real dpr: Math.max(1, Screen.devicePixelRatio)
    onOpened: gallery.refresh()

    contentItem: Item {
        Item {
            id: titleBar
            width: parent.width
            height: 52
            Text {
                id: heading
                x: 16
                anchors.verticalCenter: parent.verticalCenter
                text: qsTr("Gallery")
                color: Theme.text
                font.pixelSize: 15
                font.weight: Font.DemiBold
            }
            Text {
                anchors.left: heading.right
                anchors.leftMargin: 12
                anchors.verticalCenter: parent.verticalCenter
                width: Math.max(0, buttons.x - x - 12)
                elide: Text.ElideMiddle
                text: gallery.count === 1 ? qsTr("1 picture in %1").arg(gallery.folder) : qsTr("%1 pictures in %2").arg(gallery.count).arg(gallery.folder)
                color: Theme.textDim
                font.pixelSize: Theme.fontSmall
            }
            Row {
                id: buttons
                anchors.right: parent.right
                anchors.rightMargin: 10
                anchors.verticalCenter: parent.verticalCenter
                spacing: 6
                TextButton {
                    objectName: "gallerySave"
                    text: qsTr("Save this picture here")
                    primary: true
                    onClicked: { if (app.saveToGallery()) gallery.refresh() }
                }
                TextButton { objectName: "galleryNew"; text: qsTr("New picture"); onClicked: { root.close(); root.newRequested() } }
                TextButton { text: qsTr("Open another file…"); onClicked: { root.close(); root.openRequested() } }
                TextButton { text: qsTr("Show folder"); onClicked: Qt.openUrlExternally("file:///" + gallery.folder.replace(/^\/+/, "")) }
                IconButton {
                    objectName: "galleryClose"
                    width: 30; height: 30; iconSize: 15
                    icon: "close"
                    onClicked: root.close()
                }
            }
            Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: Theme.stroke }
        }

        GridView {
            id: grid
            objectName: "galleryGrid"
            anchors.top: titleBar.bottom
            anchors.bottom: parent.bottom
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.margins: 12
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            cellWidth: Math.floor(width / Math.max(1, Math.floor(width / 230)))
            cellHeight: 210
            model: gallery
            delegate: Item {
                id: card
                required property int index
                required property url url
                required property string name
                required property string when
                required property string thumb
                width: grid.cellWidth
                height: grid.cellHeight
                Rectangle {
                    objectName: "galleryItem_" + card.index
                    anchors.fill: parent
                    anchors.margins: 5
                    radius: Theme.radius
                    color: cardArea.containsMouse ? Theme.hover : Theme.field
                    border.color: cardArea.containsMouse ? Theme.accentLine : Theme.stroke
                    Rectangle {
                        x: 8; y: 8
                        width: parent.width - 16
                        height: parent.height - 56
                        radius: 2
                        color: "#2a2c30"
                        clip: true
                        Image {
                            anchors.fill: parent
                            anchors.margins: 2
                            fillMode: Image.PreserveAspectFit
                            asynchronous: true
                            source: card.thumb
                            sourceSize.width: Math.round(width * root.dpr)
                            sourceSize.height: Math.round(height * root.dpr)
                        }
                        BusyIndicator { anchors.centerIn: parent; running: parent.children[0].status === Image.Loading; width: 28; height: 28 }
                    }
                    Text {
                        x: 10
                        anchors.bottom: parent.bottom
                        anchors.bottomMargin: 24
                        width: parent.width - 20
                        elide: Text.ElideRight
                        text: card.name
                        color: Theme.text
                        font.pixelSize: Theme.fontNormal
                    }
                    Text {
                        x: 10
                        anchors.bottom: parent.bottom
                        anchors.bottomMargin: 8
                        text: card.when
                        color: Theme.textDim
                        font.pixelSize: Theme.fontSmall
                    }
                    MouseArea {
                        id: cardArea
                        anchors.fill: parent
                        hoverEnabled: true
                        onClicked: { if (app.openFromGallery(card.url)) root.close() }
                    }
                }
            }
            Text {
                visible: gallery.count === 0
                anchors.centerIn: parent
                width: parent.width - 80
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.Wrap
                text: qsTr("The gallery is empty.\n\nPress “Save this picture here”, or save a picture into the folder shown above. Pictures and photos (.draw1, .png, .jpg) in that folder appear here.")
                color: Theme.textDim
                font.pixelSize: Theme.fontNormal
            }
        }
    }
}
