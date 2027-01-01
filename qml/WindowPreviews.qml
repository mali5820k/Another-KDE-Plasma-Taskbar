// SPDX-License-Identifier: MIT
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "Presentation.js" as Presentation
import QtQuick.Window

Window {
    id: windowList
    required property var panel
    readonly property alias delay: previewDelay
    Timer {
        id: previewDelay
        property TaskFace candidate
        function cancel() {
            stop();
            candidate = null;
        }
        function arm(button) {
            cancel();
            if (windowList.panel.openFlyout)
                return;
            if (windowList.visible && windowList.appId !== button.modelData.appId)
                windowList.hide();
            if (!button.running || button.options.showPreviews === false)
                return;
            candidate = button;
            if (windowList.visible) {
                leaveList.stop();
                return;
            }
            interval = button.options.hoverDelay ?? Presentation.defaultHoverDelay;
            restart();
        }
        function leave(button) {
            if (candidate !== button)
                return;
            cancel();
            if (windowList.visible)
                leaveList.restart();
        }
        onTriggered: if (candidate?.pointerOver && !windowList.panel.openFlyout)
            windowList.display(candidate)
        onCandidateChanged: if (!candidate && windowList.visible)
            leaveList.restart()
    }
    Timer {
        id: leaveList
        interval: 350
        onTriggered: if (!listHover.hovered && !previewDelay.candidate?.pointerOver)
            windowList.hide()
    }

    readonly property var colors: windowList.panel.colorsFor(settings.previewFill ?
        Object.assign({}, settings, {background: settings.previewFill}) : settings)
    palette.button: colors.tertiary
    palette.windowText: colors.text
    objectName: "akpt-windows"
    transientParent: null
    flags: Qt.Tool | Qt.FramelessWindowHint | Qt.WindowDoesNotAcceptFocus
    color: "transparent"
    property string appId: ""
    property string appName: ""
    property var renderer: null
    property point origin
    property string iconName: ""
    property string iconSource: ""
    property var settings: ({})
    readonly property bool horizontal: settings.previewDirection !== "vertical"
    readonly property int cardWidth: settings.previewWidth ?? (stacked ? 300 : renderer ? 392 : 330)
    readonly property int pageSize: Math.min(3, Math.max(1, members.count))
    readonly property bool stacked: !!renderer && settings.previewLayout !== "compact"
    readonly property int rowHeight: stacked ? (settings.previewHeight ?? 132) + 42 : renderer ? 116 : 50
    component CloseWindow: ToolButton {
        id: closeButton
        required property int targetRow
        objectName: "closePreviewWindow"
        Accessible.name: "Close window"
        width: 24
        height: 24
        background: Rectangle {
            radius: 12
            color: closeButton.hovered ? "#ff6868" : "#e24242"
            anchors.centerIn: parent
            width: 17
            height: 17
        }
        contentItem: Text {
            text: "×"
            font.pixelSize: 16
            color: "#160c10"
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
        }
        onClicked: if (targetRow >= 0 && !windowList.panel.previewWindow) windowList.panel.panelController.closeTask(targetRow)
    }
    ListModel {
        id: members
    }
    function update(entry) {
        if (!entry?.windows?.length) {
            hide();
            return;
        }
        appName = entry.name || entry.appId || "Application";
        iconName = entry.iconName || "application-x-executable";
        iconSource = entry.iconSource || "";
        // A title or focus change must not reconnect an unchanged stream.
        const rows = entry.windows;
        for (let i = members.count - 1; i >= 0; --i)
            if (!rows.some(w => w.row === members.get(i).row))
                members.remove(i);
        for (let i = 0; i < rows.length; i++) {
            const w = rows[i];
            let old = i;
            while (old < members.count && members.get(old).row !== w.row)
                ++old;
            if (old === members.count)
                members.insert(i, w);
            else {
                if (old !== i)
                    members.move(old, i, 1);
                members.set(i, w);
            }
        }
    }
    function focusMember(selected) {
        // Hiding clears the delegates. Keep the action in the window's context.
        if (windowList.panel.previewWindow || selected < 0) return;
        windowList.panel.panelController.activateTask(selected);
        hide();
    }
    function display(button) {
        if (button.options.showPreviews === false || !button.modelData.windows?.length)
            return;
        settings = button.options;
        appId = button.modelData.appId;
        origin = button.mapToItem(windowList.panel.contentItem, 0, 0);
        renderer = button.options.livePreviews === false ? null : windowList.panel.panelController.previewRenderer(windowList);
        update(button.modelData);
        list.positionViewAtBeginning();
        windowList.panel.panelController.showFlyout(windowList, origin, horizontal ? cardWidth * pageSize : cardWidth,
                                   48 + (horizontal ? 1 : Math.min(renderer ? 3 : 7, members.count)) * rowHeight);
    }
    Connections {
        target: windowList.panel.panelController
        enabled: windowList.visible
        function onTasksChanged() {
            windowList.update(windowList.panel.panelController.tasks.find(t => t.appId === windowList.appId));
        }
        function onPanelChanged() {
            windowList.hide();
        }
    }
    onVisibleChanged: if (!visible) {
        windowList.panel.panelController.stopPreviews();
        renderer = null;
        members.clear();
        appId = "";
        appName = "";
        iconSource = "";
        iconName = "";
    }
    Rectangle {
        anchors.fill: parent
        color: windowList.colors.background
        border.color: windowList.colors.border
        radius: windowList.settings.previewRadius ?? 8
    }
    CloseWindow {
        anchors.right: parent.right
        anchors.rightMargin: 8
        y: 7
        visible: members.count === 1 && !!members.get(0)?.closable && windowList.settings.previewClose !== false
        targetRow: members.count ? members.get(0).row : -1
    }
    HoverHandler {
        id: listHover
        onHoveredChanged: if (!hovered)
            leaveList.restart()
    }
    Label {
        objectName: "previewAppName"
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.margins: 16
        y: 11
        anchors.rightMargin: 38
        text: windowList.appName
        textFormat: Text.PlainText
        elide: Text.ElideRight
        color: windowList.colors.text
        font.pixelSize: 15
        font.bold: true
    }
    ListView {
        id: list
        objectName: "previewList"
        anchors.fill: parent
        anchors.margins: 8
        anchors.topMargin: 40
        clip: true
        model: members
        orientation: windowList.horizontal ? ListView.Horizontal : ListView.Vertical
        boundsBehavior: Flickable.StopAtBounds
        snapMode: ListView.SnapToItem
        ScrollBar.vertical: ScrollBar { policy: windowList.horizontal ? ScrollBar.AlwaysOff : ScrollBar.AsNeeded }
        ScrollBar.horizontal: ScrollBar { policy: windowList.horizontal ? ScrollBar.AsNeeded : ScrollBar.AlwaysOff }
        WheelHandler {
            enabled: windowList.horizontal && list.contentWidth > list.width
            target: null
            onWheel: event => {
                const delta = event.pixelDelta.y || event.angleDelta.y;
                if (!delta) return;
                const step = list.width / windowList.pageSize;
                list.contentX = Math.max(0, Math.min(list.contentWidth - list.width, list.contentX - (event.pixelDelta.y || Math.sign(delta) * step)));
                event.accepted = true;
            }
        }
        delegate: ActionRow {
            rowColors: windowList.colors
            id: card
            required property int row
            required property string title
            required property bool minimized
            required property bool active
            required property bool closable
            width: windowList.horizontal ? list.width / windowList.pageSize : list.width
            height: windowList.horizontal ? list.height : windowList.rowHeight
            padding: 7
            Accessible.name: title
            contentItem: GridLayout {
                columns: windowList.stacked ? 1 : 2
                columnSpacing: 12
                rowSpacing: 7
                Rectangle {
                    Layout.row: windowList.stacked ? 1 : 0
                    Layout.column: 0
                    Layout.fillWidth: windowList.stacked
                    Layout.preferredWidth: windowList.renderer ? 170 : 34
                    Layout.fillHeight: true
                    radius: 7
                    color: windowList.colors.secondary
                    clip: true
                    ToolButton {
                        anchors.centerIn: parent
                        background: null
                        enabled: false
                        icon.color: "transparent"
                        icon.width: 28
                        icon.height: 28
                        icon.name: windowList.iconSource ? "" : windowList.iconName
                        icon.source: windowList.iconSource
                        visible: !video.streaming
                    }
                    Loader {
                        id: video
                        enabled: false // The preview card owns pointer input, including over video.
                        objectName: "windowVideo"
                        anchors.fill: parent
                        property bool failed: false
                        // The optional PipeWire plugin supplies these properties at runtime.
                        readonly property var stream: item
                        readonly property bool streaming: !!stream && stream.visible && stream.ready && stream.streamSize.width > 0
                        // Half-open centre tests bound capture to one page even during a partial scroll.
                        readonly property real center: windowList.horizontal ? card.x + card.width / 2 - list.contentX : card.y + card.height / 2 - list.contentY
                        readonly property bool inView: windowList.visible && !card.minimized && center >= 0 && center < (windowList.horizontal ? list.width : list.height)
                        // Allow offscreen delegates to release their streams before
                        // filling new slots. Skip brief exposures during fast scrolling.
                        property bool settled: false
                        onInViewChanged: if (!inView) {
                            failed = false;
                            settled = false;
                        }
                        Timer {
                            interval: 60
                            running: video.inView && !video.settled && !!windowList.renderer
                            onTriggered: video.settled = true
                        }
                        active: inView && settled && !!windowList.renderer && !failed
                        sourceComponent: windowList.renderer
                        onLoaded: {
                            stream.allowDmaBuf = false;
                            windowList.panel.panelController.previewWindowItem(card.row, item);
                        }
                        Timer {
                            interval: 3500
                            running: video.active && !video.streaming
                            onTriggered: video.failed = true
                        }
                    }
                }
                RowLayout {
                    Layout.row: 0
                    Layout.column: windowList.stacked ? 0 : 1
                    Layout.fillWidth: true
                    Label {
                        text: card.title
                        textFormat: Text.PlainText
                        wrapMode: Text.Wrap
                        maximumLineCount: windowList.stacked ? 1 : 3
                        elide: Text.ElideRight
                        Layout.fillWidth: true
                        color: windowList.colors.text
                        font.pixelSize: 14
                    }
                    CloseWindow {
                        Layout.preferredWidth: 24
                        Layout.preferredHeight: 24
                        targetRow: card.row
                        visible: members.count > 1 && card.closable && windowList.settings.previewClose !== false
                    }
                    Label {
                        visible: card.minimized || video.failed
                        text: card.minimized ? "Minimized" : "Unavailable"
                        color: windowList.colors.muted
                        font.pixelSize: 12
                    }
                }
            }
            onClicked: windowList.focusMember(card.row)
        }
    }
}
