// SPDX-License-Identifier: MIT
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Window

MenuSurface {
    id: fly
    property var colors: fly.panel.colors
    palette.window: colors.background
    palette.base: colors.secondary
    palette.button: colors.tertiary
    palette.highlight: colors.primary
    palette.text: colors.text
    palette.windowText: colors.text
    palette.buttonText: colors.buttonText
    flags: Qt.Tool | Qt.FramelessWindowHint
    transientParent: null
    color: "transparent"
    Rectangle {
        anchors.fill: parent
        z: -1
        radius: 12
        color: fly.colors.background
        border.color: fly.colors.border
    }
    visible: false

    function openAt(point, w, h) {
        fly.panel.displayFlyout(fly, point, w, h);
    }
}
