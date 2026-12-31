// SPDX-License-Identifier: MIT
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts

ColumnLayout {
    required property var inspector
    id: seq
    objectName: "sequenceEditor"
    Layout.fillWidth: true
    spacing: 8
    property int selected: 0
    readonly property var steps: seq.inspector.selectedNode.sequence?.steps ?? []
    readonly property int at: Math.min(selected, Math.max(0, steps.length - 1))
    readonly property var step: steps[at] ?? {}
    readonly property bool reads: ["wait", "if"].includes(step.kind)
    readonly property bool calls: step.kind === "provider"
    readonly property string argumentType: calls ? seq.inspector.provider.argumentType(step.provider, step.target) : "string"
    readonly property var sources: Array.from(seq.inspector.provider.providerIds).filter(id => id && (calls ? seq.inspector.provider.actions(id).length : Object.keys(seq.inspector.provider.fields(id)).length))
    function save(list, index) {
        seq.inspector.workspace.patch({sequence: {version: 1, steps: list}});
        selected = Math.max(0, index);
    }
    function replace(value) {
        const list = steps.slice();
        list[at] = value;
        save(list, at);
    }
    function edit(changes) {
        replace(Object.assign({}, step, changes));
    }
    function move(delta) {
        const list = steps.slice();
        list.splice(at + delta, 0, list.splice(at, 1)[0]);
        save(list, at + delta);
    }
    function call(id, target) {
        const type = seq.inspector.provider.argumentType(id, target);
        replace({kind: "provider", provider: id, target: target, argument: type === "boolean" ? "false" : type === "integer" ? "0" : ""});
    }
    function condition(kind, id) {
        const field = Object.keys(seq.inspector.provider.fields(id))[0];
        const item = {kind: kind, provider: id, field: field, argument: String(seq.inspector.provider.info(id)[field] ?? "")};
        if (kind === "wait")
            item.ms = 3000;
        replace(item);
    }
    function simulate() {
        const lines = [];
        for (let i = 0; i < steps.length; ++i) {
            const s = steps[i];
            const prefix = (i + 1) + ". ";
            if (s.kind === "if" || s.kind === "wait") {
                const current = seq.inspector.provider.info(s.provider)[s.field];
                const match = current !== undefined && String(current) === s.argument;
                if (s.kind === "wait" && !match) {
                    lines.push(prefix + "Would wait up to " + s.ms + " ms");
                    break;
                }
                lines.push(prefix + (match ? "Matched" : "Skip next step"));
                if (!match)
                    ++i;
            } else if (s.kind === "delay")
                lines.push(prefix + "Pause " + s.ms + " ms");
            else
                lines.push(prefix + (s.kind === "launch" ? "Open " : s.provider + " → ") + s.target);
        }
        simulation.text = lines.join("\n");
    }
    onStepsChanged: simulation.text = ""
    InspectorControls.Pick {
        caption: "Step"
        choices: seq.steps.map((s, i) => String(i))
        names: seq.steps.map((s, i) => (i + 1) + " · " + (s.target || s.kind))
        choice: String(seq.at)
        onEdited: v => seq.selected = Number(v)
    }
    RowLayout {
        StudioButton {
            text: "Add step"
            enabled: seq.steps.length < 32
            onClicked: seq.save(seq.steps.concat([{kind: "delay", ms: 500}]), seq.steps.length)
        }
        StudioButton {
            text: "↑"
            hint: "Move earlier"
            enabled: seq.at > 0
            onClicked: seq.move(-1)
        }
        StudioButton {
            text: "↓"
            hint: "Move later"
            enabled: seq.at + 1 < seq.steps.length
            onClicked: seq.move(1)
        }
        StudioButton {
            text: "Remove"
            enabled: seq.steps.length > 1
            onClicked: seq.save(seq.steps.filter((s, i) => i !== seq.at), seq.at - 1)
        }
    }
    InspectorControls.Pick {
        caption: "Operation"
        choices: ["delay", "wait"].concat(seq.at + 1 < seq.steps.length ? ["if"] : [], seq.inspector.apps.length ? ["launch"] : [], Array.from(seq.inspector.provider.providerIds).some(id => seq.inspector.provider.actions(id).length) ? ["provider"] : [])
        names: choices.map(k => ({"delay":"Pause", "wait":"Wait for value", "if":"If value matches", "launch":"Open application", "provider":"Provider action"})[k])
        choice: seq.step.kind || ""
        onEdited: v => {
            if (v === "delay")
                seq.replace({kind:v, ms:500});
            else if (v === "launch")
                seq.replace({kind:v, target:seq.inspector.apps[0].id});
            else if (v === "provider") {
                const id = Array.from(seq.inspector.provider.providerIds).find(i => seq.inspector.provider.actions(i).length);
                seq.call(id, seq.inspector.provider.actions(id)[0]);
            } else
                seq.condition(v, "clock");
        }
    }
    InspectorControls.Pick {
        visible: seq.step.kind === "launch"
        caption: "Application"
        choices: seq.inspector.apps.map(app => app.id)
        names: seq.inspector.apps.map(app => app.name)
        choice: seq.step.target || ""
        onEdited: v => seq.edit({target:v})
    }
    InspectorControls.Pick {
        visible: seq.reads || seq.calls
        caption: "Provider"
        choices: seq.sources
        names: choices.map(id => seq.inspector.provider.providerName(id))
        choice: seq.step.provider || ""
        onEdited: v => seq.calls ? seq.call(v, seq.inspector.provider.actions(v)[0]) : seq.condition(seq.step.kind, v)
    }
    InspectorControls.Pick {
        visible: seq.reads || seq.calls
        caption: seq.calls ? "Action" : "Field"
        choices: seq.calls ? seq.inspector.provider.actions(seq.step.provider) : Object.keys(seq.inspector.provider.fields(seq.step.provider || ""))
        choice: seq.step.field || seq.step.target || ""
        onEdited: v => seq.calls ? seq.call(seq.step.provider, v) : seq.edit({field:v})
    }
    StudioCheck {
        visible: seq.argumentType === "boolean"
        text: "Argument"
        checked: seq.step.argument === "true"
        onClicked: seq.edit({argument:String(checked)})
    }
    InspectorControls.NumberField {
        visible: seq.argumentType === "integer"
        caption: "Argument"
        low: -2147483647
        high: 2147483647
        amount: Number(seq.step.argument) || 0
        unit: ""
        onEdited: v => seq.edit({argument:String(v)})
    }
    InspectorControls.Input {
        visible: (seq.calls || seq.reads) && seq.argumentType === "string"
        caption: seq.reads ? "Equals" : "Argument"
        value: seq.step.argument || ""
        onEdited: v => seq.edit({argument:v})
    }
    InspectorControls.NumberField {
        visible: ["delay", "wait"].includes(seq.step.kind)
        caption: seq.reads ? "Timeout" : "Duration"
        low: 1
        high: 30000
        amount: seq.step.ms || 500
        unit: " ms"
        onEdited: v => seq.edit({ms:v})
    }
    InspectorControls.Note {
        text: seq.step.kind === "if" ? "A mismatch skips the next step." : "The panel asks before each run. Closing the review cancels remaining steps."
    }
    StudioButton {
        text: "Simulate with current values"
        onClicked: seq.simulate()
    }
    InspectorControls.Note {
        id: simulation
        objectName: "sequenceSimulation"
        visible: !!text
    }
}
