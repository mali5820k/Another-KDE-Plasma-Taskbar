// SPDX-License-Identifier: MIT
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts

Flow {
    id: row
    required property var notice
    required property var backend
    required property var colors
    Layout.fillWidth: true
    spacing: 5
    visible: !!notice.actions?.length
    Repeater {
        model: row.notice.actions || []
        StudioButton {
            required property var modelData
            width: Math.min(implicitWidth, row.width)
            text: modelData.label
            hint: text
            palette.button: row.colors.tertiary
            palette.text: row.colors.buttonText
            onClicked: row.backend.invokeNotice(row.notice.id, modelData.key)
        }
    }
}
