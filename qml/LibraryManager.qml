// SPDX-License-Identifier: MIT
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs

Dialog {
    id: library
    required property var studio
    parent: Overlay.overlay
    anchors.centerIn: parent
    width: Math.min(620, studio.width - 40)
    height: Math.min(570, studio.height - 40)
    modal: true
    title: "Widget library"
    standardButtons: Dialog.Close
    readonly property alias confirmationDialog: confirmation
    property bool providers: false
    property string message: ""
    property url source
    property var review: ({})
    property var removal: ({})
    property var exporting: ({})
    property string selectedWidget: ""
    function showWidget(id) {
        providers = false;
        message = "";
        selectedWidget = id;
        open();
        Qt.callLater(() => {
            const i = list.model.findIndex(d => d.id === id);
            if (i >= 0)
                list.positionViewAtIndex(i, ListView.Beginning);
            else
                message = "Missing widget · " + id;
        });
    }
    function dependencies(definition) {
        const result = new Set();
        function visit(value) {
            if (!value || typeof value !== "object") return;
            for (const [k,v] of Object.entries(value)) {
                if (["provider", "actionProvider", "menuId"].includes(k) && typeof v === "string" && v)
                    result.add(v);
                else
                    visit(v);
            }
        }
        visit(definition.root);
        return Array.from(result).map(id => availability(id)).join(", ");
    }
    function references(id) {
        const refs = [];
        for (const panel of studio.panels)
            for (const e of panel.elements)
                if (e.type === "widget" && e.plugin === id)
                    refs.push(panel.name + " · " + e.id + (e.presentation?.type ? " (local override)" : ""));
        return refs;
    }
    function inspect(url) {
        source = url;
        review = widgetStore.reviewPackage(url);
        if (!review.id) {
            message = widgetStore.error;
            return;
        }
        removal = {};
        confirmation.open();
    }
    function availability(id) {
        if (!id.startsWith("ext."))
            return id;
        const item = previewProvider.extensions.find(e => e.id === id);
        return id + " · " + (!item ? "Missing" : item.issue || (!item.enabled ? "Disabled" : item.online ? "Online" : "Offline"));
    }
    component Info: Label {
        Layout.fillWidth: true
        wrapMode: Text.Wrap
        textFormat: Text.PlainText
        color: library.studio.muted
        visible: !!text
    }
    contentItem: ColumnLayout {
        spacing: 12
        RowLayout {
            StudioButton {
                text: "Widgets"
                checked: !library.providers
                onClicked: {
                    library.providers = false;
                    library.message = "";
                }
            }
            StudioButton {
                text: "Extensions"
                checked: library.providers
                onClicked: {
                    library.providers = true;
                    library.message = "";
                }
            }
            Item {
                Layout.fillWidth: true
            }
            StudioButton {
                visible: !library.providers
                text: "Install / Update…"
                primary: true
                onClicked: packageFile.open()
            }
            StudioButton {
                visible: !library.providers
                text: "Folder…"
                onClicked: folder.open()
            }
            StudioButton {
                visible: library.providers
                text: "Refresh"
                onClicked: previewProvider.reloadProviders()
            }
        }
        Info {
            text: library.providers ? "Only register trusted services. Disabling disconnects AKPT and leaves the service process under its owner's control." : "Library changes take effect immediately on linked panels. Use the import arrow for single-file JSON widgets."
        }
        Info {
            text: library.message
            color: library.studio.green
        }
        ListView {
            id: list
            clip: true
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 8
            ScrollBar.vertical: ScrollBar {}
            model: !library.visible ? [] : library.providers ? previewProvider.extensions : widgetStore.ids.map(id => widgetStore.load(id))
            Info {
                width: list.width
                visible: list.count === 0
                text: "No extensions registered. Install a trusted Provider1 manifest in the AKPT providers directory."
            }
            delegate: Rectangle {
                id: row
                required property var modelData
                readonly property var info: modelData.metadata || modelData
                readonly property bool builtin: !!widgetStore.factory(modelData.id || "").root
                width: list.width - 14
                height: line.implicitHeight + 24
                color: "#292e35"
                border.color: library.studio.green
                border.width: !library.providers && row.modelData.id === library.selectedWidget ? 1 : 0
                radius: 10
                ColumnLayout {
                    id: line
                    x: 12
                    y: 12
                    width: parent.width - 24
                    spacing: 6
                    RowLayout {
                        Label {
                            text: row.info.name || ({
                                    "org.akpt.clock": "Clock",
                                    "org.akpt.battery": "Battery",
                                    "org.akpt.systemmonitor": "System monitor"
                                })[row.modelData.id] || row.modelData.id || ""
                            font.bold: true
                            textFormat: Text.PlainText
                            Layout.fillWidth: true
                            elide: Text.ElideRight
                        }
                        StudioCheck {
                            visible: library.providers && !row.modelData.issue
                            text: "Enabled"
                            checked: !!row.modelData.enabled
                            onClicked: if (!previewProvider.enableProvider(row.modelData.id, checked))
                                library.message = "Unable to change registration"
                        }
                        StudioButton {
                            visible: !library.providers
                            text: "Export…"
                            onClicked: {
                                library.exporting = row.modelData;
                                exportFile.open();
                            }
                        }
                        StudioButton {
                            visible: !library.providers && !row.builtin
                            text: "Remove…"
                            onClicked: {
                                library.review = {};
                                library.removal = row.modelData;
                                confirmation.open();
                            }
                        }
                    }
                    Info {
                        text: [row.modelData.id, row.info.author, row.info.license, row.info.version ? "Version " + row.info.version : ""].filter(Boolean).join("   ·   ")
                    }
                    Info {
                        text: row.info.description || ""
                    }
                    Info {
                        text: {
                            const entry = row.modelData;
                            if (!library.providers)
                                return [library.dependencies(entry), ...library.references(entry.id)].filter(Boolean).join("\n");
                            const actions = Array.isArray(entry.actions) ? entry.actions : [];
                            return [
                                library.availability(entry.id), entry.service, entry.origin,
                                "Fields    " + Object.keys(entry.fields || {}).join(", "),
                                "Actions    " + actions.join(", ")
                            ].join("\n");
                        }
                    }
                }
            }
        }
    }
    FileDialog {
        id: packageFile
        nameFilters: ["Portable widget (*.akptwidget)"]
        onAccepted: library.inspect(selectedFile)
    }
    FolderDialog {
        id: folder
        title: "Choose a folder containing widget.json"
        onAccepted: library.inspect(selectedFolder)
    }
    FileDialog {
        id: exportFile
        fileMode: FileDialog.SaveFile
        defaultSuffix: "akptwidget"
        nameFilters: ["Portable widget (*.akptwidget)"]
        onAccepted: {
            const doc = library.exporting;
            const id = widgetStore.factory(doc.id).root ? "copy." + doc.id : doc.id;
            library.message = widgetStore.exportPackage(selectedFile, id, doc.root) ? "Package exported" : widgetStore.error;
        }
    }
    Dialog {
        id: confirmation
        anchors.centerIn: parent
        width: library.width - 28
        modal: true
        readonly property bool removing: !!library.removal.id
        readonly property var detail: removing ? library.removal : library.review
        title: removing ? "Remove widget?" : detail.update ? "Update shared widget?" : "Install widget?"
        standardButtons: Dialog.Ok | Dialog.Cancel
        onOpened: removeInstances.checked = false
        contentItem: ColumnLayout {
            StudioCheck {
                id: removeInstances
                visible: confirmation.removing && library.references(confirmation.detail.id).length > 0
                text: "Also remove these instances from the panel draft"
            }
            ScrollView {
                Layout.fillWidth: true
                implicitHeight: Math.min(summary.implicitHeight, library.height - 220)
                clip: true
                contentWidth: availableWidth
                Label {
                    id: summary
                    width: parent.width
                    textFormat: Text.PlainText
                    wrapMode: Text.Wrap
                    text: {
                        const d = confirmation.detail;
                        const meta = d.metadata || {};
                        if (!d.id)
                            return "";
                        const refs = library.references(d.id);
                        let detail = "Widget API 1   ·   " + d.images + " embedded images";
                        if (confirmation.removing) {
                            detail = removeInstances.checked
                                ? "Apply the draft to remove these instances and local overrides. Undo restores the draft only."
                                : "Panel references are preserved. Linked instances will show Missing widget until reinstalled.";
                        }
                        return [
                            [meta.name, d.id, meta.version, meta.author, meta.license].filter(Boolean).join("  ·  "),
                            meta.description, detail,
                            ...(d.providers || []).map(id => library.availability(id)),
                            ...(d.actions || []),
                            refs.length ? "Current panel references\n" + refs.join("\n") : ""
                        ].filter(Boolean).join("\n\n");
                    }
                }
            }
        }
        onAccepted: {
            const ok = removing ? widgetStore.uninstall(detail.id, detail) : widgetStore.installPackage(library.source, detail.token);
            library.message = ok ? (removing ? "Widget removed" : "Widget installed") : widgetStore.error;
            if (ok && removing && removeInstances.checked) {
                if (manager.removeWidgetReferences(detail.id)) {
                    library.studio.select();
                    library.message = "Widget removed · Apply the panel draft to remove instances";
                } else
                    library.message = "Widget removed · Panel references could not be changed";
            }
        }
    }
}
