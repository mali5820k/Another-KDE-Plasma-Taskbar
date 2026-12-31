// SPDX-License-Identifier: MIT
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls

// Tint a second copy of the same artwork. Transparent pixels stay clear,
// including under the software renderer where shader effects aren't available.
Loader {
    id: light
    required property var artworkButton
    required property real amount
    property int duration: 100
    anchors.fill: parent
    enabled: false
    z: 1
    opacity: amount
    active: opacity > 0
    Behavior on opacity {
        enabled: light.duration > 0
        NumberAnimation { duration: light.duration }
    }
    sourceComponent: ToolButton {
        Accessible.ignored: true
        background: null
        padding: light.artworkButton.padding
        display: AbstractButton.IconOnly
        icon.name: light.artworkButton.icon.name
        icon.source: light.artworkButton.icon.source
        icon.width: light.artworkButton.icon.width
        icon.height: light.artworkButton.icon.height
        icon.color: "white"
    }
}
