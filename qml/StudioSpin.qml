// SPDX-License-Identifier: MIT
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls

SpinBox {
    id: box
    implicitHeight: 32
    leftPadding: 30
    rightPadding: 30
    topPadding: 2
    bottomPadding: 2
    hoverEnabled: true
    component Step: Rectangle {
        required property bool plus
        implicitWidth: 28
        implicitHeight: 28
        x: plus ? box.width - width - 2 : 2
        y: 2
        radius: 6
        color: (plus ? box.up.pressed : box.down.pressed) ? "#505860" : (plus ? box.up.hovered : box.down.hovered) ? "#363d44" : "transparent"
        Rectangle {
            anchors.centerIn: parent
            width: 10
            height: 1.5
            radius: 1
            color: "#c1cad1"
        }
        Rectangle {
            anchors.centerIn: parent
            width: 1.5
            height: 10
            radius: 1
            color: "#c1cad1"
            visible: parent.plus
        }
    }
    up.indicator: Step {
        plus: true
    }
    down.indicator: Step {
        plus: false
    }
    background: Rectangle {
        radius: 8
        color: box.palette.base
        border.color: box.activeFocus ? box.palette.highlight : "#383e46"
    }
}
