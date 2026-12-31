// SPDX-License-Identifier: MIT
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls

ItemDelegate {
    id: actionRow
    width: parent.width
    height: 36
    hoverEnabled: true
    font.pixelSize: 14
    leftPadding: 14
    rightPadding: 12
    required property var rowColors
    readonly property bool emphasized: hovered || visualFocus || highlighted
    palette.highlightedText: rowColors.buttonText
    palette.buttonText: emphasized ? rowColors.buttonText : rowColors.text
    opacity: enabled ? 1 : .45
    background: Rectangle {
        radius: 8
        color: actionRow.emphasized ? actionRow.rowColors.tertiary : "transparent"
    }
}
