// SPDX-License-Identifier: MIT
import QtQuick

// Paint behind the occupied part of a region without changing the layer surface.
Rectangle {
    id: surface
    required property var panelStyle
    required property var region
    required property bool vertical
    required property real start
    required property real available
    required property Item strip
    required property bool desktop
    property real scrollOffset: 0
    // Measure the placed delegates. Edge spacers and invisible dividers still
    // participate in layout, but only the space between painted items gets a fill.
    readonly property var bounds: {
        if (!panelStyle.distributed || !strip)
            return null;
        const origin = (vertical ? strip.y : strip.x) - scrollOffset;
        let low = available, high = 0;
        for (const item of strip.children) {
            const element = item.modelData;
            if (!element || !item.visible || element.type === "spacer" ||
                    (element.type === "separator" && element.options?.hidden))
                continue;
            // Distributed backgrounds and input follow only the visible tray.
            const tray = item.paintedTray;
            const painted = tray || item;
            const length = vertical ? painted.height : painted.width;
            if (length <= 0)
                continue;
            const offset = tray ? (vertical ? tray.y : tray.x) : 0;
            const pos = origin + ((vertical ? item.y : item.x) + offset) * strip.scale;
            low = Math.min(low, pos);
            high = Math.max(high, pos + length * strip.scale);
        }
        return high > low ? {first: Math.max(0, low), last: Math.min(available, high)} : null;
    }
    readonly property bool includesDesktop: desktop && region.end === 10000
    readonly property real first: Math.max(0, Math.round(start + (bounds?.first ?? available)) - 4)
    readonly property real last: includesDesktop ? (vertical ? parent.height : parent.width) :
                                 Math.round(start + (bounds?.last ?? available)) + 4
    visible: !!panelStyle.distributed && (!!bounds || includesDesktop)
    x: vertical ? 0 : first
    y: vertical ? first : 0
    width: vertical ? parent.width : last - first
    height: vertical ? last - first : parent.height
    color: panelStyle.background
    PanelGlass { id: glass; base: surface.color; verticalPanel: surface.vertical }
    gradient: panelStyle.glass ? glass : null
    radius: panelStyle.radius >= 0 ? panelStyle.radius : Math.min(12, Math.min(width, height) / 3)
    border.width: panelStyle.borderWidth
    border.color: panelStyle.borderColor
    PanelArtwork { inputRoot: parent.parent; style: parent.panelStyle }
    Rectangle {
        anchors.fill: parent
        anchors.margins: parent.border.width
        radius: Math.max(0, parent.radius - parent.border.width)
        color: surface.region.background
    }
}
