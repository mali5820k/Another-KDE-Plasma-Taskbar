// SPDX-License-Identifier: MIT
import QtQuick

// Store the centre in hundredths of a percent. Commit only on release.
MouseArea {
    id: handle
    required property Item reference
    property bool locked: false
    property bool snapping: true
    property bool round: false
    property point grab
    property point pending
    property bool moving: false
    signal placed(int px, int py)
    anchors.fill: parent
    cursorShape: locked ? Qt.ArrowCursor : pressed ? Qt.ClosedHandCursor : Qt.OpenHandCursor
    preventStealing: true
    containmentMask: QtObject {
        function contains(point: point): bool {
            return !handle.round || Math.hypot(point.x - handle.width / 2, point.y - handle.height / 2) <= handle.width / 2;
        }
    }
    function coordinate(value, length, snap) {
        if (snap) {
            const guide = Math.round(value * 2 / length) * length / 2;
            if (Math.abs(value - guide) <= 10)
                value = guide;
        }
        return Math.max(0, Math.min(10000, Math.round(value * 10000 / length)));
    }
    onPressed: mouse => {
        grab = Qt.point(mouse.x - width / 2, mouse.y - height / 2);
        moving = false;
    }
    onPositionChanged: mouse => {
        if (!pressed || locked || reference.width <= 0 || reference.height <= 0)
            return;
        const p = mapToItem(reference, mouse.x, mouse.y);
        const snap = snapping && !(mouse.modifiers & Qt.ShiftModifier);
        pending = Qt.point(coordinate(p.x - grab.x, reference.width, snap), coordinate(p.y - grab.y, reference.height, snap));
        moving = true;
    }
    onCanceled: moving = false
    onReleased: {
        if (moving) {
            moving = false;
            placed(pending.x, pending.y);
        }
    }
}
