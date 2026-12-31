// SPDX-License-Identifier: MIT
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import QtQuick.Dialogs

ColumnLayout {
    required property var inspector
    id: picker
    property string label: "background image"
    property string picture: ""
    signal edited(string url)
    Layout.fillWidth: true
    readonly property bool missing: !!picture && !picker.inspector.backend.artworkAvailable(picture)
    InspectorControls.Note {
        visible: picker.missing
        textFormat: Text.PlainText
        wrapMode: Text.WrapAnywhere
        text: "Missing or unreadable " + picker.label + "\n" + picker.picture
        color: "#ffbc89"
    }
    RowLayout {
        Layout.fillWidth: true
        InspectorControls.Full {
            text: (picker.missing ? "Relink " : picker.picture ? "Change " : "Add ") + picker.label + "…"
            onClicked: files.open()
        }
        StudioButton {
            visible: !!picker.picture
            text: "Clear"
            onClicked: picker.edited("")
        }
    }
    FileDialog {
        id: files
        nameFilters: ["Images (*.png *.gif *.jpg *.jpeg *.webp)"]
        onAccepted: picker.edited(selectedFile.toString())
    }
}
