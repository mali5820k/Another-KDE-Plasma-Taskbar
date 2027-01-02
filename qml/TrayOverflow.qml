// SPDX-License-Identifier: MIT
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

PanelFlyout {
    id: overflow
    colors: overflow.panel.trayColors
    objectName: "akpt-status"
    property point anchor
    property var strip: null
    property Item sourceItem: null
    property string movingId: ""
    property bool fromPanel: false
    property bool accepted: false
    readonly property var entries: strip?.hidden ?? []
    readonly property var header: strip?.options.header ?? ({})
    readonly property int pitch: Math.max(38, (strip?.iconSize ?? 20) + 16)
    readonly property int columns: Math.max(1, Math.min(entries.length, Math.max(4, Math.ceil(208 / pitch))))
    readonly property bool compact: entries.length > 0 && entries.length < 5 && !Object.keys(header).length
    readonly property int gridWidth: entries.length ? columns * pitch : 208
    readonly property int gridHeight: Math.max(1, Math.min(5, Math.ceil(entries.length / columns))) * pitch
    readonly property int popupWidth: 24 + Math.max(gridWidth, compact ? (manageIcons.visible ? 126 : 88) : 208)
    readonly property int popupHeight: 24 + gridHeight + (overflowTools.visible ? 8 + Math.max(32, overflowHeader.implicitHeight) : 0)
    function resizeGrid() {
        if (visible && strip && !movingId && overflow.panel.openFlyout === overflow)
            overflow.panel.panelController.showFlyout(overflow, anchor, popupWidth, popupHeight);
    }
    onPopupWidthChanged: Qt.callLater(resizeGrid)
    onPopupHeightChanged: Qt.callLater(resizeGrid)
    function display(source) {
        colors = overflow.panel.colorsFor(source.options);
        statusGrid.sourceStrip = source;
        strip = source;
        anchor = source.mapToItem(overflow.panel.contentItem, 0, 0);
        openAt(anchor, popupWidth, popupHeight);
        statusGrid.positionViewAtBeginning();
        Qt.callLater(() => {
            if (overflow.visible && statusGrid.count) {
                statusGrid.currentIndex = 0;
                statusGrid.forceActiveFocus();
            }
        });
    }
    function begin(item, source, entry, hiding) {
        sourceItem = item;
        movingId = source.identity(entry);
        fromPanel = hiding;
        accepted = false;
        if (hiding)
            display(source);
        // The click-away surface normally sits over the entire output.
        // Let the real tray receive native drops during this grab.
        overflow.panel.dismissSurface.hide();
    }
    property var dropOrder: []
    function receive(drop, hiding, boundary) {
        if (!movingId || !strip || (hiding && !fromPanel))
            return;
        dropOrder = [];
        if (!hiding) {
            strip.folded = false;
            const ids = strip.shown.map(entry => strip.identity(entry));
            ids.splice(boundary, 0, movingId);
            dropOrder = ids.filter((id, i) => id !== movingId || i === boundary);
        }
        accepted = true;
        drop.accept(Qt.MoveAction);
    }
    // The delegate's QML context disappears as soon as the grid closes.
    function promote(id) {
        dismiss();
        if (strip) strip.folded = false;
        overflow.panel.desktopStatus.collapse(id, false);
    }
    function invoke(entry, gesture, point) {
        const settings = strip?.options;
        dismiss();
        overflow.panel.statusAction(entry, gesture, point, anchor, 0, settings, true);
    }
    function finish(action) {
        if (!movingId)
            return;
        const id = movingId;
        const commit = accepted && action === Qt.MoveAction;
        movingId = "";
        sourceItem = null;
        accepted = false;
        hide();
        strip = null;
        if (commit)
            overflow.panel.desktopStatus.place(dropOrder, fromPanel && dropOrder.length ? "" : id, fromPanel);
    }
    onVisibleChanged: if (!visible && !movingId)
        strip = null

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 12
        spacing: 8
        RowLayout {
            id: overflowTools
            Layout.fillWidth: true
            visible: overflowHeader.hasContent || manageIcons.visible
            PopoverHeader {
                id: overflowHeader
                settings: overflow.header
                title: overflow.compact ? "Tray apps" : "All System Tray Apps"
                titleSize: 13
                ink: overflow.colors.text
                Layout.preferredHeight: Math.max(30, implicitHeight)
            }
            Item { visible: !overflowHeader.hasContent; Layout.fillWidth: true }
            ToolButton {
                id: manageIcons
                objectName: "manageTrayApps"
                Layout.preferredWidth: 32
                Layout.preferredHeight: 32
                padding: 6
                hoverEnabled: true
                background: Rectangle {
                    radius: 8
                    color: manageIcons.down ? Qt.tint(overflow.colors.secondary, Qt.alpha(overflow.colors.primary, .28)) :
                           manageIcons.hovered ? overflow.colors.tertiary : overflow.colors.secondary
                    border.width: manageIcons.visualFocus ? 2 : 1
                    border.color: manageIcons.visualFocus ? overflow.colors.primary : overflow.colors.border
                }
                visible: !!overflow.strip?.choices.length
                icon.name: "configure"
                icon.color: manageIcons.hovered ? overflow.colors.buttonText : overflow.colors.cardText
                icon.width: 16
                icon.height: 16
                Accessible.name: "Choose which tray apps appear"
                ToolTip.visible: hovered
                ToolTip.text: Accessible.name
                onClicked: overflow.panel.visibilityMenu.display(overflow.strip, overflow.anchor)
            }
        }
        GridView {
            id: statusGrid
            property var sourceStrip
            objectName: "trayGrid"
            Layout.alignment: Qt.AlignHCenter
            Layout.preferredWidth: overflow.gridWidth
            Layout.minimumWidth: 0
            Layout.fillHeight: true
            cellWidth: overflow.pitch
            cellHeight: overflow.pitch
            keyNavigationEnabled: true
            clip: true
            model: overflow.entries
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: ScrollBar {}
            Label {
                anchors.centerIn: parent
                visible: statusGrid.count === 0
                text: "Drag a tray icon here to hide it"
                color: overflow.colors.muted
                font.pixelSize: 13
            }
            delegate: TrayIcon {
                id: tile
                // Keep the originating strip alive as a binding source until
                // this delegate is removed when the flyout closes.
                strip: statusGrid.sourceStrip
                objectName: "overflow:" + modelData.key
                width: statusGrid.cellWidth
                height: statusGrid.cellHeight
                background: Rectangle {
                    color: tilePointer.pressed ? overflow.colors.tertiary : tile.hovered || tile.visualFocus ? overflow.colors.secondary : "transparent"
                    radius: 6
                    border.width: tile.visualFocus ? 1 : 0
                    border.color: overflow.panel.accent
                }
                ToolTip.visible: hovered && !overflow.movingId && overflow.visible
                ToolTip.delay: 350
                ToolTip.text: Accessible.name
                function invoke(gesture) {
                    overflow.invoke(modelData, gesture, mapToGlobal(0, 0));
                }
                onClicked: invoke("activate")
                onPrimaryAction: gesture => invoke(gesture)
                Accessible.description: "Enter to open, Space to show in tray"
                Keys.onReturnPressed: invoke("activate")
                Keys.onSpacePressed: promote()
                function promote() {
                    overflow.promote(strip.identity(modelData));
                }
                MouseArea {
                    id: tilePointer
                    anchors.fill: parent
                    acceptedButtons: Qt.LeftButton | Qt.RightButton | Qt.MiddleButton
                    TrayDrag {
                        host: overflow
                        stripItem: tile.strip
                        entry: tile.modelData
                        fromPanel: false
                    }
                    onDoubleClicked: mouse => tile.doubleClick(mouse)
                    onClicked: mouse => {
                        if (mouse.button === Qt.LeftButton)
                            tile.primaryClick();
                        else if (mouse.button === Qt.RightButton && (mouse.modifiers & Qt.ShiftModifier))
                            tile.promote();
                        else
                            tile.invoke(mouse.button === Qt.MiddleButton ? "secondary" : "context");
                    }
                }
            }
        }
    }
    DropArea {
        id: gridDrop
        anchors.fill: parent
        enabled: overflow.fromPanel && !!overflow.movingId
        keys: ["application/x-akpt-tray-item"]
        onDropped: drop => overflow.receive(drop, true)
        Rectangle {
            anchors.fill: parent
            visible: gridDrop.containsDrag
            radius: 12
            color: "#203e9e70"
            border.color: overflow.panel.accent
            border.width: 2
        }
    }
}
