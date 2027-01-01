// SPDX-License-Identifier: MIT
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs as Dialogs

Dialog {
    id: editor
    required property var catalog
    property var bundle: ({})
    readonly property string chosenIcon: useBundle.checked ? bundle.icon || "" : iconField.text
    property string identity: ""
    signal registered(string id, bool pin)
    padding: 20
    background: Rectangle {
        color: "#21252b"
        radius: 15
        border.color: "#48515b"
    }
    header: Label {
        text: editor.title
        font.pixelSize: 19
        font.bold: true
        leftPadding: 20
        topPadding: 17
        bottomPadding: 2
    }
    title: bundle.name ? "Pin AppImage" : "Add custom application"
    modal: true
    anchors.centerIn: parent
    width: Math.min(560, parent.width - 36)
    height: Math.min(676, parent.height - 24)
    onClosed: recovery.stop()
    onOpened: {
        if (bundle.missing)
            recovery.start(bundle.reportedPath);
        name.text = bundle.name || identity;
        appId.text = identity;
        file.text = bundle.file || "";
        args.text = "";
        folder.text = "";
        iconField.text = "";
        useBundle.checked = !!bundle.icon;
        actionName.text = "";
        extra.text = "";
        extraArgs.text = "";
        error.text = "";
        pin.checked = true;
        menu.checked = true;
        integrate.checked = false;
        advanced.checked = false;
        name.forceActiveFocus();
        (scroll.contentItem as Flickable).contentY = 0;
    }
    Dialogs.FileDialog {
        id: picker
        property var field
        onAccepted: field.text = editor.catalog.localPath(selectedFile)
    }
    Dialogs.FolderDialog {
        id: directory
        onAccepted: folder.text = editor.catalog.localPath(selectedFolder)
    }
    component PathField: RowLayout {
        id: row
        property alias text: path.text
        property alias placeholder: path.placeholderText
        Layout.fillWidth: true
        StudioField {
            id: path
            Layout.fillWidth: true
        }
        StudioButton {
            text: "Browse…"
            onClicked: {
                picker.field = row;
                picker.open();
            }
        }
    }
    contentItem: ScrollView {
        id: scroll
        clip: true
        contentWidth: availableWidth
        ColumnLayout {
            width: scroll.availableWidth - 10
            spacing: 6
            RowLayout {
                ToolButton {
                    enabled: false
                    icon.width: 32
                    icon.height: 32
                    icon.color: "transparent"
                    icon.name: editor.chosenIcon.startsWith("/") ? "" : editor.chosenIcon || "application-x-executable"
                    icon.source: editor.chosenIcon.startsWith("/") ? "file://" + editor.chosenIcon : ""
                }
                StudioField {
                    id: name
                    objectName: "shortcutName"
                    Layout.fillWidth: true
                    placeholderText: "Application name"
                }
            }
            Label {
                visible: !!editor.bundle.name
                textFormat: Text.PlainText
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                color: editor.bundle.missing && !file.text ? "#ffcb87" : "#b3c3d6"
                text: editor.bundle.missing && !file.text
                      ? (editor.bundle.exists ? "The file reported by this app isn’t an executable AppImage."
                          : "This app started from a path that no longer exists.")
                        + "\n" + editor.bundle.reportedPath + "\nChoose the current AppImage below."
                      : "Only pin a file you trust.\n" + file.text
            }
            AppImageRecovery {
                catalog: editor.catalog
                id: recovery
                visible: !!editor.bundle.missing && !file.text
                onChosen: path => file.text = path
            }
            Label {
                text: "Executable or launcher"
                font.bold: true
            }
            PathField {
                id: file
                placeholder: "Choose an executable file"
            }
            StudioField {
                id: args
                Layout.fillWidth: true
                placeholderText: "Optional arguments · double-quote spaces"
            }
            RowLayout {
                StudioField {
                    id: folder
                    Layout.fillWidth: true
                    placeholderText: "Working directory (optional)"
                }
                StudioButton {
                    text: "Browse…"
                    onClicked: directory.open()
                }
            }
            StudioCheck {
                id: useBundle
                visible: !!editor.bundle.icon
                text: "Save a copy of the AppImage icon"
            }
            PathField {
                id: iconField
                visible: !useBundle.checked
                placeholder: "Theme icon name or local icon file"
            }
            Label {
                text: "Window association"
                font.bold: true
            }
            StudioField {
                id: appId
                Layout.fillWidth: true
                placeholderText: "Wayland application ID (optional)"
            }
            Label {
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                text: "Use the ID reported by the application to group its windows with the pinned shortcut. Leave blank for a launcher only."
            }
            StudioCheck {
                id: pin
                text: "Pin to this panel"
            }
            StudioCheck {
                id: menu
                text: "Include in application menu"
            }
            StudioCheck {
                id: integrate
                text: "Also register in my desktop’s applications directory"
            }
            StudioCheck {
                id: advanced
                text: "Add a right-click launch action"
            }
            StudioField {
                id: actionName
                visible: advanced.checked
                Layout.fillWidth: true
                placeholderText: "Action name"
            }
            PathField {
                id: extra
                visible: advanced.checked
                placeholder: "Action executable"
            }
            StudioField {
                id: extraArgs
                visible: advanced.checked
                Layout.fillWidth: true
                placeholderText: "Action arguments"
            }
        }
    }
    footer: ColumnLayout {
        Label {
            id: error
            Layout.fillWidth: true
            Layout.margins: 12
            wrapMode: Text.Wrap
            textFormat: Text.PlainText
            visible: !!text
        }
        Label {
            Layout.fillWidth: true
            font.pixelSize: 12
            color: "#bac3cd"
            Layout.leftMargin: 20
            Layout.rightMargin: 20
            wrapMode: Text.Wrap
            text: "Creation saves a shortcut immediately. Arguments are stored as plain text. Never include secrets."
        }
        RowLayout {
            Layout.fillWidth: true
            Layout.margins: 14
            spacing: 10
            Item {
                Layout.fillWidth: true
            }
            StudioButton {
                text: "Cancel"
                onClicked: editor.close()
            }
            StudioButton {
                Layout.preferredWidth: 156
                text: "Create shortcut"
                primary: true
                enabled: !!name.text.trim() && !!file.text && (pin.checked || menu.checked || integrate.checked) && (!advanced.checked || (!!actionName.text.trim() && !!extra.text))
                onClicked: {
                    const result = editor.catalog.createShortcut({
                        name: name.text,
                        file: file.text,
                        appImage: !!editor.bundle.name,
                        arguments: args.text,
                        directory: folder.text,
                        icon: editor.chosenIcon,
                        bundleIcon: useBundle.checked,
                        identity: appId.text,
                        menu: menu.checked,
                        desktop: integrate.checked,
                        action: advanced.checked ? actionName.text : "",
                        actionFile: extra.text,
                        actionArguments: extraArgs.text
                    });
                    if (result.error) {
                        error.text = result.error;
                        return;
                    }
                    editor.registered(result.id, pin.checked);
                    editor.close();
                }
            }
        }
    }
}
