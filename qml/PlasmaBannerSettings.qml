// SPDX-License-Identifier: MIT
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ColumnLayout {
    id: banners
    required property var settings
    required property var trayPosition
    readonly property var labels: ["Near Plasma widget", "Top left", "Top center", "Top right",
                                   "Bottom left", "Bottom center", "Bottom right"]
    property string selection: ""
    readonly property int current: settings.positions.indexOf(settings.position)
    Layout.fillWidth: true
    spacing: 8
    InspectorControls.Section {
        id: section
        objectName: "incomingBanners"
        caption: "Incoming alerts · Plasma"
        open: false
    }
    ColumnLayout {
        visible: section.open
        Layout.fillWidth: true
        spacing: 8
        onVisibleChanged: if (visible) {
            banners.selection = "";
            banners.settings.refresh();
        }
        InspectorControls.Note {
            text: "Choose where banners appear across the desktop. Plasma controls the animation."
        }
        Label {
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            text: banners.settings.busy ? "Checking Plasma…" : banners.current >= 0 ? "Current position · " + banners.labels[banners.current] : "Position unavailable"
        }
        StudioButton {
            objectName: "matchTrayPosition"
            Layout.fillWidth: true
            text: "Match tray position"
            hint: "Select the closest Plasma position to the bell in the preview"
            enabled: !banners.settings.busy && banners.current >= 0
            onClicked: banners.selection = banners.trayPosition()
        }
        GridLayout {
            Layout.fillWidth: true
            columns: 3
            enabled: !banners.settings.busy && banners.current >= 0
            Repeater {
                model: 6
                StudioButton {
                    required property int index
                    readonly property string anchorName: banners.settings.positions[index + 1]
                    objectName: "banner" + anchorName
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    horizontalPadding: 2
                    font.pixelSize: 12
                    text: banners.labels[index + 1]
                    hint: text
                    checked: (banners.selection || banners.settings.position) === anchorName
                    onClicked: banners.selection = anchorName
                }
            }
        }
        StudioButton {
            Layout.fillWidth: true
            text: banners.labels[0]
            enabled: !banners.settings.busy && banners.current >= 0
            checked: (banners.selection || banners.settings.position) === "CloseToWidget"
            onClicked: banners.selection = "CloseToWidget"
        }
        InspectorControls.Note {
            visible: !!banners.settings.error
            text: banners.settings.error
        }
        StudioButton {
            objectName: "applyPlasmaBanners"
            Layout.fillWidth: true
            primary: enabled
            text: "Apply to Plasma"
            enabled: !banners.settings.busy && !!banners.selection && banners.selection !== banners.settings.position
            onClicked: banners.settings.apply(banners.selection)
        }
    }
}
