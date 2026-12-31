// SPDX-License-Identifier: MIT
import QtQuick
import QtQuick.Controls

CheckBox {
    id: control
    implicitHeight: 28
    padding: 0
    spacing: 9
    hoverEnabled: true
    indicator: Rectangle {
        implicitWidth: 16
        implicitHeight: 16
        x: control.mirrored ? control.width - width : 0
        y: Math.round((control.height - height) / 2)
        radius: 5
        color: control.checkState !== Qt.Unchecked ? control.palette.highlight : control.hovered ? "#383f44" : control.palette.base
        border.width: control.checkState !== Qt.Unchecked ? 0 : 1
        border.color: control.hovered ? control.palette.highlight : "#737d85"
        scale: control.down ? .9 : 1
        Behavior on color {
            ColorAnimation {
                duration: 90
            }
        }
        Rectangle {
            anchors.fill: parent
            anchors.margins: -3
            radius: 7
            visible: control.visualFocus
            color: "transparent"
            border.color: control.palette.highlight
        }
        Rectangle {
            anchors.centerIn: parent
            visible: control.checkState === Qt.PartiallyChecked
            width: 10
            height: 2
            radius: 1
            color: control.palette.highlightedText
        }
        Item {
            anchors.centerIn: parent
            width: 10
            height: 10
            opacity: control.checked ? 1 : 0
            Behavior on opacity {
                NumberAnimation {
                    duration: 90
                }
            }
            Rectangle {
                x: 0
                y: 5
                width: 5
                height: 2
                color: control.palette.highlightedText
                radius: 1
                rotation: 45
            }
            Rectangle {
                x: 2.3
                y: 4.1
                width: 9
                height: 2
                color: control.palette.highlightedText
                radius: 1
                rotation: -49
            }
        }
    }
    contentItem: Text {
        leftPadding: control.mirrored ? 0 : 25
        rightPadding: control.mirrored ? 25 : 0
        font: control.font
        color: control.palette.text
        text: control.text
        textFormat: Text.PlainText
        elide: Text.ElideRight
        verticalAlignment: Text.AlignVCenter
    }
    opacity: enabled ? 1 : .48
}
