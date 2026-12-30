// Draw1 v0.7.3
import QtQuick
import QtQuick.Window
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs
import Draw1 1.0

Window {
    id: root
    objectName: "paperWindow"
    width: Math.min(1100, Screen.desktopAvailableWidth)
    height: Math.min(820, Screen.desktopAvailableHeight)
    title: qsTr("Draw1 v%1 — %2 paper picture%3").arg(app.version).arg(page.sheet).arg(page.modified ? " *" : "")
    color: Theme.panel
    modality: Qt.ApplicationModal
    property bool discarding: false
    function start(sheet, dpi, horizontal) {
        if (visible) { requestActivate(); return }
        if (!page.start(sheet,dpi,horizontal)) return
        inkDialog.selectedColor = app.color
        pen.value = Math.max(1, Math.round(app.brushSize))
        status.text = ""
        show()
        requestActivate()
    }
    onClosing: event => {
        if (page.busy) { event.accepted = false; return }
        if (page.modified && !discarding) {
            event.accepted = false
            confirmClose.open()
        }
        discarding = false
    }
    ColumnLayout {
        anchors.fill: parent
        spacing: 4
        Flow {
            Layout.fillWidth: true
            Layout.preferredHeight: childrenRect.height
            spacing: 4
            Button { text: qsTr("Ink"); onClicked: inkDialog.open(); icon.color: inkDialog.selectedColor }
            SpinBox { id: pen; from: 1; to: 512; value: 12; editable: true; Accessible.name: qsTr("Brush width in pixels") }
            Button { text: qsTr("Undo"); enabled: page.canUndo; onClicked: page.undo() }
            Button { text: qsTr("Redo"); enabled: page.canRedo; onClicked: page.redo() }
            Button { text: qsTr("Fit"); onClicked: page.fit() }
            Button { text: qsTr("Open picture"); enabled: !page.busy; onClicked: page.modified ? confirmOpen.open() : openFile.open() }
            Button { text: qsTr("Save picture"); onClicked: saveFile.open() }
            Button { text: qsTr("Print…"); visible: page.nativePrintAvailable(); enabled: !page.busy; onClicked: page.printSheet() }
            Button { text: qsTr("Print PDF"); enabled: !page.busy; onClicked: pdfFile.open() }
        }
        Label {
            Layout.fillWidth: true
            color: Theme.text
            wrapMode: Text.Wrap
            text: qsTr("%1 · %2 · %3 DPI · %4 × %5 px   |   Wheel to zoom · Middle-drag to pan")
                  .arg(page.sheet).arg(page.horizontal ? qsTr("Horizontal") : qsTr("Vertical"))
                  .arg(page.dpi).arg(page.pixels.width).arg(page.pixels.height)
        }
        PaperCanvas {
            id: page
            objectName: "paperCanvas"
            Layout.fillWidth: true
            Layout.fillHeight: true
            onResult: message => status.text = message
            MouseArea {
                anchors.fill: parent
                acceptedButtons: Qt.LeftButton | Qt.MiddleButton
                property point last
                onPressed: m => {
                    last = Qt.point(m.x,m.y)
                    if (m.button === Qt.LeftButton) page.begin(last,inkDialog.selectedColor,pen.value)
                }
                onPositionChanged: m => {
                    if (m.buttons & Qt.MiddleButton) page.pan(Qt.point(m.x-last.x,m.y-last.y))
                    else if (m.buttons & Qt.LeftButton) page.extend(Qt.point(m.x,m.y))
                    last = Qt.point(m.x,m.y)
                }
                onReleased: m => { if (m.button === Qt.LeftButton) page.extend(Qt.point(m.x,m.y)); page.end() }
                onCanceled: page.end()
                onWheel: w => page.zoomAt(Qt.point(w.x,w.y), Math.pow(1.2,w.angleDelta.y/120))
            }
        }
        Label { id: status; color: Theme.text; Layout.fillWidth: true; visible: text.length > 0 }
    }
    Shortcut { sequences: [StandardKey.Undo]; enabled: root.active; onActivated: page.undo() }
    Shortcut { sequences: [StandardKey.Redo]; enabled: root.active; onActivated: page.redo() }
    Shortcut { sequences: [StandardKey.Save]; enabled: root.active; onActivated: saveFile.open() }
    Shortcut { sequences: [StandardKey.Open]; enabled: root.active && !page.busy; onActivated: page.modified ? confirmOpen.open() : openFile.open() }
    Shortcut { sequences: [StandardKey.Print]; enabled: root.active && !page.busy; onActivated: page.nativePrintAvailable() ? page.printSheet() : pdfFile.open() }
    ColorDialog { id: inkDialog; selectedColor: "black" }
    FileDialog {
        id: saveFile
        fileMode: FileDialog.SaveFile
        defaultSuffix: "d1paper"
        nameFilters: [qsTr("Draw1 paper picture (*.d1paper)")]
        onAccepted: status.text = page.save(selectedFile) ? qsTr("Picture saved.") : qsTr("Could not save this picture.")
    }
    FileDialog {
        id: openFile
        nameFilters: [qsTr("Draw1 paper picture (*.d1paper)")]
        onAccepted: status.text = page.load(selectedFile) ? qsTr("Picture opened.") : qsTr("Could not read this picture.")
    }
    FileDialog {
        id: pdfFile
        fileMode: FileDialog.SaveFile
        defaultSuffix: "pdf"
        nameFilters: [qsTr("Print PDF (*.pdf)")]
        onAccepted: status.text = page.printPdf(selectedFile) ? qsTr("Writing print PDF…") : qsTr("Could not start PDF export.")
    }
    MessageDialog {
        id: confirmClose
        text: qsTr("Discard unsaved changes and close the paper picture?")
        buttons: MessageDialog.Discard | MessageDialog.Cancel
        onButtonClicked: button => { if (button === MessageDialog.Discard) { root.discarding = true; root.close() } }
    }
    MessageDialog {
        id: confirmOpen
        text: qsTr("Replace unsaved changes with another paper picture?")
        buttons: MessageDialog.Discard | MessageDialog.Cancel
        onButtonClicked: button => { if (button === MessageDialog.Discard) openFile.open() }
    }
}
