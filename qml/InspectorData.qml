// SPDX-License-Identifier: MIT
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

InspectorOptions {
    required property var inspector
    id: bindingPage
    InspectorControls.Note {
        visible: !!text
        text: {
            const id = bindingPage.inspector.selectedNode.provider || "";
            if (!id.startsWith("ext."))
                return "";
            const extension = bindingPage.inspector.provider.extensions.find(x => x.id === id);
            return id + " · " + (!extension ? "Missing registration" : extension.issue || (!extension.enabled ? "Disabled in Library → Extensions" : extension.online ? "Online" : "Waiting for provider"));
        }
    }
    visible: bindingPage.inspector.current === "Data"
    Layout.fillWidth: true
    readonly property var providers: Array.from(bindingPage.inspector.provider.providerIds).filter(id => !id || bindingPage.inspector.provider.compatibleFields(id, bindingPage.inspector.selectedNode.type || "").length).concat(bindingPage.inspector.repeating && bindingPage.inspector.selectedNode.type !== "progress" ? ["item"] : [])
    function connectSource(id) {
        let keys = bindingPage.inspector.provider.compatibleFields(id, bindingPage.inspector.selectedNode.type || "");
        let field = id === "account" ? "name" : id === "item" ? (bindingPage.inspector.selectedNode.type === "icon" ? "iconName" : bindingPage.inspector.workspace.menuScope ? "name" : "title") : bindingPage.inspector.selectedNode.type === "progress" ? "percent" : "text";
        if (id !== "item" && !keys.includes(field))
            field = keys[0] || "";
        bindingPage.inspector.workspace.patch({
            provider: id,
            field,
            format: ""
        });
    }
    readonly property var fields: bindingPage.inspector.selectedNode.provider === "item" ? bindingPage.inspector.workspace.menuScope ? {
        name: "string",
        genericName: "string",
        iconName: "string",
        id: "string"
    } : {
        name: "string",
        title: "string",
        iconName: "string",
        count: "number",
        running: "boolean",
        attention: "boolean",
        active: "boolean",
        grouped: "boolean"
    } : bindingPage.inspector.provider.fields(bindingPage.inspector.selectedNode.provider || "")
    readonly property var keys: Object.keys(fields).filter(k => bindingPage.inspector.selectedNode.type === "progress" ? String(fields[k]).startsWith("number") : bindingPage.inspector.selectedNode.type === "icon" ? k === "iconName" : true)
    readonly property var sample: {
        const tick = bindingPage.inspector.provider.revision;
        return bindingPage.inspector.provider.widgetInfo(bindingPage.inspector.selectedNode.provider || "");
    }
    InspectorControls.Note {
        visible: !bindingPage.inspector.textNode && !["progress", "icon"].includes(bindingPage.inspector.selectedNode.type)
        text: "Select a text, icon, button or progress primitive in the hierarchy to bind live data."
    }
    InspectorOptions {
        Layout.fillWidth: true
        visible: bindingPage.inspector.textNode || ["progress", "icon"].includes(bindingPage.inspector.selectedNode.type)
        Label {
            text: "Bind " + (bindingPage.inspector.selectedNode.type === "progress" ? "value" : bindingPage.inspector.selectedNode.type === "icon" ? "icon" : "text")
            font.bold: true
        }
        InspectorControls.Pick {
            caption: "Source"
            choices: bindingPage.providers
            names: choices.map(id => ({
                        "": "Static",
                        clock: "System clock",
                        account: "Current user",
                        system: "System monitor",
                        battery: "Battery",
                        item: "Native item"
                    })[id] || bindingPage.inspector.provider.providerName(id))
            choice: bindingPage.inspector.selectedNode.provider || ""
            onEdited: v => bindingPage.connectSource(v)
        }
        InspectorControls.Pick {
            caption: "Field"
            visible: !!bindingPage.inspector.selectedNode.provider
            choices: bindingPage.keys
            choice: bindingPage.inspector.selectedNode.field || "text"
            onEdited: v => bindingPage.inspector.workspace.patch({
                    field: v,
                    format: ""
                })
        }
        InspectorControls.Note {
            visible: !!bindingPage.inspector.selectedNode.provider
            text: (bindingPage.fields[bindingPage.inspector.selectedNode.field || "text"] || "Unavailable") + "  ·  " + (bindingPage.inspector.selectedNode.provider === "item" ? "Native sample" : bindingPage.sample[bindingPage.inspector.selectedNode.field || "text"] ?? "Unavailable")
        }
        InspectorControls.Note {
            text: bindingPage.inspector.provider.fieldDescription(bindingPage.inspector.selectedNode.provider || "", bindingPage.inspector.selectedNode.field || "text")
            visible: !!text && !!bindingPage.inspector.selectedNode.provider
        }
        InspectorControls.Pick {
            caption: "Format"
            visible: bindingPage.inspector.selectedNode.provider === "clock"
            choices: ["", "HH:mm", "HH:mm:ss", "h:mm AP", "MMM d", "ddd, MMM d", "yyyy-MM-dd", "h:mm:ss AP", "M/d/yy"]
            names: ["Default", "24 hour", "With seconds", "12 hour", "Month and day", "Weekday and date", "ISO date", "12 hour + seconds", "Month/day/year"]
            choice: bindingPage.inspector.selectedNode.format || ""
            onEdited: v => bindingPage.inspector.workspace.patch({
                    format: v
                })
        }
        InspectorControls.Input {
            caption: "Format"
            visible: !!bindingPage.inspector.selectedNode.provider && bindingPage.inspector.selectedNode.provider !== "clock" && bindingPage.inspector.textNode
            value: bindingPage.inspector.selectedNode.format || "{value}"
            onEdited: v => bindingPage.inspector.workspace.patch({
                    format: v
                })
        }
        InspectorControls.Input {
            caption: "Fallback"
            visible: bindingPage.inspector.textNode && !!bindingPage.inspector.selectedNode.provider
            value: bindingPage.inspector.selectedNode.fallback || "—"
            onEdited: v => bindingPage.inspector.workspace.patch({
                    fallback: v
                })
        }
        StudioCheck {
            visible: !!bindingPage.inspector.selectedNode.provider
            text: "Hide when unavailable"
            checked: !!bindingPage.inspector.selectedNode.hideUnavailable
            onClicked: bindingPage.inspector.workspace.patch({
                hideUnavailable: checked
            })
        }
    }
    InspectorControls.Full {
        text: "Refresh providers"
        onClicked: bindingPage.inspector.provider.reloadProviders()
    }
}
