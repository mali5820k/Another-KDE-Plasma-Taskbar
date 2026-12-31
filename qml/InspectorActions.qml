// SPDX-License-Identifier: MIT
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts

InspectorOptions {
    required property var inspector
    id: page
    visible: page.inspector.current === "Actions"
    Layout.fillWidth: true
    InspectorControls.Input {
        caption: "Tooltip"
        value: page.inspector.selectedNode.hint || ""
        onEdited: v => page.inspector.workspace.patch({
                hint: v
            })
    }
    InspectorControls.Note {
        visible: page.inspector.selectedNode.type !== "button"
        text: "Add or select a button to assign a click action. Preview never launches applications or calls providers."
    }
    InspectorOptions {
        visible: page.inspector.selectedNode.type === "button"
        Layout.fillWidth: true
        InspectorControls.Pick {
            caption: "Gesture"
            choices: ["click", "secondary", "double", "keyboard"]
            names: ["Click", "Secondary click", "Double-click", "Keyboard"]
            choice: page.inspector.selectedNode.trigger || "click"
            onEdited: v => page.inspector.workspace.patch({
                    trigger: v
                })
        }
        InspectorControls.Pick {
            caption: "Action"
            choices: ["none", "launch", "provider", "sequence"]
            names: ["None", "Open application", "Provider action", "Sequence"]
            choice: page.inspector.selectedNode.action || "none"
            onEdited: v => page.inspector.workspace.patch(v === "sequence" ? {
                    action: v, sequence: page.inspector.selectedNode.sequence ?? {version: 1, steps: [{kind: "delay", ms: 500}]}
                } : {
                    action: v,
                    target: "",
                    argument: ""
                })
        }
        Loader {
            active: page.inspector.selectedNode.action === "sequence"
            visible: active
            Layout.fillWidth: true
            sourceComponent: InspectorSequenceEditor { inspector: page.inspector }
        }
        InspectorControls.Pick {
            visible: page.inspector.selectedNode.action === "launch"
            caption: "Application"
            choices: page.inspector.apps.map(app => app.id)
            names: page.inspector.apps.map(app => app.name)
            choice: page.inspector.selectedNode.target || ""
            onEdited: v => page.inspector.workspace.patch({
                    target: v
                })
        }
        InspectorControls.Pick {
            visible: page.inspector.selectedNode.action === "provider"
            caption: "Provider"
            choices: Array.from(page.inspector.provider.providerIds).filter(id => page.inspector.provider.actions(id).length > 0)
            names: choices.map(id => page.inspector.provider.providerName(id))
            choice: page.inspector.selectedNode.actionProvider || page.inspector.selectedNode.provider || ""
            onEdited: v => page.inspector.workspace.patch({
                    actionProvider: v,
                    target: ""
                })
        }
        InspectorControls.Pick {
            id: actionSelection
            visible: page.inspector.selectedNode.action === "provider"
            caption: "Action"
            readonly property string argumentKind: {
                const providers = page.inspector.provider.providerIds;
                return page.inspector.provider.argumentType(page.inspector.selectedNode.actionProvider || page.inspector.selectedNode.provider || "", page.inspector.selectedNode.target || "");
            }
            choices: {
                const providers = page.inspector.provider.providerIds;
                return page.inspector.provider.actions(page.inspector.selectedNode.actionProvider || page.inspector.selectedNode.provider || "");
            }
            choice: page.inspector.selectedNode.target || ""
            onEdited: v => {
                const type = page.inspector.provider.argumentType(page.inspector.selectedNode.actionProvider || page.inspector.selectedNode.provider || "", v);
                page.inspector.workspace.patch({
                    target: v,
                    argument: type === "boolean" ? "false" : type === "integer" ? "0" : ""
                });
            }
        }
        StudioCheck {
            visible: page.inspector.selectedNode.action === "provider" && actionSelection.argumentKind === "boolean"
            text: "Argument"
            checked: page.inspector.selectedNode.argument === "true"
            onClicked: page.inspector.workspace.patch({
                argument: String(checked)
            })
        }
        InspectorControls.NumberField {
            visible: page.inspector.selectedNode.action === "provider" && actionSelection.argumentKind === "integer"
            caption: "Argument"
            low: -2147483647
            high: 2147483647
            amount: Number(page.inspector.selectedNode.argument) || 0
            unit: ""
            onEdited: v => page.inspector.workspace.patch({
                    argument: String(v)
                })
        }
        InspectorControls.Input {
            visible: page.inspector.selectedNode.action === "provider" && actionSelection.argumentKind === "string"
            caption: "Argument"
            value: page.inspector.selectedNode.argument || ""
            onEdited: v => page.inspector.workspace.patch({
                    argument: v
                })
        }
    }
}
