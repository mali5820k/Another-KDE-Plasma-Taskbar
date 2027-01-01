// SPDX-License-Identifier: MIT
pragma ComponentBehavior: Bound
import QtQuick

Loader {
    id: pictureLoader
    property string picture: ""
    property string fit: "cover"
    property int alignment: 4
    property bool paused: false
    readonly property int sizing: fit === "tile" ? Image.Tile : fit === "fit" ? Image.PreserveAspectFit : fit === "stretch" ? Image.Stretch : Image.PreserveAspectCrop
    anchors.fill: parent
    clip: true
    active: !!picture
    sourceComponent: /\.gif$/i.test(picture) ? animation : still
    Component {
        id: still
        Image {
            source: pictureLoader.picture
            asynchronous: true
            sourceSize: Qt.size(1280, 1280)
        }
    }
    Component {
        id: animation
        AnimatedImage {
            source: pictureLoader.picture
            cache: false
            playing: !pictureLoader.paused && pictureLoader.visible && !!pictureLoader.Window.window?.visible
        }
    }
    onLoaded: {
        const image = item as Image;
        image.fillMode = Qt.binding(() => pictureLoader.sizing);
        image.horizontalAlignment = Qt.binding(() => [Image.AlignLeft, Image.AlignHCenter, Image.AlignRight][pictureLoader.alignment % 3]);
        image.verticalAlignment = Qt.binding(() => [Image.AlignTop, Image.AlignVCenter, Image.AlignBottom][Math.floor(pictureLoader.alignment / 3)]);
    }
}
