// SPDX-License-Identifier: MIT
import QtQuick
import "Presentation.js" as Presentation
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    id: bar
    readonly property alias profileImage: imageSlot
    readonly property alias profileName: user
    required property string title
    property var settings: ({})
    property string backgroundImage: ""
    property color ink: "#eff2f7"
    property int titleSize: 18
    property string defaultAlign: "left"
    readonly property int inset: settings.padding ?? 0
    readonly property bool above: settings.position === "above"
    readonly property bool side: settings.position === "left" || settings.position === "right"
    readonly property string align: settings.align || defaultAlign
    Layout.fillWidth: true
    Layout.minimumWidth: 0
    readonly property bool showTitle: settings.showTitle !== false
    readonly property bool inlinePicture: settings.pictureSide !== "free" && (!!settings.picture || !!settings.initials)
    readonly property bool hasContent: showTitle || inlinePicture || !!settings.user
    visible: hasContent
    implicitHeight: hasContent ? Math.max(content.implicitHeight + inset * 2, settings.height || 0) : 0
    Layout.minimumHeight: implicitHeight
    color: settings.fill || "transparent"
    radius: settings.radius ?? 8
    clip: true
    BackgroundPicture { picture: bar.backgroundImage }
    GridLayout {
        id: content
        anchors.verticalCenter: parent.verticalCenter
        x: bar.inset + (bar.align === "center" ? (limit - width) / 2 : bar.align === "right" ? limit - width : 0)
        readonly property real limit: Math.max(0, bar.width - 2 * bar.inset)
        width: Math.min(limit, implicitWidth)
        columns: bar.side ? 3 : 2
        columnSpacing: 10
        rowSpacing: 2
        Item {
            id: imageSlot
            visible: bar.inlinePicture
            Layout.column: bar.settings.pictureSide === "right" ? (bar.side ? 2 : 1) : 0
            Layout.row: 0
            Layout.rowSpan: !bar.showTitle || bar.side || !user.visible ? 1 : 2
            Layout.preferredHeight: bar.settings.pictureSize ?? 36
            Layout.preferredWidth: Layout.preferredHeight
            Rectangle {
                anchors.fill: parent
                visible: photo.status !== Image.Ready && !!bar.settings.initials
                radius: width / 2
                color: "#385875"
                Label {
                    objectName: "profileInitials"
                    anchors.centerIn: parent
                    text: bar.settings.monogram || "?"
                    textFormat: Text.PlainText
                    font.pixelSize: Math.round(parent.width * .39)
                    color: "#ffffff"
                }
            }
            Image {
                id: photo
                anchors.fill: parent
                source: parent.visible && bar.settings.picture ?
                    Presentation.avatarSource(bar.settings.picture) : ""
                asynchronous: true
            }
        }
        Label {
            Layout.column: (bar.settings.pictureSide === "right" ? 0 : 1) + (bar.settings.position === "left" ? 1 : 0)
            Layout.row: bar.above ? 1 : 0
            Layout.fillWidth: true
            Layout.minimumWidth: 0
            horizontalAlignment: bar.align === "center" ? Text.AlignHCenter : bar.align === "right" ? Text.AlignRight : Text.AlignLeft
            textFormat: Text.PlainText
            objectName: "headerTitle"
            visible: bar.showTitle
            text: bar.settings.title || bar.title
            font.family: bar.settings.family || Application.font.family
            font.pixelSize: bar.settings.size ?? bar.titleSize
            font.bold: bar.settings.bold !== false
            font.italic: !!bar.settings.italic
            color: bar.settings.color || bar.ink
            elide: Text.ElideRight
        }
        Label {
            id: user
            Layout.column: (bar.settings.pictureSide === "right" ? 0 : 1) + (bar.showTitle && bar.settings.position === "right" ? 1 : 0)
            Layout.row: !bar.showTitle || bar.side || bar.above ? 0 : 1
            Layout.fillWidth: true
            Layout.minimumWidth: 0
            horizontalAlignment: bar.align === "center" ? Text.AlignHCenter : bar.align === "right" ? Text.AlignRight : Text.AlignLeft
            visible: !!text
            text: bar.settings.user || ""
            textFormat: Text.PlainText
            font.family: bar.settings.family || Application.font.family
            font.pixelSize: bar.settings.userSize ?? 14
            color: bar.settings.userColor || bar.settings.color || bar.ink
            opacity: .85
            elide: Text.ElideRight
        }
    }
}
