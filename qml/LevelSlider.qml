// SPDX-License-Identifier: MIT
import QtQuick
import QtQuick.Controls

Slider {
    id: slider
    implicitHeight: 32
    horizontalPadding: 7
    background: Rectangle {
        x: slider.leftPadding
        y: (slider.height - height) / 2
        width: slider.availableWidth
        height: 4
        radius: 2
        color: "#59616c"
        Rectangle {
            x: slider.mirrored ? parent.width - width : 0
            width: slider.position * parent.width
            height: parent.height
            radius: 2
            color: slider.palette.highlight
        }
    }
    handle: Rectangle {
        width: 14
        height: width
        radius: width / 2
        x: slider.leftPadding + slider.visualPosition * (slider.availableWidth - width)
        y: (slider.height - height) / 2
        color: slider.hovered || slider.pressed ? "white" : slider.palette.highlight
        border.width: slider.visualFocus ? 2 : 0
        border.color: "white"
    }
}
