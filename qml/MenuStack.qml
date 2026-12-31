// SPDX-License-Identifier: MIT
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "Presentation.js" as Presentation

Rectangle {
    id: stack
    required property var colors
    objectName: "nestedMenus"
    required property var provider
    required property var store
    required property var host
    required property var applications
    required property color accent
    required property int revision
    property var pages: []
    property Item opener: null
    readonly property var page: pages[pages.length - 1] || ({})
    readonly property string kind: page.menuType || "custom"
    signal dismiss
    visible: pages.length > 0
    color: stack.colors.background
    // Keep unused page space from sending clicks into the controls beneath it.
    MouseArea { anchors.fill: parent; acceptedButtons: Qt.AllButtons }
    radius: 10
    clip: true
    function open(definition) {
        if (pages.length >= 12) return;
        if (!pages.length) opener = stack.Window.window?.activeFocusItem ?? null;
        pages = pages.concat([definition]);
        search.clear();
        (kind === "applications" ? search : backButton).forceActiveFocus();
    }
    Keys.onEscapePressed: back()
    function back() {
        pages = pages.slice(0, -1);
        if (!pages.length) dismiss();
        else (kind === "applications" ? search : backButton).forceActiveFocus();
    }
    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 12
        RowLayout {
            StudioButton {
                id: backButton
                objectName: "menuBack"
                palette.button: stack.colors.tertiary
                palette.text: stack.colors.buttonText
                palette.mid: stack.colors.border
                text: "‹  Back"
                onClicked: stack.back()
            }
            Label {
                text: stack.page.text || "Menu"
                textFormat: Text.PlainText
                font.bold: true
                color: stack.colors.text
                elide: Text.ElideRight
                Layout.fillWidth: true
            }
        }
        StudioField {
            id: search
            searchField: true
            visible: stack.kind === "applications"
            Layout.fillWidth: true
            placeholderText: "Search applications"
            onAccepted: (appList.currentItem as ItemDelegate)?.click()
            Keys.onDownPressed: if (appList.count) {
                if (text.trim()) appList.incrementCurrentIndex();
                appList.forceActiveFocus();
            }
        }
        ListView {
            visible: search.visible
            id: appList
            objectName: "submenuApplications"
            onModelChanged: {
                currentIndex = model.length ? 0 : -1;
                positionViewAtBeginning();
            }
            Keys.onLeftPressed: stack.back()
            Keys.onEnterPressed: (currentItem as ItemDelegate)?.click()
            Keys.onReturnPressed: (currentItem as ItemDelegate)?.click()
            Keys.onUpPressed: event => {
                if (currentIndex <= 0) search.forceActiveFocus();
                else event.accepted = false;
            }
            Layout.fillHeight: true
            Layout.fillWidth: true
            clip: true
            model: visible ? stack.applications.filter(a => a.name.toLowerCase().includes(search.text.toLowerCase())) : []
            delegate: ItemDelegate {
                id: appButton
                required property var modelData
                width: ListView.view.width
                text: modelData.name
                height: 38
                icon.name: modelData.iconSource ? "" : modelData.iconName
                icon.source: modelData.iconSource || ""
                icon.color: "transparent"
                palette.buttonText: stack.colors.text
                Accessible.selected: highlighted
                highlighted: ListView.isCurrentItem && (appList.activeFocus || (search.activeFocus && !!search.text.trim()))
                background: Rectangle {
                    radius: 6
                    color: appButton.hovered || appButton.highlighted ? stack.colors.tertiary : "transparent"
                    border.color: appButton.highlighted ? stack.accent : "transparent"
                }
                onClicked: if (stack.host && stack.provider.launchApplication(modelData.id)) stack.dismiss()
            }
        }
        SessionActions {
            colors: stack.colors
            visible: stack.kind === "session"
            actions: stack.page.actions || Object.keys(Presentation.sessionLabels)
            vertical: true
            backend: stack.host?.sessionBackend ?? null
            Layout.fillWidth: true
            onDismiss: stack.dismiss()
        }
        ScrollView {
            visible: stack.kind === "custom" || stack.kind === "shared"
            Layout.fillHeight: true
            Layout.fillWidth: true
            clip: true
            WidgetNode {
                preview: !stack.host
                menuHost: stack
                popupHost: stack.host
                dataSource: stack.provider
                revision: stack.revision
                accent: stack.accent
                node: stack.kind === "shared" ? stack.store.runtimeDocument(stack.page.menuId || "").root ||
                      {type:"text", text:"Shared widget unavailable"} : {type:"column", spacing:6, children:stack.page.children || []}
            }
        }
        Item { visible: stack.kind === "session"; Layout.fillHeight: true }
    }
}
