// SPDX-License-Identifier: MIT
pragma ComponentBehavior: Bound
import QtQuick

InspectorField {
    id: pad
    property int px: 5000
    property int py: 0
    signal chosen(int px, int py)
    caption: "Snap to"
    Grid {
        columns: 3
        spacing: 3
        Repeater {
            model: ["↖", "↑", "↗", "←", "●", "→", "↙", "↓", "↘"]
            StudioButton {
                required property int index
                required property string modelData
                readonly property int px: index % 3 * 5000
                readonly property int py: Math.floor(index / 3) * 5000
                objectName: "anchor:" + index
                width: 36
                height: 29
                horizontalPadding: 0
                text: modelData
                hint: ["Top left","Top center","Top right","Middle left","Center","Middle right","Bottom left","Bottom center","Bottom right"][index]
                Accessible.name: hint
                primary: pad.px === px && pad.py === py
                onClicked: pad.chosen(px, py)
            }
        }
    }
}
