// SPDX-License-Identifier: MIT
import QtQuick
import QtTest

Timer {
    required property var panel
    property TestEvent events: TestEvent {}
    property var target
    running: true
    interval: 110
    function middle(item) {
        if (item.objectName === "taskButton" && item.index === 3) return item;
        for (const child of item.children) {
            const task = middle(child);
            if (task) return task;
        }
        return null;
    }
    onTriggered: {
        if (target) {
            if (target.zoom <= 1 || !target.pointerOver)
                throw new Error("Dock hover did not magnify the target");
            // Capture peak displacement, then let the resting-grid checks run.
            panel.contentItem.grabToImage(frame => {
                if (!frame.saveToFile("dock-hover.png"))
                    throw new Error("Cannot save the dock");
                events.mouseMove(panel.contentItem, 1, 1, 5, Qt.NoButton, Qt.NoModifier);
            });
            return;
        }
        target = middle(panel.contentItem);
        const pos = target.mapToItem(panel.contentItem, target.width / 2, target.height / 2);
        events.mouseMove(panel.contentItem, pos.x, pos.y, 5, Qt.NoButton, Qt.NoModifier);
        interval = 230;
        restart();
    }
}
