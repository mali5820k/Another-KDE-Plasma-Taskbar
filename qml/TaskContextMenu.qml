// SPDX-License-Identifier: MIT
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Window

PanelFlyout {
    id: taskMenu
    component Rule: Item {
        width: parent.width
        height: 9
        Rectangle {
            anchors.centerIn: parent
            width: parent.width - 20
            height: 1
            color: taskMenu.panel.colors.border
        }
    }
    component MainAction: ActionRow {
        rowColors: taskMenu.colors
        icon.width: 16
        icon.height: 16
        icon.color: "#bdc6d5"
        onHoveredChanged: if (hovered && taskMenu.more)
            taskMenu.toggleMore()
    }

    objectName: "akpt-task-actions"
    property var task: ({})
    property var shortcut: ({})
    property bool more: false
    property bool expandLeft: false
    property point origin
    function toggleMore() {
        more = !more;
        sizeMenu();
    }
    property int primaryHeight: 0
    function sizeMenu() {
        const rows = 2 + Number(!!task.pinned && !!task.editable) + Number(!!task.more.length) + task.actions.length + (task.windows.length > 1 ? task.windows.length : 0) + (task.window ? 2 + Number(task.newInstance && !task.actions.some(a => a.id === "new-window")) : 0);
        primaryHeight = Math.min(500, 14 + rows * 36 + (task.windows.length > 1 ? 9 : 0) + (task.window ? 9 : 0));
        openAt(origin, more ? 540 : 286, more ? Math.max(primaryHeight, Math.min(500, 14 + task.more.length * 36)) : primaryHeight);
    }
    function showTask(source, entry) {
        colors = taskMenu.panel.colorsFor(source.options);
        task = entry;
        shortcut = !taskMenu.panel.previewWindow && entry.window && !entry.desktopId && !entry.bundlePid
                   ? taskMenu.panel.panelController.windowShortcut(entry.row) : ({});
        more = false;
        origin = source.mapToItem(taskMenu.panel.contentItem, 0, 0);
        sizeMenu();
    }
    function run(action, row) {
        dismiss();
        if (taskMenu.panel.previewWindow)
            return;
        const current = taskMenu.panel.panelController.tasks.find(t => t.appId === task.appId);
        if (!current)
            return;
        // Opening the menu can change the active member of a group.
        // Keep window actions on the original member, or cancel if it left.
        const windowAction = ["activate", "minimize", "close"].includes(action) && task.window;
        const target = windowAction ? row ?? task.row : current.row;
        const member = current.windows.find(w => w.row === target);
        if (windowAction && !member)
            return;
        if (action === "minimize" && member?.minimized !== task.minimized)
            return;
        if (action === "pin" && current.pinned !== task.pinned)
            return;
        if (action === "activate")
            taskMenu.panel.panelController.activateTask(target);
        if (action === "new")
            taskMenu.panel.panelController.newTaskInstance(target);
        if (action === "pin")
            taskMenu.panel.panelController.toggleTaskPinned(target);
        if (action === "minimize")
            taskMenu.panel.panelController.toggleTaskMinimized(target);
        if (action === "close")
            taskMenu.panel.panelController.closeTask(target);
    }
    ScrollView {
        id: morePane
        visible: taskMenu.more
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        x: taskMenu.expandLeft ? 7 : actionsScroll.width + 19
        anchors.margins: 7
        width: Math.max(0, parent.width - actionsScroll.width - 26)
        contentWidth: availableWidth
        clip: true
        background: Rectangle {
            color: taskMenu.colors.secondary
            radius: 9
        }
        Column {
            width: morePane.availableWidth
            Repeater {
                model: taskMenu.more ? taskMenu.task.more : []
                ActionRow {
                    rowColors: taskMenu.colors
                    required property var modelData
                    text: (modelData.checked ? "✓  " : "") + modelData.name
                    onClicked: {
                        taskMenu.dismiss();
                        taskMenu.panel.panelController.windowAction(taskMenu.task.row, modelData.id);
                    }
                }
            }
        }
    }
    ScrollView {
        id: actionsScroll
        x: taskMenu.expandLeft ? parent.width - width - 7 : 7
        height: Math.max(0, Math.min(taskMenu.primaryHeight, parent.height) - 14)
        y: taskMenu.panel.panelModel.edge === "bottom" ? parent.height - height - 7 : 7
        width: Math.min(272, parent.width - 14)
        contentWidth: availableWidth
        clip: true
        Column {
            width: actionsScroll.availableWidth
            Column {
                width: parent.width
                Repeater {
                    model: taskMenu.task.windows?.length > 1 ? taskMenu.task.windows : []
                    MainAction {
                        required property var modelData
                        text: (modelData.active ? "●  " : "") + modelData.title
                        onClicked: taskMenu.run("activate", modelData.row)
                    }
                }
                Rule {
                    visible: taskMenu.task.windows?.length > 1
                }
                MainAction {
                    icon.name: "window-restore"
                    text: taskMenu.task.window ? "Focus" : "Open"
                    enabled: !!taskMenu.task.window || !!taskMenu.task.newInstance
                    onClicked: taskMenu.run("activate")
                }
                MainAction {
                    icon.name: "window-new"
                    visible: !!taskMenu.task.newInstance && !(taskMenu.task.actions || []).some(a => a.id === "new-window") && !!taskMenu.task.window
                    text: "New window"
                    enabled: !!taskMenu.task.newInstance
                    onClicked: taskMenu.run("new")
                }
                MainAction {
                    visible: !!taskMenu.task.window
                    icon.name: taskMenu.task.minimized ? "window-restore" : "window-minimize"
                    text: taskMenu.task.minimized ? "Restore" : "Minimize"
                    enabled: !!taskMenu.task.minimizable
                    onClicked: taskMenu.run("minimize")
                }
                MainAction {
                    objectName: "editShortcut"
                    visible: !!taskMenu.task.pinned && !!taskMenu.task.editable
                    icon.name: "document-edit"
                    text: "Edit shortcut…"
                    onClicked: {
                        taskMenu.panel.panelController.editShortcut(taskMenu.task.desktopId);
                        taskMenu.dismiss();
                    }
                }
                MainAction {
                    objectName: "taskPin"
                    icon.name: taskMenu.task.pinned ? "window-unpin" : "window-pin"
                    text: taskMenu.task.pinned ? "Unpin" : taskMenu.task.desktopId ? "Pin" : taskMenu.task.bundlePid ? "Pin AppImage…" : taskMenu.shortcut.file ? "Pin application…" : "Create application shortcut…"
                    onClicked: {
                        if (taskMenu.task.pinned || taskMenu.task.desktopId)
                            taskMenu.run("pin");
                        else if (taskMenu.shortcut.file)
                            taskMenu.panel.pinDialog.showFor(taskMenu.task, taskMenu.shortcut, taskMenu.origin);
                        else {
                            taskMenu.panel.panelController.addShortcut(taskMenu.task.appId, taskMenu.task.bundlePid || 0);
                            taskMenu.dismiss();
                        }
                    }
                }
                ActionRow {
                    rowColors: taskMenu.colors
                    objectName: "moreActions"
                    visible: !!taskMenu.task.more?.length
                    text: "More"
                    icon.name: "view-more"
                    icon.width: 16
                    icon.height: 16
                    icon.color: "#bdc6d5"
                    highlighted: taskMenu.more
                    Keys.onRightPressed: if (!taskMenu.more)
                        taskMenu.toggleMore()
                    Keys.onLeftPressed: if (taskMenu.more)
                        taskMenu.toggleMore()
                    Label {
                        anchors.right: parent.right
                        anchors.rightMargin: 14
                        anchors.verticalCenter: parent.verticalCenter
                        color: "#ced6e0"
                        text: taskMenu.more ? "‹" : "›"
                        font.pixelSize: 19
                    }
                    onClicked: taskMenu.toggleMore()
                }
                Repeater {
                    model: taskMenu.task.actions || []
                    MainAction {
                        required property var modelData
                        text: modelData.name
                        onClicked: {
                            taskMenu.dismiss();
                            if (!taskMenu.panel.previewWindow)
                                taskMenu.panel.panelController.launchApplicationAction(taskMenu.task.desktopId, modelData.id);
                        }
                    }
                }
                Rule {
                    visible: !!taskMenu.task.window
                }
                MainAction {
                    visible: !!taskMenu.task.window
                    icon.name: "window-close"
                    text: "Close window"
                    enabled: !!taskMenu.task.closable
                    onClicked: taskMenu.run("close")
                }
            }
        }
    }
}
