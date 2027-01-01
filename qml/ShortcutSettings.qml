// SPDX-License-Identifier: MIT
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs as Dialogs

ApplicationWindow {
    id: window
    required property var catalog
    required property string shortcutId
    visible: true
    title: "Edit shortcut"
    width: 560
    minimumWidth: 380
    height: Math.min(implicitHeightNeeded, Screen.height - 80)
    readonly property int implicitHeightNeeded: form.implicitHeight + shortcutFooter.implicitHeight + 62
    color: "#20242a"
    palette.windowText: "#f3f5f6"
    palette.text: "#f3f5f6"
    palette.placeholderText: "#aeb8c6"
    palette.base: "#171b20"
    palette.highlight: "#9bdca6"
    palette.highlightedText: "#102012"
    palette.button: "#30363e"
    readonly property var shortcut: window.catalog.shortcutDetails(shortcutId)
    readonly property bool available: !!shortcut.path
    Component.onCompleted: {
        if (available)
            location.forceActiveFocus();
        if (shortcut.appImage && shortcut.missing)
            recovery.start(shortcut.path);
    }
    onClosing: recovery.stop()
    function save() {
        if (!available || !location.text.trim())
            return;
        error.text = window.catalog.updateShortcut(shortcutId, shortcut.revision, {
            path: location.text, arguments: args.text, directory: folder.text, icon: iconField.text
        });
        if (!error.text)
            close();
    }
    Shortcut { sequence: "Escape"; onActivated: window.close() }
    Dialogs.FileDialog {
        id: picker
        property var field
        onAccepted: field.text = window.catalog.localPath(selectedFile)
    }
    Dialogs.FolderDialog {
        id: directory
        onAccepted: folder.text = window.catalog.localPath(selectedFolder)
    }
    component Browse: StudioButton {
        required property var field
        text: "Browse…"
        Accessible.name: "Browse for " + field.Accessible.name
        onClicked: {
            if (field === folder) {
                directory.open();
                return;
            }
            picker.field = field;
            picker.title = field === location ? "Choose an executable" : "Choose an icon";
            picker.open();
        }
    }
    component Field: StudioField {
        id: fieldControl
        Layout.fillWidth: true
        ToolTip.visible: hovered && contentWidth > (fieldControl.width - fieldControl.leftPadding - fieldControl.rightPadding)
        ToolTip.text: text
        ToolTip.delay: 420
        onTextChanged: error.text = ""
        onAccepted: window.save()
    }
    ScrollView {
        id: scroll
        anchors { top: parent.top; left: parent.left; right: parent.right; bottom: shortcutFooter.top; margins: 22 }
        contentWidth: availableWidth
        clip: true
        ColumnLayout {
            id: form
            width: scroll.availableWidth
            spacing: 8
            RowLayout {
                Layout.fillWidth: true
                spacing: 12
                ToolButton {
                    visible: window.available
                    focusPolicy: Qt.NoFocus
                    background: null
                    icon.width: 36
                    icon.height: 36
                    icon.color: "transparent"
                    icon.name: iconField.text.startsWith("/") ? "" : iconField.text || "application-x-executable"
                    icon.source: iconField.text.startsWith("/") ? window.catalog.iconPreview(iconField.text) : ""
                }
                Label {
                    Layout.fillWidth: true
                    text: window.shortcut.name || "Shortcut unavailable"
                    textFormat: Text.PlainText
                    font.pixelSize: 19
                    font.bold: true
                    elide: Text.ElideMiddle
                }
            }
            Label {
                Layout.fillWidth: true
                text: !window.available ? "This shortcut is no longer available in AKPT."
                      : window.shortcut.missing ? "The executable is missing or can’t run. Choose its current location.\n" + window.shortcut.path
                      : "Changes apply to every panel using this shortcut."
                textFormat: Text.PlainText
                color: window.shortcut.missing ? "#ffcb87" : "#bec8d4"
                wrapMode: Text.Wrap
            }
            ColumnLayout {
                visible: window.available
                Layout.fillWidth: true
                spacing: 7
                AppImageRecovery {
                    catalog: window.catalog
                    id: recovery
                    visible: !!window.shortcut.appImage && !!window.shortcut.missing && !location.text
                    onChosen: path => {
                        location.text = path;
                        location.forceActiveFocus();
                    }
                }
                Label { text: window.shortcut.appImage ? "AppImage location" : "Executable"; Layout.topMargin: 8 }
                RowLayout {
                    Field {
                        id: location
                        objectName: "newLocation"
                        focus: true
                        Accessible.name: "Executable"
                        text: window.shortcut.missing ? "" : window.shortcut.path || ""
                        placeholderText: "Paste the new path"
                    }
                    Browse { field: location }
                }
                Label { text: "Launch arguments"; Layout.topMargin: 6 }
                Field {
                    id: args
                    objectName: "launchArguments"
                    Accessible.name: "Launch arguments"
                    text: window.shortcut.arguments || ""
                    placeholderText: "Optional · quote arguments containing spaces"
                }
                Label { text: "Working directory"; Layout.topMargin: 6 }
                RowLayout {
                    Field {
                        id: folder
                        objectName: "workingDirectory"
                        Accessible.name: "Working directory"
                        text: window.shortcut.directory || ""
                        placeholderText: "Default working directory"
                    }
                    Browse { field: folder }
                }
                Label { text: "Icon"; Layout.topMargin: 6 }
                RowLayout {
                    Field {
                        id: iconField
                        objectName: "shortcutIcon"
                        Accessible.name: "Icon"
                        text: window.shortcut.icon || ""
                        placeholderText: "Theme icon name or image file"
                    }
                    Browse { field: iconField }
                }
                Label {
                    Layout.fillWidth: true
                    Layout.topMargin: 5
                    color: "#bec8d4"
                    font.pixelSize: 12
                    text: "Choose a program you trust. Arguments are saved as plain text."
                    wrapMode: Text.Wrap
                }
            }
        }
    }
    ColumnLayout {
        id: shortcutFooter
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom; margins: 18 }
        Label {
            id: error
            visible: !!text
            Layout.fillWidth: true
            color: "#ffb39c"
            wrapMode: Text.Wrap
            textFormat: Text.PlainText
        }
        RowLayout {
            Layout.alignment: Qt.AlignRight
            StudioButton { text: window.available ? "Cancel" : "Close"; onClicked: window.close() }
            StudioButton {
                text: "Save changes"
                visible: window.available
                enabled: !!location.text.trim()
                primary: true
                onClicked: window.save()
            }
        }
    }
}
