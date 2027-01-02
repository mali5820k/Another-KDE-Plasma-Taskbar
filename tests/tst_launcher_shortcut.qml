// SPDX-License-Identifier: MIT
import QtQuick
import QtTest
import "../qml"

Rectangle {
    width: 340
    height: 270
    LauncherShortcutEditor {
        id: editor
        width: parent.width
        shortcut: QtObject {
            property bool busy: false
            property string current: ""
            property string message: ""
            property bool conflict: false
            property int assigned: -1
            signal saved()
            function label(key) { return String(key); }
            function configure(key) { assigned = key; saved(); }
            function refresh() {}
            function cancel() {}
        }
    }
    TestCase {
        name: "LauncherRecorder"
        when: windowShown
        function test_record() {
            const record = findChild(editor, "setLauncherShortcut");
            const save = findChild(editor, "saveLauncherShortcut");
            mouseClick(record);
            keyClick(Qt.Key_Escape);
            verify(!editor.editing);
            mouseClick(record);
            keyClick(Qt.Key_Meta);
            compare(editor.candidate, Qt.Key_Meta);
            compare(editor.shortcut.assigned, -1);
            mouseClick(save);
            compare(editor.shortcut.assigned, Qt.Key_Meta);
            mouseClick(record);
            keyClick(Qt.Key_Space, Qt.MetaModifier);
            compare(editor.candidate, Qt.Key_Space | Qt.MetaModifier);
            compare(editor.shortcut.assigned, Qt.Key_Meta);
            mouseClick(save);
            compare(editor.shortcut.assigned, Qt.Key_Space | Qt.MetaModifier);
        }
    }
}
