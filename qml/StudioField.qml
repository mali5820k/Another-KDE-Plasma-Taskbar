// SPDX-License-Identifier: MIT
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls

TextField {
    id: field
    property string backgroundImage: ""
    implicitHeight: 34
    property bool searchField: false
    readonly property bool mirrored: Application.layoutDirection === Qt.RightToLeft
    leftPadding: searchField && !mirrored ? 34 : 11
    rightPadding: searchField && mirrored ? 34 : 11
    Loader {
        active: field.searchField
        x: field.mirrored ? field.width - width - 11 : 11
        anchors.verticalCenter: parent.verticalCenter
        sourceComponent: Item {
            width: 15
            height: 15
            Rectangle {
                width: 11
                height: 11
                radius: 6
                color: "transparent"
                border.width: 1.5
                border.color: field.placeholderTextColor
            }
            Rectangle {
                x: 9
                y: 8
                width: 7
                height: 2
                radius: 1
                rotation: 45
                transformOrigin: Item.Left
                color: field.placeholderTextColor
            }
        }
    }
    selectByMouse: true
    hoverEnabled: true
    color: palette.text
    background: Rectangle {
        BackgroundPicture { picture: field.backgroundImage }
        radius: 8
        color: field.palette.base
        border.color: field.activeFocus ? field.palette.highlight : field.hovered ? "#59616b" : "#383e46"
        Behavior on border.color {
            ColorAnimation {
                duration: 100
            }
        }
    }
}
