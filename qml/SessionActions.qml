// SPDX-License-Identifier: MIT
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "Presentation.js" as Presentation

ColumnLayout {
    id: controls
    required property var colors
    property var actions: Object.keys(Presentation.sessionLabels)
    property var backend: null
    property bool vertical: false
    property bool compact: false
    property string pending: ""
    property string error: ""
    signal dismiss
    visible: actions.length > 0
    spacing: 6
    function reset() {
        pending = "";
        error = "";
        if (backend && visible)
            backend.refreshSessionActions();
    }
    onVisibleChanged: if (visible) reset()
    Component.onCompleted: reset()
    Connections {
        target: controls.backend
        function onSessionResult(message) {
            if (!controls.visible) return;
            controls.error = message;
            if (!message) controls.dismiss();
        }
    }
    Flow {
        Layout.fillWidth: true
        Layout.preferredHeight: childrenRect.height
        visible: !controls.pending
        spacing: controls.compact ? 2 : 6
        Repeater {
            model: controls.actions
            ItemDelegate {
                id: actionButton
                focusPolicy: Qt.StrongFocus
                required property string modelData
                objectName: "session:" + modelData
                width: controls.vertical ? parent.width : implicitWidth
                height: controls.compact ? 34 : controls.vertical ? 42 : 32
                icon.name: Presentation.sessionIcons[modelData]
                icon.width: 20
                icon.height: 20
                icon.color: controls.compact ? controls.colors.cardText : controls.colors.buttonText
                spacing: 10
                hoverEnabled: true
                opacity: enabled ? 1 : .5
                background: Rectangle {
                    radius: 7
                    color: actionButton.down ? Qt.alpha(controls.colors.primary, .32) :
                           actionButton.hovered ? Qt.alpha(controls.colors.primary, .2) :
                           controls.compact ? "transparent" : controls.colors.tertiary
                    border.width: actionButton.visualFocus ? 2 : 0
                    border.color: controls.colors.primary
                }
                readonly property bool sleepMode: ["sleep", "hibernate"].includes(modelData)
                enabled: !controls.backend || (!sleepMode && modelData !== "switchUser") || !!controls.backend.state[modelData]
                Accessible.name: text + (enabled ? "" : " unavailable")
                text: Presentation.sessionLabels[modelData]
                font.pixelSize: 13
                horizontalPadding: 10
                verticalPadding: 4
                palette.button: controls.colors.tertiary
                palette.buttonText: controls.compact ? controls.colors.cardText : controls.colors.buttonText
                palette.text: controls.compact ? controls.colors.cardText : controls.colors.buttonText
                palette.windowText: controls.compact ? controls.colors.cardText : controls.colors.buttonText
                palette.mid: controls.colors.border
                onClicked: {
                    if (!controls.backend) return;
                    controls.error = "";
                    if (sleepMode) controls.pending = modelData;
                    else controls.backend.requestSessionAction(modelData);
                }
            }
        }
    }
    RowLayout {
        visible: !!controls.pending
        Layout.alignment: Qt.AlignHCenter
        StudioButton { text: "Cancel"; onClicked: controls.pending = "" }
        StudioButton {
            text: Presentation.sessionLabels[controls.pending] || ""
            primary: true
            onClicked: if (controls.backend && controls.pending) {
                controls.backend.requestSessionAction(controls.pending);
                controls.pending = "";
            }
        }
    }
    Label {
        visible: !!text
        text: controls.error
        textFormat: Text.PlainText
        wrapMode: Text.Wrap
        Layout.fillWidth: true
    }
}
