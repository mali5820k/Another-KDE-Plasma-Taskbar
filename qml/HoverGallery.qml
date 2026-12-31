// SPDX-License-Identifier: MIT
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "Presentation.js" as Presentation

ColumnLayout {
    id: gallery
    required property var studio
    required property var provider
    required property bool running
    // The gallery uses the same task renderer as the panel. Keep the persisted
    // key, visible label and accessible description together when adding styles.
    readonly property var effects: [
        {key: "tab", label: "Tab", hint: "Flat edge with rounded corners"},
        {key: "glow", label: "Glow", hint: "Glow behind the icon"},
        {key: "highlight", label: "Box", hint: "Rounded background"},
        {key: "brighten", label: "Light", hint: "Brighten the icon"},
        {key: "none", label: "Off", hint: "No hover effect"}
    ]
    readonly property string caption: running ? "Open apps" : "Closed pins"
    readonly property string choice: Presentation.taskHover(gallery.studio.options, running)
    Layout.fillWidth: true
    spacing: 5
    Label { text: gallery.caption }
    RowLayout {
        Layout.fillWidth: true
        spacing: 4
        Repeater {
            model: gallery.effects
            delegate: Button {
                id: swatch
                required property var modelData
                objectName: (gallery.running ? "openHover-" : "closedHover-") + modelData.key
                text: modelData.label
                Accessible.name: gallery.caption + " · " + modelData.hint
                ToolTip.visible: hovered || visualFocus
                ToolTip.delay: 500
                ToolTip.text: modelData.hint
                Accessible.role: Accessible.RadioButton
                Accessible.checked: checked
                checked: gallery.choice === modelData.key
                onClicked: {
                    if (gallery.studio.changeOptions(gallery.running ? {openHover: modelData.key} : {closedHover: modelData.key})) {
                        gallery.studio.hoverExample = gallery.running;
                        gallery.studio.simulated = "hover";
                    }
                }
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                Layout.minimumWidth: 36
                implicitHeight: 66
                padding: 0
                background: Rectangle {
                    radius: 7
                    color: swatch.hovered ? "#353c43" : gallery.studio.floorColor
                    border.width: swatch.visualFocus ? 2 : 1
                    border.color: swatch.checked || swatch.visualFocus ? gallery.studio.green : gallery.studio.line
                }
                contentItem: Column {
                    topPadding: 5
                    spacing: 3
                    TaskFace {
                        itemSpacing: 3
                        anchors.horizontalCenter: parent.horizontalCenter
                        enabled: false
                        previewHover: true
                        options: ({openHover: swatch.modelData.key, closedHover: swatch.modelData.key,
                            itemRadius: gallery.studio.options.itemRadius, hoverOpacity: Presentation.taskHoverIntensity(gallery.studio.options)})
                        modelData: ({title: "Files", iconName: "system-file-manager", running: gallery.running, newInstance: true})
                        index: 0
                        vertical: gallery.studio.vertical
                        edge: gallery.studio.panel?.edge || "bottom"
                        cursor: -1
                        crossSpace: 34
                        extent: 34
                        accent: gallery.studio.panelAccent
                        templateNode: ({reducedMotion: true})
                        provider: gallery.provider
                        revision: 0
                    }
                    Label {
                        anchors.horizontalCenter: parent.horizontalCenter
                        text: swatch.text
                        font.pixelSize: 12
                        color: swatch.checked ? gallery.studio.green : gallery.studio.muted
                    }
                }
            }
        }
    }
}
