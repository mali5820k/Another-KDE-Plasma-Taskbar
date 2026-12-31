// SPDX-License-Identifier: MIT
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls

PanelFlyout {
    id: backgroundMenu
    objectName: "akpt-background-menu"
    property var entry: ({})
    property bool inMenu: false
    function display(item, anchor, options, hidden) {
        entry = item;
        inMenu = hidden;
        colors = backgroundMenu.panel.colorsFor(options);
        openAt(anchor, 306, 198);
    }
    function place(destination) {
        backgroundMenu.panel.desktopStatus.setTrayPlacement(entry.identity, entry.visibilityId, destination);
        dismiss();
    }
    Connections {
        target: backgroundMenu.panel.panelController
        function onTrayItemsChanged() {
            if (backgroundMenu.visible && !backgroundMenu.panel.panelController.trayItems.some(item =>
                    item.key === backgroundMenu.entry.key && item.instance === backgroundMenu.entry.instance))
                backgroundMenu.dismiss();
        }
    }
    Label {
        anchors { top: parent.top; left: parent.left; right: parent.right; margins: 14 }
        text: backgroundMenu.entry.title || ""
        textFormat: Text.PlainText
        color: backgroundMenu.colors.text
        elide: Text.ElideRight
        font.bold: true
        font.pixelSize: 14
    }
    Column {
        anchors { left: parent.left; right: parent.right; margins: 7; top: parent.top; topMargin: 43 }
        ActionRow {
            rowColors: backgroundMenu.colors
            text: "Open"
            icon.name: "document-open"
            onClicked: {
                backgroundMenu.panel.panelController.activateTrayItem(backgroundMenu.entry.key, 0, 0);
                backgroundMenu.dismiss();
            }
        }
        ActionRow {
            rowColors: backgroundMenu.colors
            text: backgroundMenu.inMenu ? "Show on panel" : "Move to tray menu"
            icon.name: backgroundMenu.inMenu ? "go-down" : "go-up"
            onClicked: backgroundMenu.place(backgroundMenu.inMenu ? "Panel" : "Menu")
        }
        ActionRow {
            rowColors: backgroundMenu.colors
            text: "Hide from panel and menu"
            icon.name: "visibility-hidden"
            onClicked: backgroundMenu.place("Hide")
        }
        ActionRow {
            rowColors: backgroundMenu.colors
            objectName: "quitBackgroundApp"
            text: "Quit (force after 3s if needed)"
            icon.name: "application-exit"
            onClicked: {
                backgroundMenu.dismiss();
                backgroundMenu.panel.panelController.requestBackgroundQuit(backgroundMenu.entry.key);
            }
        }
    }
}
