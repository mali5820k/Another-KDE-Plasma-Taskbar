// SPDX-License-Identifier: MIT
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Window

// Move the artwork and controls together, keeping the layer surface and
// its final geometry stable during the reveal and any later resizing.
Window {
    required property var panel
    id: surface
    default property alias contents: sheet.data
    readonly property string originEdge: objectName === "akpt-notifications" ? "right" : surface.panel.panelModel.edge
    property real remaining: 0
    readonly property bool retreating: retreat.running
    // KWin can deliver the previous layer's focus-out after a rapid remap.
    // Only dismiss on focus loss if this presentation received focus first.
    property bool receivedFocus: false
    property bool keepOpen: false
    onActiveChanged: {
        if (active && visible)
            receivedFocus = true;
        else if (!active && receivedFocus && !keepOpen && visible)
            dismiss();
    }
    function reopen() {
        if (!retreating) return;
        retreat.stop();
        reveal.start();
    }
    function dismiss() {
        if (!visible || retreating)
            return;
        if (!panel.panelModel.style.slidePopups || panel.overflowMenu.movingId || remaining >= 1) {
            hide();
            return;
        }
        reveal.stop();
        // Release the click-away layer now. Only the departing artwork remains.
        retreat.duration = Math.max(1, Math.round(180 * (1 - remaining)));
        retreat.start();
        panel.panelController.releaseFlyoutInput(surface);
        panel.releaseFlyout(surface);
    }
    Item {
        enabled: !surface.retreating
        id: sheet
        objectName: "popupSheet"
        width: surface.width
        height: surface.height
        x: surface.remaining * width * (surface.originEdge === "left" ? -1 : surface.originEdge === "right" ? 1 : 0)
        y: surface.remaining * height * (surface.originEdge === "top" ? -1 : surface.originEdge === "bottom" ? 1 : 0)
    }
    NumberAnimation {
        id: reveal
        target: surface
        property: "remaining"
        to: 0
        duration: 180
        easing.type: Easing.OutCubic
    }
    NumberAnimation {
        id: retreat
        target: surface
        property: "remaining"
        to: 1
        easing.type: Easing.InCubic
        onFinished: surface.hide()
    }
    onVisibleChanged: {
        receivedFocus = false;
        retreat.stop();
        reveal.stop();
        remaining = visible && !surface.panel.overflowMenu.movingId && surface.panel.panelModel.style.slidePopups ? 1 : 0;
        if (remaining)
            reveal.start();
    }
}
