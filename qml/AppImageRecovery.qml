// SPDX-License-Identifier: MIT
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs as Dialogs

ColumnLayout {
    id: recovery
    required property var catalog
    property string original: ""
    property bool searching: false
    property var matches: []
    signal chosen(string path)
    Layout.fillWidth: true
    spacing: 6

    function start(path, folder = "") {
        original = path;
        matches = [];
        searching = true;
        recovery.catalog.searchAppImage(path, folder);
    }
    function stop() {
        if (searching)
            recovery.catalog.cancelAppImageSearch();
        searching = false;
        matches = [];
    }
    Connections {
        target: recovery.catalog
        function onAppImageSuggestions(results) {
            if (recovery.searching) {
                recovery.matches = results;
                recovery.searching = false;
            }
        }
    }
    Dialogs.FolderDialog {
        id: folder
        title: "Search for the moved AppImage"
        onAccepted: recovery.start(recovery.original, recovery.catalog.localPath(selectedFolder))
    }
    RowLayout {
        Layout.fillWidth: true
        Label {
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            text: recovery.searching ? "Looking for the AppImage…" : recovery.matches.length
                  ? "Suggested location" + (recovery.matches.length > 1 ? "s" : "")
                  : "No match found in the folders checked."
        }
        StudioButton { text: "Search folder…"; onClicked: folder.open() }
    }
    Repeater {
        model: recovery.matches
        delegate: RowLayout {
            id: matchRow
            required property var modelData
            Layout.fillWidth: true
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 3
                Label {
                    Layout.fillWidth: true
                    text: matchRow.modelData.path
                    textFormat: Text.PlainText
                    wrapMode: Text.Wrap
                }
                Label {
                    Layout.fillWidth: true
                    wrapMode: Text.Wrap
                    color: matchRow.modelData.sampled ? "#9bdca6" : "#ffcb87"
                    text: matchRow.modelData.sampled ? "File size and samples match" : "Filename only · check that you trust this file"
                    font.pixelSize: 12
                }
            }
            StudioButton {
                text: "Use this file"
                Accessible.name: text + " " + matchRow.modelData.path
                onClicked: recovery.chosen(matchRow.modelData.path)
            }
        }
    }
}
