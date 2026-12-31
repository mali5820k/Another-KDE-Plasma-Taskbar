// SPDX-License-Identifier: MIT
import QtQuick
import "Presentation.js" as Presentation

Rectangle {
    required property var tray
    anchors.centerIn: parent
    width: tray.vertical ? tray.highlightSpan : parent.width
    height: tray.vertical ? parent.height : tray.highlightSpan
    radius: Presentation.statusRadius(tray.options)
}
