// SPDX-License-Identifier: MIT
pragma ComponentBehavior: Bound
import QtQuick

// Only paint inside the existing surface. Passive handlers leave task clicks
// and reorder gestures with their original controls.
Loader {
    id: art
    SystemPalette { id: systemPalette }
    required property var style
    property Item inputRoot: parent
    readonly property var layers: style?.artwork ?? ({})
    anchors.fill: parent
    active: visible && !!style?.artwork
    sourceComponent: Item {
        id: surface
        clip: true
        // Observe the common parent so child hover hints keep receiving events.
        HoverHandler { id: pointer; parent: art.inputRoot; blocking: false }
        readonly property point localPoint: Qt.point(pointer.point.position.x - observer.x, pointer.point.position.y - observer.y)
        readonly property bool over: pointer.hovered && contains(localPoint)
        // Observe input above the controls while keeping the artwork behind them.
        Item {
            id: observer
            parent: art.inputRoot
            z: 100
            x: art.inputRoot === art.parent ? 0 : art.parent.x
            y: art.inputRoot === art.parent ? 0 : art.parent.y
            width: art.width
            height: art.height
            PointHandler { id: press; acceptedButtons: Qt.LeftButton }
        }
        BackgroundPicture {
            picture: (press.active && art.layers.pressed) || (surface.over && art.layers.hover) || art.layers.image || ""
            fit: art.layers.fit || "cover"
            paused: !!art.layers.paused
        }
        Loader {
            active: !!art.layers.follow && surface.over
            width: Math.min(240, Math.min(parent.width, parent.height) * 4)
            height: width
            x: surface.localPoint.x - width / 2
            y: surface.localPoint.y - height / 2
            sourceComponent: Item {
                Repeater {
                    model: 16
                    Rectangle {
                        required property int index
                        anchors.centerIn: parent
                        width: parent.width * (1 - index / 16)
                        height: width
                        radius: width / 2
                        color: Qt.alpha(art.style.accent || systemPalette.highlight, press.active ? .055 : .025)
                    }
                }
            }
        }
        readonly property int slice: Math.min(Math.floor(Math.min(width, height) / 2), art.layers.slice ?? 0)
        BorderImage {
            anchors.fill: parent
            source: parent.slice && /\.png$/i.test(art.layers.frame || "") ? art.layers.frame : ""
            border { left: parent.slice; top: parent.slice; right: parent.slice; bottom: parent.slice }
        }
        BackgroundPicture {
            picture: parent.slice && /\.png$/i.test(art.layers.frame || "") ? "" : art.layers.frame || ""
            fit: "stretch"
            paused: !!art.layers.paused
        }
    }
}
