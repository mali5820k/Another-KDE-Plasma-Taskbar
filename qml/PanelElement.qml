// SPDX-License-Identifier: MIT
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import "Presentation.js" as Presentation
import QtQuick.Window

Item {
    required property var panel
    id: elementRoot
    objectName: "element:" + element.id
    required property var modelData
    readonly property var element: modelData
    required property bool vertical
    required property real budget
    required property int siblingCount
    required property real regionSpacing
    required property string regionAlignment
    required property real regionLength
    required property int index
    readonly property bool isTasks: element.type === "launchers"
    readonly property bool isTray: element.type === "tray"
    readonly property bool isSeparator: element.type === "separator"
    readonly property bool isSpacer: element.type === "spacer"
    readonly property bool customized: !!element.presentation?.type
    readonly property bool isWidget: (customized && !isTasks && !isTray) || element.type === "widget" || element.type === "clock" || element.type === "menu"
    readonly property string widgetId: element.type === "clock" ? "org.akpt.clock" : (element.plugin || "")
    readonly property real taskLength: pager.visible ? Math.floor(budget) : Math.min(Math.floor(budget), pager.edgeSpace + (vertical ? taskItems.implicitHeight : taskItems.implicitWidth))
    readonly property real extraLength: isTasks ? Math.max(0, pager.rows.natural + pager.edgeSpace - taskLength) : 0
    readonly property int trayLength: trayItems.stripItem?.expandedLength ?? 0
    readonly property Item paintedTray: isTray ? trayItems : null
    implicitWidth: vertical ? elementRoot.panel.itemSize : isTasks ? taskLength : isTray ? trayLength : isSeparator ? 2 : isSpacer ? 14 : isWidget ? Math.max(1, customWidget.implicitWidth + 8) : elementRoot.panel.itemSize
    implicitHeight: vertical ? (isTasks ? taskLength : isTray ? trayLength : isSeparator ? 2 : isSpacer ? 14 : isWidget ? customWidget.implicitHeight + 4 : elementRoot.panel.itemSize) : elementRoot.panel.itemSize

    Rectangle {
        objectName: elementRoot.element.type === "clock" ? "clockHighlight" : ""
        anchors.centerIn: parent
        width: elementRoot.vertical ? elementRoot.panel.highlightSpan : parent.width
        height: elementRoot.vertical ? parent.height : elementRoot.panel.highlightSpan
        visible: elementRoot.element.type === "clock" || elementRoot.element.type === "menu"
        radius: Presentation.statusRadius(elementRoot.panel.statusOptions)
        color: Presentation.statusHoverColor(elementRoot.panel.statusOptions, widgetButton.containsMouse, widgetButton.pressed, false)
    }
    WidgetNode {
        id: customWidget
        iconLight: elementRoot.element.type === "clock" ? Presentation.statusBrightness(elementRoot.panel.statusOptions, widgetButton.containsMouse) : 0
        popupHost: elementRoot.panel.previewWindow ? null : elementRoot.panel
        anchors.centerIn: parent
        node: {
            const revision = elementRoot.panel.widgetStore.revision;
            if (!elementRoot.isWidget)
                return {};
            if (elementRoot.element.type === "menu" && !elementRoot.customized)
                return Presentation.startButton();
            return elementRoot.element.presentation?.type ? elementRoot.element.presentation : elementRoot.panel.widgetStore.runtimeDocument(elementRoot.widgetId).root || ({
                    "type": "text",
                    "text": "Missing widget"
                });
        }
        scale: elementRoot.vertical ? Math.min(1, parent.width / implicitWidth) : Math.min(1, (elementRoot.element.type === "clock" ? elementRoot.panel.panelThickness - 2 : parent.height) / implicitHeight)
        accent: elementRoot.panel.accent
        preview: elementRoot.panel.previewWindow || elementRoot.element.type === "menu"
        enabled: !preview
        dataSource: elementRoot.panel.panelController
        revision: elementRoot.panel.panelController.widgetRevision
    }
    Rectangle {
        anchors.fill: parent
        visible: !elementRoot.isWidget && !elementRoot.isTasks && !elementRoot.isTray && !elementRoot.isSpacer
        radius: elementRoot.isSeparator ? 0 : 7
        color: elementRoot.isSeparator ? "#7b8190" : "#333844"
        border.color: elementRoot.isSeparator ? color : "#596171"
        opacity: elementRoot.isSeparator ? (elementRoot.element.options.hidden ? 0 : 0.8) : 1
    }

    Label {
        id: widgetLabel
        anchors.centerIn: parent
        visible: !elementRoot.isWidget && !elementRoot.isTasks && !elementRoot.isTray && !elementRoot.isSeparator && !elementRoot.isSpacer
        color: "#f3f5f7"
        font.pixelSize: 16
        text: String(elementRoot.element.label || "?").charAt(0).toUpperCase()
    }

    MouseArea {
        anchors.fill: parent
        id: widgetButton
        hoverEnabled: true
        objectName: elementRoot.element.type === "clock" ? "calendarButton" : elementRoot.element.type === "menu" ? "launcherButton" : ""
        visible: elementRoot.element.type === "menu" || (elementRoot.element.type === "clock" && !elementRoot.panel.previewWindow)
        cursorShape: Qt.ArrowCursor
        acceptedButtons: elementRoot.element.type === "menu" ? Qt.LeftButton | Qt.RightButton : Qt.LeftButton
        onClicked: mouse => {
            if (mouse.button === Qt.RightButton) {
                if (!elementRoot.panel.previewWindow)
                    elementRoot.panel.launcherActions.display(elementRoot);
                return;
            }
            if (elementRoot.element.type === "menu")
                elementRoot.panel.showApplicationMenu(elementRoot);
            else {
                elementRoot.panel.calendarMenu.colors = elementRoot.panel.colorsFor(elementRoot.element.options);
                elementRoot.panel.calendarView.header = elementRoot.element.options.header || {};
                elementRoot.panel.calendarView.reset();
                elementRoot.panel.calendarMenu.openAt(elementRoot.mapToItem(elementRoot.panel.contentItem, 0, 0), 362, 366 + elementRoot.panel.calendarView.extraHeight);
            }
        }
    }

    TaskPager {
        id: pager
        tasks: taskItems.moving >= 0 ? taskItems.snapshot : taskItems.currentTasks
        options: elementRoot.element.options
        thickness: elementRoot.panel.panelThickness
        available: elementRoot.budget
        vertical: elementRoot.vertical
        x: vertical ? (parent.width - width) / 2 : parent.width - width
        y: vertical ? parent.height - height : (parent.height - height) / 2
        onNavigating: {
            elementRoot.panel.hoverSurface.delay.cancel()
            elementRoot.panel.hoverSurface.hide()
        }
    }

    Grid {
        id: taskItems
        property int moving: -1
        property int destination: -1
        property real distance: 0
        // Keep delegate geometry stable across focus and title changes during a grab.
        readonly property var currentTasks: elementRoot.isTasks && !elementRoot.panel.reloadingIcons ? elementRoot.panel.panelController.tasks : []
        readonly property var notificationCounts: elementRoot.isTasks && elementRoot.element.options?.showNotificationBadge !== false
            ? Presentation.notificationCounts(currentTasks, elementRoot.panel.desktopStatus.notices,
                                              elementRoot.panel.desktopStatus.launcherCounts) : ({})
        property var snapshot: []
        function taskAt(index: int): TaskFace {
            return taskRepeater.itemAt(index) as TaskFace;
        }
        function axis(point) {
            return elementRoot.vertical ? point.y : point.x;
        }
        function slotAt(point, pressing) {
            const pos = axis(point);
            const cross = elementRoot.vertical ? point.x : point.y;
            // A drag must start on a task. Once grabbed, the first and last
            // insertion slots extend indefinitely along the panel axis.
            const length = elementRoot.vertical ? height : width;
            if (!pressing && pos <= 0)
                return 0;
            if (!pressing && pos >= length)
                return taskRepeater.count - 1;
            if (cross < -6 || cross > (elementRoot.vertical ? width : height) + 6)
                return -1;
            let insertion = 0;
            for (let i = 0; i < taskRepeater.count; ++i) {
                const item = taskItems.taskAt(i);
                if (!item)
                    return -1;
                const start = (elementRoot.vertical ? item.y : item.x) + (pressing ? item.displacement : 0);
                // Count the other original centers to the left of the drop.
                // Animated translations must never feed back into hit testing.
                if (!pressing) {
                    if (i !== moving && pos > start + item.span / 2)
                        ++insertion;
                    continue;
                }
                if (pos >= start - spacing / 2 && pos < start + item.span + spacing / 2)
                    return i;
            }
            return pressing ? -1 : insertion;
        }
        function resetDrag() {
            moving = -1;
            snapshot = [];
            destination = -1;
            distance = 0;
        }
        function offset(i) {
            if (moving < 0)
                return offsets[i] ?? 0;
            if (destination < 0)
                return 0;
            if (i === moving) {
                const item = taskItems.taskAt(i);
                if (!item)
                    return 0;
                const start = elementRoot.vertical ? item.y : item.x;
                const length = elementRoot.vertical ? height : width;
                return Math.max(-start, Math.min(distance, length - item.span - start));
            }
            const span = (taskItems.taskAt(moving)?.span ?? 0) + spacing;
            if (i > moving && i <= destination)
                return -span;
            if (i < moving && i >= destination)
                return span;
            return 0;
        }
        DragHandler {
            id: reorder
            enabled: elementRoot.isTasks && !elementRoot.panel.previewWindow && taskRepeater.count > 1
            target: null
            acceptedButtons: Qt.LeftButton
            cursorShape: active ? Qt.ClosedHandCursor : Qt.ArrowCursor
            function updatePosition() {
                taskItems.destination = taskItems.slotAt(centroid.position, false);
                taskItems.distance = taskItems.axis(centroid.position) - taskItems.axis(centroid.pressPosition);
            }
            onCentroidChanged: if (taskItems.moving >= 0)
                updatePosition()
            onGrabChanged: (transition, point) => {
                if (transition === PointerDevice.GrabExclusive) {
                    taskItems.snapshot = taskItems.currentTasks;
                    taskItems.moving = taskItems.slotAt(centroid.pressPosition, true);
                    if (taskItems.taskAt(taskItems.moving)?.temporaryLaunch) {
                        taskItems.resetDrag();
                        return;
                    }
                    elementRoot.panel.hoverSurface.delay.cancel();
                    elementRoot.panel.hoverSurface.hide();
                    updatePosition();
                } else if (transition === PointerDevice.CancelGrabExclusive) {
                    taskItems.resetDrag();
                } else if (transition === PointerDevice.UngrabExclusive && taskItems.moving >= 0) {
                    // The handler centroid can reset before ungrab. Use the release event in scene coordinates.
                    taskItems.destination = taskItems.slotAt(taskItems.mapFromItem(null, point.scenePosition), false);
                    const source = taskItems.taskAt(taskItems.moving)?.modelData.taskKey;
                    const target = taskItems.destination >= 0 ? taskItems.taskAt(taskItems.destination)?.modelData.taskKey : "";
                    taskItems.resetDrag();
                    if (source && target && source !== target)
                        elementRoot.panel.panelController.moveTask(source, target);
                }
            }
        }
        readonly property var offsets: {
            if (!visible || moving >= 0 || !livePointer.hovered || !elementRoot.element.options.magnification || elementRoot.element.options.displace === false)
                return [];
            const v = elementRoot.vertical;
            const row = elementRoot.parent;
            const siblingCount = elementRoot.siblingCount;
            const start = v ? row.y : row.x;
            const end = (v ? elementRoot.regionLength - row.height : elementRoot.regionLength - row.width) - start;
            return Presentation.dockOffsets(taskRepeater, elementRoot.index === 0 ? start : elementRoot.regionSpacing, elementRoot.index === siblingCount - 1 ? end : elementRoot.regionSpacing);
        }
        HoverHandler {
            id: livePointer
        }
        verticalItemAlignment: Grid.AlignVCenter
        horizontalItemAlignment: Grid.AlignHCenter
        visible: elementRoot.isTasks
        width: implicitWidth
        height: implicitHeight
        anchors.centerIn: parent
        anchors.horizontalCenterOffset: !elementRoot.vertical && pager.visible ? -pager.width / 2 : 0
        anchors.verticalCenterOffset: elementRoot.vertical && pager.visible ? -pager.height / 2 : 0
        // A very short panel may have less than one full button of space.
        scale: Math.min(1, pager.rows.room / Math.max(1, elementRoot.vertical ? height : width))
        spacing: pager.spacing
        columns: elementRoot.vertical ? 1 : Math.max(1, taskRepeater.count)
        Repeater {
            id: taskRepeater
            // Keep slots alive as identities change. Replacing a list model
            // would temporarily collapse the grid and recenter its region.
            readonly property var entries: pager.entries
            model: entries.length
            delegate: TaskFace {
                id: taskDelegate
                itemSpacing: taskItems.spacing
                offsets: taskItems.offsets
                modelData: taskRepeater.entries[index] ?? ({})
                notificationCount: taskItems.notificationCounts[identity] || 0
                audioTasks: options.showAudioBadge === false ? ({}) : elementRoot.panel.desktopStatus.state.audioTasks || ({})
                readonly property string identity: modelData.taskKey || ""
                onIdentityChanged: if (pointerOver && elementRoot && taskItems && !elementRoot.panel.previewWindow && taskItems.moving < 0)
                    elementRoot.panel.hoverSurface.delay.arm(taskDelegate)
                labelBudget: pager.labelBudget(index)
                flat: elementRoot.element.options.style !== "boxed"
                options: elementRoot.element.options
                vertical: elementRoot.vertical
                dragging: taskItems.moving === index
                z: dragging ? 1 : 0
                displacement: taskItems.offset(index)
                opacity: dragging ? .82 : 1
                cursor: taskItems.moving < 0 && livePointer.hovered ? (vertical ? livePointer.point.position.y : livePointer.point.position.x) : -1
                edge: elementRoot.panel.panelModel.edge
                crossSpace: elementRoot.panel.panelThickness - 4
                highlightSpan: elementRoot.panel.highlightSpan
                extent: Presentation.taskExtent(options, modelData, elementRoot.panel.panelThickness)
                accent: elementRoot.panel.accent
                templateNode: elementRoot.element.presentation
                provider: elementRoot.panel.panelController
                revision: elementRoot.panel.panelController.widgetRevision
                onPointerOverChanged: {
                    // A delegate can lose hover after its region has been destroyed.
                    if (!elementRoot || !taskItems || elementRoot.panel.previewWindow || taskItems.moving >= 0)
                        return;
                    if (pointerOver)
                        elementRoot.panel.hoverSurface.delay.arm(taskDelegate);
                    else
                        elementRoot.panel.hoverSurface.delay.leave(taskDelegate);
                }
                onActivate: {
                    elementRoot.panel.hoverSurface.delay.cancel();
                    if (elementRoot.panel.previewWindow || temporaryLaunch)
                        return;
                    const task = modelData;
                    if (count > 1) {
                        if (options.showPreviews === false)
                            elementRoot.panel.windowChoices.display(taskDelegate);
                        else {
                            elementRoot.panel.hoverSurface.delay.arm(taskDelegate);
                            elementRoot.panel.hoverSurface.delay.stop();
                            if (!elementRoot.panel.hoverSurface.visible)
                                elementRoot.panel.hoverSurface.display(taskDelegate);
                        }
                        return;
                    }
                    elementRoot.panel.hoverSurface.hide();
                    if (task.active && task.minimizable)
                        elementRoot.panel.panelController.toggleTaskMinimized(task.row);
                    else
                        elementRoot.panel.panelController.activateTask(task.row);
                }
                onContext: if (!elementRoot.panel.previewWindow && !temporaryLaunch)
                    elementRoot.panel.taskActions.showTask(taskDelegate, modelData)
                onNewInstance: if (!elementRoot.panel.previewWindow && !temporaryLaunch)
                    elementRoot.panel.panelController.newTaskInstance(modelData.row)
            }
        }
    }

    DropArea {
        id: stripDrop
        anchors.fill: trayItems
        anchors.margins: -5
        z: 2
        enabled: !!elementRoot.panel.overflowMenu.movingId && elementRoot.panel.overflowMenu.strip === trayItems.stripItem
        keys: ["application/x-akpt-tray-item"]
        function boundary(x, y) {
            const strip = trayItems.stripItem;
            const point = strip.mapFromItem(stripDrop, x, y);
            return Math.max(0, Math.min(strip.shown.length,
                Math.round((strip.vertical ? point.y : point.x) / strip.slotSize) - strip.leadingSlots));
        }
        function overArrow(x, y) {
            const strip = trayItems.stripItem;
            const point = strip.mapFromItem(stripDrop, x, y);
            return elementRoot.panel.overflowMenu.fromPanel && Math.floor((strip.vertical ? point.y : point.x) / strip.slotSize) === strip.leadingSlots - 1;
        }
        onDropped: drop => elementRoot.panel.overflowMenu.receive(drop, overArrow(drop.x, drop.y), boundary(drop.x, drop.y))
        Rectangle {
            visible: stripDrop.containsDrag && !stripDrop.overArrow(stripDrop.drag.x, stripDrop.drag.y)
            readonly property bool vertical: !!trayItems.stripItem?.vertical
            readonly property real position: visible ? 5 + (trayItems.stripItem.leadingSlots + stripDrop.boundary(stripDrop.drag.x, stripDrop.drag.y)) * trayItems.stripItem.slotSize : 0
            x: vertical ? 5 : position - 1
            y: vertical ? position - 1 : 5
            width: vertical ? trayItems.width : 2
            height: vertical ? 2 : trayItems.height
            color: elementRoot.panel.accent
        }
        Rectangle {
            anchors.fill: parent
            visible: stripDrop.enabled
            radius: 6
            color: stripDrop.containsDrag ? "#403e9e70" : "transparent"
            border.color: elementRoot.panel.accent
        }
    }
    Loader {
        id: trayItems
        readonly property StatusStrip stripItem: item as StatusStrip
        // Keep the compact controls against the same edge as their region.
        readonly property real foldOffset: {
            if (!stripItem?.folded)
                return 0;
            const half = stripItem.shown.length * stripItem.slotSize / 2;
            return elementRoot.regionAlignment === "end" ? half :
                   elementRoot.regionAlignment === "center" ? 0 : -half;
        }
        anchors.centerIn: parent
        anchors.horizontalCenterOffset: elementRoot.vertical ? 0 : foldOffset
        anchors.verticalCenterOffset: elementRoot.vertical ? foldOffset : 0
        active: elementRoot.isTray && !elementRoot.panel.reloadingIcons
        sourceComponent: StatusStrip {
            id: strip
            entries: elementRoot.panel.panelController.trayItems
            status: elementRoot.panel.desktopStatus.state
            noticeCount: elementRoot.panel.desktopStatus.notices.length
            collapsed: elementRoot.panel.collapsed
            excluded: elementRoot.panel.desktopStatus.excluded
            passive: elementRoot.panel.panelController.passiveItems
            promoted: elementRoot.panel.desktopStatus.promoted
            itemOrder: elementRoot.panel.desktopStatus.itemOrder
            transfer: elementRoot.panel.overflowMenu
            onReorderRequested: ids => { if (!elementRoot.panel.previewWindow) elementRoot.panel.desktopStatus.reorder(ids); }
            onHint: (owner, text) => elementRoot.panel.widgetHint(owner, text)
            networkIcon: elementRoot.panel.panelController.networkIcon
            templateNode: elementRoot.element.presentation
            options: elementRoot.element.options
            provider: elementRoot.panel.panelController
            revision: elementRoot.panel.panelController.widgetRevision
            accent: elementRoot.panel.accent
            thickness: elementRoot.panel.itemSize
            highlightSpan: elementRoot.panel.highlightSpan
            vertical: elementRoot.vertical
            available: elementRoot.budget
            editing: elementRoot.panel.previewWindow
            onExpand: elementRoot.panel.overflowMenu.display(strip)
            onAction: (entry, gesture, globalPoint, localPoint, delta) => elementRoot.panel.statusAction(entry, gesture, globalPoint, mapToItem(elementRoot.panel.contentItem, localPoint), delta, options)
        }
    }
}
