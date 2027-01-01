// SPDX-License-Identifier: MIT
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Window

Window {
    id: surface
    required property var backend
    required property var controller
    required property var colors
    readonly property var alerts: backend.banners || []
    transientParent: null
    objectName: "akpt-banner"
    flags: Qt.Tool | Qt.FramelessWindowHint | Qt.WindowDoesNotAcceptFocus
    color: "transparent"

    function refresh() {
        if (!alerts.length) {
            hide();
            return;
        }
        controller.showFlyout(surface, Qt.point(0, 0), 364, Math.ceil(cards.implicitHeight));
    }
    onAlertsChanged: Qt.callLater(refresh)
    Column {
        id: cards
        width: parent.width
        spacing: 6
        onImplicitHeightChanged: Qt.callLater(surface.refresh)
        Repeater {
            model: surface.alerts
            delegate: Rectangle {
                id: card
                required property var modelData
                width: cards.width
                implicitHeight: contents.implicitHeight + 22
                radius: 10
                color: surface.colors.background
                border.color: modelData.critical ? "#ff906c" : surface.colors.border
                Rectangle {
                    id: track
                    readonly property int remaining: card.modelData.remainingMs ?? 0
                    visible: remaining > 0
                    anchors { left: parent.left; right: parent.right; bottom: parent.bottom
                              leftMargin: 12; rightMargin: 12; bottomMargin: 5 }
                    height: 2
                    radius: 1
                    color: Qt.alpha(surface.colors.text, 0.12)
                    Rectangle {
                        property real fraction: 0
                        width: track.width * fraction
                        height: track.height
                        radius: track.radius
                        color: card.modelData.critical ? card.border.color : surface.colors.primary
                        NumberAnimation on fraction {
                            running: track.visible
                            from: Math.min(1, track.remaining / (card.modelData.durationMs || 1))
                            to: 0
                            duration: track.remaining
                        }
                    }
                }
                ColumnLayout {
                    id: contents
                    anchors { left: parent.left; right: parent.right; top: parent.top; margins: 11 }
                    spacing: 4
                    RowLayout {
                        Layout.fillWidth: true
                        Label {
                            Layout.fillWidth: true
                            text: card.modelData.app || "Notification"
                            textFormat: Text.PlainText
                            elide: Text.ElideRight
                            color: surface.colors.muted
                        }
                        StudioButton {
                            text: "×"
                            subtle: true
                            Accessible.name: "Dismiss notification"
                            palette.text: surface.colors.text
                            onClicked: surface.backend.dismissNotice(card.modelData.id)
                        }
                    }
                    Label {
                        Layout.fillWidth: true
                        visible: !!text
                        text: card.modelData.summary
                        textFormat: Text.PlainText
                        font.bold: true
                        maximumLineCount: 2
                        wrapMode: Text.Wrap
                        elide: Text.ElideRight
                        color: surface.colors.text
                    }
                    Label {
                        Layout.fillWidth: true
                        visible: !!text
                        text: card.modelData.body
                        textFormat: Text.PlainText
                        maximumLineCount: 3
                        wrapMode: Text.Wrap
                        elide: Text.ElideRight
                        color: surface.colors.text
                    }
                    NotificationActions {
                        notice: card.modelData
                        backend: surface.backend
                        colors: surface.colors
                    }
                }
            }
        }
    }
}
