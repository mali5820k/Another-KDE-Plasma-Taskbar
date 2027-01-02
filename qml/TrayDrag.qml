// SPDX-License-Identifier: MIT
import QtQuick

// Wayland delivers the drag across the panel and popup's separate surfaces.
// Only the originating panel knows which item is being moved.
Item {
    id: source
    required property var host
    required property var stripItem
    required property var entry
    required property bool fromPanel
    anchors.fill: parent
    DragHandler {
        id: handler
        // Observe the same pointer stream as the click area. The drag
        // source stays separate for the native cross-window transfer.
        enabled: source.enabled
        parent: source.parent
        target: null
        acceptedButtons: Qt.LeftButton
        cursorShape: active ? Qt.ClosedHandCursor : Qt.ArrowCursor
        onActiveChanged: if (active) {
            source.host.begin(source, source.stripItem, source.entry, source.fromPanel);
            source.Drag.active = true;
        }
    }
    Drag.dragType: Drag.Automatic
    Drag.mimeData: ({"application/x-akpt-tray-item": "move"})
    Drag.supportedActions: Qt.MoveAction
    Drag.hotSpot: Qt.point(width / 2, height / 2)
    Drag.onDragFinished: action => {
        source.Drag.active = false;
        host.finish(action);
    }
    Component.onDestruction: if (host && host.sourceItem === source)
        host.finish(Qt.IgnoreAction)
}
