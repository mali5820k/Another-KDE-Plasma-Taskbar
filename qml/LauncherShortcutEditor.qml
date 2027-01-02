// SPDX-License-Identifier: MIT
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ColumnLayout {
    id: editor
    required property var shortcut
    property bool editing: false
    property bool recording: false
    property bool metaDown: false
    property int candidate: 0
    readonly property bool foreground: visible && Window.active
    onForegroundChanged: {
        if (foreground) shortcut.refresh();
        else if (recording) cancel();
    }
    onVisibleChanged: if (!visible && editing) cancel()
    Keys.onEscapePressed: event => {
        event.accepted = editor.editing && !editor.shortcut.busy;
        if (event.accepted) editor.cancel();
    }
    spacing: 6
    Layout.fillWidth: true

    function stopRecording() {
        recording = false;
        metaDown = false;
    }
    function cancel() {
        stopRecording();
        editing = false;
        shortcut.cancel();
    }
    function selectKey(key: int) {
        candidate = key;
        stopRecording();
        save.forceActiveFocus();
    }
    Connections {
        target: editor.shortcut
        function onSaved() { editor.editing = false; }
    }
    Label {
        Layout.fillWidth: true
        text: "Keyboard shortcut  ·  " + (editor.shortcut.current || "Unassigned")
        textFormat: Text.PlainText
        wrapMode: Text.Wrap
    }
    StudioButton {
        id: record
        objectName: "setLauncherShortcut"
        Layout.fillWidth: true
        enabled: !editor.shortcut.busy
        text: editor.recording ? "Press a key…  (Esc to cancel)"
              : editor.editing ? (editor.candidate ? editor.shortcut.label(editor.candidate) : "Unassigned") + "  ·  Record again"
              : "Set keyboard shortcut…"
        onClicked: {
            editor.shortcut.cancel();
            editor.editing = true;
            editor.recording = true;
            editor.metaDown = false;
            forceActiveFocus();
        }
        Keys.onShortcutOverride: event => event.accepted = editor.recording
        Keys.onPressed: event => {
            if (!editor.recording) return;
            event.accepted = true;
            if (event.isAutoRepeat) return;
            if (event.key === Qt.Key_Escape) {
                editor.cancel();
                return;
            }
            if (event.key === Qt.Key_Meta) {
                editor.metaDown = !(event.modifiers & (Qt.ControlModifier | Qt.AltModifier | Qt.ShiftModifier));
                return;
            }
            editor.metaDown = false;
            if ([Qt.Key_Shift, Qt.Key_Control, Qt.Key_Alt, Qt.Key_AltGr, Qt.Key_unknown].includes(event.key)) return;
            editor.selectKey(event.key | event.modifiers);
        }
        Keys.onReleased: event => {
            if (!editor.recording) return;
            event.accepted = true;
            if (!event.isAutoRepeat && event.key === Qt.Key_Meta && editor.metaDown)
                editor.selectKey(Qt.Key_Meta);
        }
    }
    Label {
        Layout.fillWidth: true
        visible: !!editor.shortcut.message || editor.editing
        textFormat: Text.PlainText
        wrapMode: Text.Wrap
        text: editor.shortcut.message || (editor.recording ? "Press the keys together, or choose Use Meta for the Windows key."
              : editor.candidate ? "Save to enable the KWin launcher and replace its KDE shortcuts on all displays."
              : "Remove the launcher shortcut from KDE on all displays.")
    }
    RowLayout {
        visible: editor.editing
        enabled: !editor.shortcut.busy
        Layout.fillWidth: true
        StudioButton {
            visible: editor.recording
            text: "Use Meta"
            hint: "Use the Windows key even if Plasma intercepts it"
            onClicked: editor.selectKey(Qt.Key_Meta)
        }
        StudioButton {
            visible: editor.recording && !!editor.shortcut.current
            text: "Clear"
            onClicked: editor.selectKey(0)
        }
        StudioButton { text: "Cancel"; onClicked: editor.cancel() }
        StudioButton {
            id: save
            objectName: "saveLauncherShortcut"
            Layout.fillWidth: true
            visible: !editor.recording
            primary: true
            text: editor.shortcut.conflict ? "Reassign" : editor.candidate ? "Save shortcut" : "Clear shortcut"
            onClicked: {
                if (editor.shortcut.conflict) editor.shortcut.reassign();
                else editor.shortcut.configure(editor.candidate);
            }
        }
    }
}
