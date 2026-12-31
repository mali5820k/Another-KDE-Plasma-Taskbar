// SPDX-License-Identifier: MIT
import QtQuick
import "Presentation.js" as Presentation

Item {
    id: avatar
    objectName: "floatingAvatar"
    required property string initials
    required property var settings
    required property Item body
    required property color accent
    required property bool editing
    required property bool selected
    signal placed(int px, int py)
    signal inspect
    readonly property int diameter: settings.pictureSize ?? 96
    readonly property int ring: Math.min(diameter / 4, settings.ringWidth ?? 3)
    width: diameter
    height: diameter
    x: body.x + body.width * (handle.moving ? handle.pending.x : settings.pictureX ?? 5000) / 10000 - width / 2
    y: body.y + body.height * (handle.moving ? handle.pending.y : settings.pictureY ?? 0) / 10000 - height / 2
    z: settings.pictureZ ?? 1
    Rectangle {
        anchors.fill: parent
        radius: width / 2
        color: avatar.settings.picture ? "transparent" : "#354963"
        border.width: avatar.ring
        border.color: avatar.settings.ringColor || avatar.accent
        Image {
            objectName: "avatarPhoto"
            anchors.fill: parent
            anchors.margins: avatar.ring
            source: avatar.visible && avatar.settings.picture ? Presentation.avatarSource(avatar.settings.picture) : ""
            asynchronous: true
        }
        Text {
            anchors.fill: parent
            visible: !avatar.settings.picture
            text: avatar.initials
            textFormat: Text.PlainText
            color: "white"
            font.pixelSize: Math.round(parent.width * .4)
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
        }
    }
    Rectangle {
        visible: avatar.editing && (avatar.selected || handle.moving)
        anchors.fill: parent
        anchors.margins: -3
        color: "transparent"
        radius: width / 2
        border.color: avatar.accent
    }
    LayerHandle {
        id: handle
        parent: avatar.parent
        anchors.fill: avatar
        z: 101
        visible: avatar.visible
        reference: avatar.body
        round: true
        enabled: avatar.editing && (avatar.selected || avatar.z >= 0)
        locked: !!avatar.settings.pictureLocked
        snapping: avatar.settings.snap !== false
        onPlaced: (px, py) => avatar.placed(px, py)
        onClicked: avatar.inspect()
    }
}
