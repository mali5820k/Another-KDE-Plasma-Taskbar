// SPDX-License-Identifier: MIT
import QtQuick
import QtQuick.Controls

ComboBox {
    id: combo
    property int textElide: Text.ElideRight
    property string backgroundImage: ""
    implicitHeight: 33
    leftPadding: 11
    rightPadding: 28
    hoverEnabled: true
    contentItem: Text {
        text: combo.displayText
        textFormat: Text.PlainText
        font: combo.font
        color: combo.palette.text
        elide: combo.textElide
        verticalAlignment: Text.AlignVCenter
    }
    indicator: Item {
        x: combo.width - 22
        y: (combo.height - 10) / 2
        implicitWidth: 10
        implicitHeight: 10
        rotation: combo.popup.visible ? 180 : 0
        Rectangle {
            x: 0
            y: 4
            width: 6
            height: 1.5
            radius: 1
            rotation: 42
            color: "#bbc5ce"
        }
        Rectangle {
            x: 4
            y: 4
            width: 6
            height: 1.5
            radius: 1
            rotation: -42
            color: "#bbc5ce"
        }
    }
    background: Rectangle {
        BackgroundPicture { picture: combo.backgroundImage }
        radius: 8
        color: combo.hovered ? "#323840" : combo.palette.button
        border.color: combo.visualFocus || combo.popup.visible ? combo.palette.highlight : "#3b424a"
    }
}
