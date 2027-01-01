// SPDX-License-Identifier: MIT
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ColumnLayout {
    id: drawer
    required property var colors
    required property var backend
    property var header: ({})
    signal settings
    signal editingCapture
    readonly property bool hasCaptures: backend.notices.some(n => !!n.capture)
    property var expanded: ({})
    function reset() {
        expanded = {};
        history.positionViewAtBeginning();
    }
    anchors.margins: 16
    spacing: 12
    RowLayout {
        Layout.fillWidth: true
        PopoverHeader {
            ink: drawer.colors.text
            settings: drawer.header
            title: "Notifications"
        }
        StudioButton {
            text: "Settings"
            subtle: true
            palette.text: drawer.colors.text
            onClicked: drawer.settings()
        }
    }
    RowLayout {
        visible: drawer.backend.state.notificationControls === true
        Layout.fillWidth: true
        StudioCheck {
            text: "Do Not Disturb"
            palette.highlightedText: drawer.colors.selectedText
            checked: drawer.backend.state.notificationQuiet === true
            onClicked: drawer.backend.notificationPreferences(checked, drawer.backend.state.notificationSounds)
        }
        Item { Layout.fillWidth: true }
        StudioCheck {
            text: "Sounds"
            palette.highlightedText: drawer.colors.selectedText
            enabled: !drawer.backend.state.notificationQuiet
            checked: drawer.backend.state.notificationSounds === true
            onClicked: drawer.backend.notificationPreferences(drawer.backend.state.notificationQuiet, checked)
        }
    }
    RowLayout {
        visible: drawer.backend.state.notificationControls === true
        Layout.fillWidth: true
        StudioCombo {
            objectName: "notificationAudioChannel"
            Layout.fillWidth: true
            Layout.minimumWidth: 0
            Accessible.name: "Notification audio channel"
            model: ["Standard audio", "System notifications"]
            currentIndex: drawer.backend.state.notificationSystemChannel === true ? 1 : 0
            palette.button: drawer.colors.tertiary
            palette.text: drawer.colors.buttonText
            onActivated: index => drawer.backend.setNotificationSystemChannel(index === 1)
        }
        StudioButton {
            objectName: "testNotificationSound"
            text: "Test sound"
            enabled: drawer.backend.state.notificationSounds === true && !drawer.backend.state.notificationQuiet
            palette.button: drawer.colors.tertiary
            palette.text: drawer.colors.buttonText
            hint: "Play the default chime on the selected channel"
            onClicked: drawer.backend.testNotificationSound()
        }
    }
    RowLayout {
        visible: history.count > 0
        Layout.fillWidth: true
        Label {
            Layout.fillWidth: true
            color: drawer.colors.muted
            text: history.count + (history.count === 1 ? " message" : " messages")
        }
        StudioButton {
            objectName: "clearNotifications"
            visible: drawer.backend.notices.some(n => !n.capture)
            text: drawer.hasCaptures ? "Clear others" : "Clear all"
            palette.button: drawer.colors.tertiary
            palette.mid: drawer.colors.border
            hint: drawer.hasCaptures ? "Keep screenshots and clear other messages" : "Clear this panel’s notification history"
            palette.text: drawer.colors.buttonText
            onClicked: drawer.backend.clearNotices()
        }
    }
    ListView {
        id: history
        objectName: "notificationHistory"
        Layout.fillWidth: true
        Layout.fillHeight: true
        clip: true
        spacing: 10
        boundsBehavior: Flickable.StopAtBounds
        model: drawer.backend.notices
        ScrollBar.vertical: ScrollBar {}
        Label {
            anchors.centerIn: parent
            visible: history.count === 0
            width: Math.max(1, history.width - 24)
            wrapMode: Text.Wrap
            horizontalAlignment: Text.AlignHCenter
            text: drawer.backend.state.notificationServerPresent === false
                ? "No notification service is running. In Studio, select System tray → Layout and enable “Handle alerts if Plasma is unavailable”, or add Plasma’s Notifications widget."
                : drawer.backend.state.notificationsAvailable ? "No notifications" : "Notification feed unavailable"
            color: "#b7c2d0"
        }
        delegate: Rectangle {
            id: card
            required property var modelData
            readonly property string noticeKey: modelData.id + ":" + modelData.received.getTime()
            readonly property bool expanded: !!drawer.expanded[noticeKey]
            width: history.width - 8
            height: details.implicitHeight + 20
            radius: 10
            color: drawer.colors.secondary
            property string editError: ""
            function edit() {
                editError = drawer.backend.editCapture(modelData.id);
                if (!editError)
                    drawer.editingCapture();
            }
            MouseArea {
                anchors.fill: parent
                enabled: !!card.modelData.capture
                hoverEnabled: true
                onClicked: card.edit()
            }
            ColumnLayout {
                id: details
                x: 14
                y: 10
                width: parent.width - 28
                spacing: 5
                RowLayout {
                    Layout.fillWidth: true
                    Label {
                        Layout.fillWidth: true
                        text: (card.modelData.critical ? "⚠  " : "") + (card.modelData.app || "Notification")
                        textFormat: Text.PlainText
                        color: Qt.alpha(drawer.colors.cardText, .8)
                        elide: Text.ElideRight
                        font.pixelSize: 13
                    }
                    Label {
                        text: Qt.formatDateTime(card.modelData.received, "MMM d · HH:mm")
                        color: Qt.alpha(drawer.colors.cardText, .76)
                        font.pixelSize: 12
                    }
                    StudioButton {
                        objectName: "dismissNotice"
                        text: "×"
                        Accessible.name: "Dismiss notification"
                        subtle: true
                        Layout.preferredWidth: 28
                        Layout.preferredHeight: 28
                        horizontalPadding: 0
                        font.pixelSize: 18
                        palette.text: drawer.colors.cardText
                        onClicked: drawer.backend.dismissNotice(card.modelData.id)
                    }
                }
                Label {
                    id: summaryLabel
                    Layout.fillWidth: true
                    Layout.minimumWidth: 0
                    maximumLineCount: card.expanded ? 2147483647 : 2
                    elide: Text.ElideRight
                    text: card.modelData.summary
                    visible: !!text && text !== card.modelData.app
                    textFormat: Text.PlainText
                    font.weight: Font.DemiBold
                    color: drawer.colors.cardText
                    wrapMode: Text.Wrap
                }
                Label {
                    id: bodyLabel
                    Layout.fillWidth: true
                    Layout.minimumWidth: 0
                    maximumLineCount: card.expanded ? 2147483647 : 3
                    elide: Text.ElideRight
                    text: card.modelData.body || ""
                    visible: !!text && text !== card.modelData.summary
                    textFormat: Text.PlainText
                    color: drawer.colors.cardText
                    wrapMode: Text.Wrap
                }
                RowLayout {
                    visible: !!card.modelData.capture
                    Layout.fillWidth: true
                    Image {
                        Layout.preferredWidth: 80
                        Layout.preferredHeight: 52
                        sourceSize: Qt.size(160, 104)
                        source: visible && Window.window?.visible && card.modelData.capture ? card.modelData.capture : ""
                        fillMode: Image.PreserveAspectFit
                        asynchronous: true
                        cache: false
                    }
                    Item { Layout.fillWidth: true }
                    StudioButton {
                        objectName: "editCapture"
                        text: "Edit in Spectacle"
                        palette.button: drawer.colors.tertiary
                        palette.text: drawer.colors.buttonText
                        palette.highlight: drawer.colors.primary
                        onClicked: card.edit()
                    }
                }
                Label {
                    Layout.fillWidth: true
                    visible: !!text
                    text: card.editError
                    color: drawer.colors.cardText
                    wrapMode: Text.Wrap
                }
                NotificationActions {
                    notice: card.modelData
                    backend: drawer.backend
                    colors: drawer.colors
                }
                StudioButton {
                    objectName: "toggleNotice"
                    visible: card.expanded || (summaryLabel.visible && summaryLabel.truncated) ||
                             (bodyLabel.visible && bodyLabel.truncated)
                    text: card.expanded ? "Show less" : "Read more"
                    Accessible.name: text + " · " + card.modelData.summary
                    subtle: true
                    horizontalPadding: 0
                    font.underline: true
                    palette.text: drawer.colors.cardText
                    palette.highlight: drawer.colors.primary
                    onClicked: {
                        const expanded = Object.assign({}, drawer.expanded);
                        if (card.expanded)
                            delete expanded[card.noticeKey];
                        else
                            expanded[card.noticeKey] = true;
                        drawer.expanded = expanded;
                    }
                }
            }
        }
    }
}
