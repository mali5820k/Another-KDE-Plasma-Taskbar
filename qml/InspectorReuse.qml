// SPDX-License-Identifier: MIT
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts

InspectorOptions {
    required property var inspector
    id: page
    visible: page.inspector.current === "Reuse"
    Layout.fillWidth: true
    InspectorControls.Note {
        text: page.inspector.scopeText + ". Apply publishes draft changes. Publishing to the library changes shared users immediately."
    }
    InspectorControls.Note {
        visible: !!page.inspector.workspace.sharedId
        text: {
            const revision = page.inspector.store.revision;
            if (!page.inspector.workspace.sharedId || page.inspector.current !== "Reuse") return "";
            const doc = page.inspector.store.load(page.inspector.workspace.sharedId);
            if (!doc.root) return "Missing widget · " + page.inspector.workspace.sharedId;
            const deps = page.inspector.workspace.libraryDialog.dependencies(doc);
            return (doc.metadata?.version ? "Version " + doc.metadata.version : "No version specified") + (deps ? "\nUses " + deps : "");
        }
    }
    InspectorControls.Full {
        visible: !!page.inspector.workspace.sharedId
        text: "Open in widget library…"
        onClicked: page.inspector.workspace.libraryDialog.showWidget(page.inspector.workspace.sharedId)
    }
    InspectorControls.Full {
        readonly property var backup: {
            const revision = page.inspector.store.revision;
            return page.inspector.current === "Reuse" && page.inspector.workspace.sharedId ? page.inspector.store.previous(page.inspector.workspace.sharedId) : ({});
        }
        visible: !!backup.root
        text: "Load previous revision locally"
        onClicked: {
            page.inspector.workspace.path = "";
            page.inspector.workspace.storeTemplate(backup.root);
        }
    }
    InspectorControls.Full {
        text: "Use factory template"
        visible: page.inspector.workspace.sharedId.startsWith("org.akpt.") && !!page.inspector.store.factory(page.inspector.workspace.sharedId).root
        onClicked: {
            page.inspector.workspace.path = "";
            page.inspector.backend.setPresentation(page.inspector.selectedPanel.id, page.inspector.selectedElement.id, page.inspector.store.factory(page.inspector.workspace.sharedId).root);
        }
    }
    InspectorControls.Full {
        text: "Reset local override"
        visible: !page.inspector.workspace.editingContent
        enabled: page.inspector.workspace.menuScope ? !!page.inspector.workspace.options.entry : !!page.inspector.selectedElement?.presentation?.type
        onClicked: {
            page.inspector.workspace.path = "";
            if (page.inspector.workspace.menuScope)
                page.inspector.workspace.changeOptions({
                    entry: null
                });
            else
                page.inspector.backend.setPresentation(page.inspector.selectedPanel.id, page.inspector.selectedElement.id, {});
        }
    }
    InspectorControls.Full {
        text: "Save independent widget…"
        onClicked: page.inspector.workspace.prompt("Save independent widget")
    }
    InspectorControls.Full {
        visible: !!page.inspector.workspace.sharedId
        text: "Publish shared · " + page.inspector.workspace.publishedPanels.length + " panel(s)…"
        enabled: !!page.inspector.workspace.baseline.id
        onClicked: page.inspector.publishDialogControl.open()
    }
    InspectorControls.Full {
        text: "Export portable package…"
        onClicked: page.inspector.portableControl.open()
    }
    InspectorControls.Full {
        text: "Export widget JSON…"
        onClicked: page.inspector.exportFileControl.open()
    }
}
