// SPDX-License-Identifier: MIT
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: root
    property var node: ({})
    property var dataSource
    property int revision: 0
    property color accent: appearance.accent
    SystemPalette {
        id: systemPalette
    }
    width: implicitWidth
    height: implicitHeight
    property bool preview: false
    readonly property string kind: node.type || "text"
    readonly property var snapshot: {
        const tick = revision;
        return dataSource && node.provider ? dataSource.widgetInfo(node.provider) : ({});
    }
    visible: !node.hideUnavailable || !node.provider || snapshot[node.field || "text"] !== undefined
    opacity: (node.opacityPercent ?? 100) / 100
    readonly property string rawValue: String(node.provider && (kind !== "button" || node.field) ? (snapshot[node.field || "text"] ?? "—") : (node.text || ""))
    readonly property string value: {
        const tick = revision;
        if (node.provider === "clock" && node.format)
            return Qt.formatDateTime(new Date(), node.format);
        return node.format ? node.format.split("{value}").join(rawValue) : rawValue;
    }
    implicitWidth: Math.max(1, Number(node.width || 0), content.implicitWidth + padding * 2)
    implicitHeight: Math.max(1, Number(node.height || 0), content.implicitHeight + padding * 2)
    property int padding: Math.max(0, Math.min(32, Number(node.padding || 0)))
    Rectangle {
        anchors.fill: parent
        border.width: root.node.borderWidth || 0
        border.color: root.node.borderColor || root.accent
        radius: Math.max(0, Math.min(32, Number(root.node.radius || 0)))
        color: press.pressed && root.node.pressedFill ? root.node.pressedFill : hover.hovered && root.node.hoverFill ? root.node.hoverFill : root.node.fill === "accent" ? root.accent : root.node.fill || "transparent"
        Behavior on color {
            ColorAnimation {
                duration: Math.max(0, Math.min(2000, Number(root.node.duration ?? 140)))
            }
        }
    }
    HoverHandler {
        id: hover
    }
    TapHandler {
        id: press
        enabled: root.kind === "button"
        onTapped: {
            if (!root.preview && root.dataSource && root.node.action === "launch")
                root.dataSource.launchApplication(root.node.target || "");
            else if (!root.preview && root.dataSource && root.node.action === "provider")
                root.dataSource.invokeProvider(root.node.provider || "", root.node.target || "", root.node.argument || "");
        }
    }
    ToolTip.visible: hover.hovered && !!node.hint
    ToolTip.text: node.hint || ""
    Loader {
        id: content
        anchors.centerIn: parent
        sourceComponent: root.kind === "row" || root.kind === "column" || root.kind === "grid" ? group : root.kind === "popup" ? popupPart : root.kind === "icon" ? iconPart : root.kind === "image" ? imagePart : root.kind === "progress" ? progressPart : root.kind === "separator" || root.kind === "spacer" ? spacePart : textPart
    }
    Component {
        id: group
        GridLayout {
            columns: root.kind === "column" ? 1 : root.kind === "row" ? Math.max(1, (root.node.children || []).length) : Math.max(1, Math.min(12, Number(root.node.columns || 2)))
            rowSpacing: Number(root.node.spacing ?? 4)
            columnSpacing: rowSpacing
            Repeater {
                model: root.node.children || []
                delegate: Loader {
                    required property var modelData
                    source: "WidgetNode.qml"
                    onLoaded: {
                        item.node = Qt.binding(() => modelData);
                        item.dataSource = Qt.binding(() => root.dataSource);
                        item.revision = Qt.binding(() => root.revision);
                        item.preview = Qt.binding(() => root.preview);
                        item.accent = Qt.binding(() => root.accent);
                    }
                    visible: !item || !modelData.hideUnavailable || !modelData.provider || item.snapshot[modelData.field || "text"] !== undefined
                    Layout.alignment: Qt.AlignCenter
                    Layout.preferredWidth: item ? item.implicitWidth : 0
                    Layout.preferredHeight: item ? item.implicitHeight : 0
                }
            }
        }
    }
    Component {
        id: textPart
        Label {
            text: root.value
            color: root.node.color || "#f3f5f7"
            font.family: root.node.fontFamily || Qt.application.font.family
            font.bold: !!root.node.bold
            font.pixelSize: Math.max(8, Math.min(96, Number(root.node.fontSize || 14)))
            textFormat: Text.PlainText
        }
    }
    Component {
        id: iconPart
        ToolButton {
            enabled: false
            icon.name: root.node.icon || root.snapshot.iconName || "applications-system"
            icon.width: Number(root.node.size || 22)
            icon.height: icon.width
        }
    }
    Component {
        id: imagePart
        AnimatedImage {
            sourceSize: Qt.size(width, height)
            source: /^file:\/\//.test(root.node.source || "") ? root.node.source : ""
            width: Number(root.node.size || 24)
            height: width
            fillMode: Image.PreserveAspectFit
            playing: root.node.animate === true
        }
    }
    Component {
        id: progressPart
        ProgressBar {
            from: 0
            to: 100
            value: Math.max(0, Math.min(100, Number(root.snapshot[root.node.field || "percent"] || 0)))
            implicitWidth: Number(root.node.width || 90)
        }
    }
    Component {
        id: spacePart
        Rectangle {
            implicitWidth: Number(root.node.width || (root.kind === "separator" ? 1 : 12))
            implicitHeight: Number(root.node.height || 20)
            color: root.kind === "separator" ? root.node.color || "#808080" : "transparent"
        }
    }
    Component {
        id: popupPart
        Button {
            text: root.node.text || "Open"
            onClicked: pop.open()
            Popup {
                id: pop
                popupType: Popup.Window
                y: -height - 4
                padding: 10
                contentItem: Loader {
                    source: "WidgetNode.qml"
                    onLoaded: {
                        item.node = Qt.binding(() => ({
                                    "type": "column",
                                    "children": root.node.children || []
                                }));
                        item.dataSource = Qt.binding(() => root.dataSource);
                        item.revision = Qt.binding(() => root.revision);
                        item.preview = root.preview;
                    }
                }
            }
        }
    }
}
