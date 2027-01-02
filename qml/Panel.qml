// SPDX-License-Identifier: MIT
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "Presentation.js" as Presentation
import QtQuick.Window

Window {
    id: panelWindow
    required property var panelController
    required property var desktopStatus
    required property var widgetStore
    required property var sequenceRunner
    required property bool previewWindow
    required property var appearance

    // Each panel owns its popup surfaces. Delegates share these instances.
    readonly property alias calendarMenu: calendarPopup
    readonly property alias calendarView: calendar
    readonly property alias launcherActions: menuActions
    readonly property alias overflowMenu: overflow
    readonly property alias taskActions: taskMenu
    readonly property alias windowChoices: windowPicker
    readonly property alias pinDialog: pinReview
    readonly property alias visibilityMenu: trayVisibility
    readonly property var panelModel: panelWindow.panelController.structure
    visible: false
    color: "transparent"
    flags: Qt.FramelessWindowHint
    readonly property color accent: panelModel.style.accent || panelWindow.appearance.accent
    readonly property bool vertical: panelModel.edge === "left" || panelModel.edge === "right"
    function colorsFor(options) {
        return Presentation.popupColors(panelModel.style, options, accent);
    }
    readonly property var colors: colorsFor({})
    readonly property var trayColors: colorsFor(statusOptions)
    readonly property int panelThickness: panelModel.height || 44
    readonly property int highlightSpan: Presentation.highlightSpan(panelThickness)
    readonly property int itemSize: Math.max(22, Math.min(42, panelThickness - 10))
    readonly property int itemGap: Math.max(3, Math.round(panelThickness * 0.09))

    readonly property alias hoverSurface: windowList
    readonly property var dismissSurface: dismissLayer
    property bool reloadingIcons: false
    property var openFlyout: null
    readonly property alias hintSurface: hintWindow
    property var collapsed: panelWindow.desktopStatus.collapsed
    NotificationBanners {
        backend: panelWindow.desktopStatus
        controller: panelWindow.panelController
        colors: panelWindow.trayColors
    }
    Window {
        id: hintWindow
        property Item owner
        onOwnerChanged: if (!owner) {
            showHint.stop();
            hide();
        }
        transientParent: null
        objectName: "akpt-hint"
        flags: Qt.Tool | Qt.FramelessWindowHint | Qt.WindowTransparentForInput | Qt.WindowDoesNotAcceptFocus
        color: "transparent"
        property point origin
        Rectangle {
            objectName: "hintBackground"
            anchors.fill: parent
            radius: 6
            color: panelWindow.trayColors.background
        }
        Label {
            id: hintText
            objectName: "hintText"
            anchors.centerIn: parent
            color: panelWindow.trayColors.text
            textFormat: Text.PlainText
            elide: Text.ElideRight
            width: Math.min(340, implicitWidth)
        }
        Timer {
            id: showHint
            interval: 350
            onTriggered: if (!panelWindow.openFlyout && hintText.text)
                panelWindow.panelController.showFlyout(hintWindow, hintWindow.origin, hintText.width + 22, 34)
        }
    }
    function widgetHint(owner, text) {
        if (!text && hintWindow.owner !== owner)
            return;
        showHint.stop();
        hintWindow.hide();
        hintWindow.owner = text ? owner : null;
        if (text && !openFlyout) {
            hintText.text = text;
            hintWindow.origin = owner.mapToItem(contentItem, 0, 0);
            showHint.restart();
        }
    }
    Timer {
        id: quitHintTimeout
        interval: 3500
        onTriggered: panelWindow.widgetHint(desktopButton, "")
    }
    function reviewSequence(source, sequence) {
        if (panelWindow.previewWindow || !panelWindow.sequenceRunner.prepare(sequence))
            return;
        const anchor = widgetPopup.visible ? widgetPopup.origin : source.mapToItem(contentItem, 0, 0);
        (reviewScroll.contentItem as Flickable).contentY = 0;
        sequenceReview.openAt(anchor, 410, Math.min(480, 152 + panelWindow.sequenceRunner.review.length * 52));
    }
    PanelFlyout {
        panel: panelWindow
        id: sequenceReview
        onRetreatingChanged: if (retreating) panelWindow.sequenceRunner.cancel()
        objectName: "akpt-sequence"
        onVisibleChanged: if (!visible)
            panelWindow.sequenceRunner.cancel()
        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 16
            spacing: 9
            Label {
                text: "Action sequence"
                font.pixelSize: 18
                font.bold: true
                color: sequenceReview.colors.text
            }
            Label {
                text: panelWindow.sequenceRunner.status
                color: sequenceReview.colors.muted
            }
            ScrollView {
                id: reviewScroll
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                contentWidth: availableWidth
                Column {
                    width: reviewScroll.availableWidth
                    spacing: 8
                    Repeater {
                        model: panelWindow.sequenceRunner.review
                        Label {
                            required property int index
                            required property string modelData
                            width: parent.width
                            textFormat: Text.PlainText
                            text: (index + 1) + ".  " + modelData
                            color: sequenceReview.colors.text
                            wrapMode: Text.Wrap
                        }
                    }
                }
            }
            RowLayout {
                Layout.alignment: Qt.AlignRight
                StudioButton {
                    text: panelWindow.sequenceRunner.ready || panelWindow.sequenceRunner.running ? "Cancel" : "Close"
                    onClicked: sequenceReview.dismiss()
                }
                StudioButton {
                    objectName: "approveSequence"
                    visible: panelWindow.sequenceRunner.ready
                    text: "Run once"
                    primary: true
                    onClicked: panelWindow.sequenceRunner.runOnce()
                }
            }
        }
    }
    readonly property var sessionBackend: panelWindow.previewWindow ? null : panelWindow.desktopStatus
    function showWidgetPopup(source, definition) {
        if (panelWindow.previewWindow) return;
        widgetPopup.origin = source.mapToItem(contentItem, 0, 0);
        popupWidget.open(definition);
        widgetPopup.openAt(widgetPopup.origin, 360, 420);
    }
    property var departingFlyout: null
    readonly property bool menuVisible: !!openFlyout || !!departingFlyout?.visible
    onMenuVisibleChanged: panelController.setMenuVisible(menuVisible)
    function releaseFlyout(target) {
        if (!target || openFlyout !== target) return;
        departingFlyout = target.visible ? target : null;
        dismissLayer.hide();
        openFlyout = null;
        clearDismissLayer.restart();
    }
    function displayFlyout(target, point, w, h) {
        // Finish an interrupted exit before reusing a surface or switching menus.
        if (departingFlyout) {
            if (departingFlyout === target && target.visible)
                target.reopen();
            else
                departingFlyout.hide();
            departingFlyout = null;
        }
        windowList.delay.cancel();
        windowList.hide();
        hintWindow.hide();
        showHint.stop();
        if (openFlyout && openFlyout !== target)
            openFlyout.hide();
        clearDismissLayer.stop();
        if (!dismissLayer)
            dismissLayer = dismissComponent.createObject(panelWindow);
        if (!openFlyout)
            panelWindow.panelController.prepareDismissLayer(dismissLayer);
        openFlyout = target;
        panelWindow.panelController.showFlyout(target, point, w, h);
    }
    // Release the full-output Wayland backing store once popup switching settles.
    property var dismissLayer: null
    Timer {
        id: clearDismissLayer
        interval: 900
        onTriggered: if (panelWindow.dismissLayer && !panelWindow.openFlyout) {
            panelWindow.dismissLayer.destroy();
            panelWindow.dismissLayer = null;
        }
    }
    Component {
        id: dismissComponent
        Window {
            transientParent: null
            objectName: "dismissLayer"
            visible: false
            flags: Qt.FramelessWindowHint | Qt.WindowDoesNotAcceptFocus
            color: "transparent"
            MouseArea {
                objectName: "dismissArea"
                anchors.fill: parent
                acceptedButtons: Qt.AllButtons
                onPressed: panelWindow.openFlyout?.dismiss()
            }
        }
    }
    Connections {
        target: panelWindow.openFlyout
        function onVisibleChanged() {
            if (!panelWindow.openFlyout?.visible) {
                panelWindow.releaseFlyout(panelWindow.openFlyout);
            }
        }
    }
    function showApplicationMenu(anchorItem) {
        if (openFlyout === applicationMenu) {
            applicationMenu.dismiss();
            return;
        }
        applicationMenu.sourceId = anchorItem.element?.id || "";
        launcher.reset();
        displayFlyout(applicationMenu, anchorItem.mapToItem(panelWindow.contentItem, 0, 0), launcher.implicitWidth, launcher.implicitHeight);
        launcher.reset();
    }

    Rectangle {
        anchors.fill: parent
        visible: !panelWindow.panelModel.style.distributed
        PanelArtwork { inputRoot: parent.parent; style: panelWindow.panelModel.style }
        color: panelWindow.panelModel.style.background
        PanelGlass { id: glass; base: panelWindow.panelModel.style.background; verticalPanel: panelWindow.vertical }
        gradient: panelWindow.panelModel.style.glass ? glass : null
        border.color: panelWindow.panelModel.style.borderColor
        border.width: panelWindow.panelModel.style.borderWidth
        radius: panelWindow.panelController.docked ? 0 : panelWindow.panelModel.style.radius >= 0 ? panelWindow.panelModel.style.radius : panelWindow.panelModel.floatingMargin > 0 ? Math.min(14, panelWindow.panelThickness / 3) : 0
    }

    MouseArea {
        anchors.fill: parent
        acceptedButtons: Qt.RightButton
        onClicked: mouse => {
            runtimeMenu.openAt(Qt.point(mouse.x, mouse.y), 268, 118);
        }
    }

    HoverHandler {
        id: panelHover
    }
    readonly property bool interacting: panelHover.hovered || windowList.visible || trayPopup.visible || applicationMenu.visible || taskMenu.visible || !!openFlyout || overflow.visible || runtimeMenu.visible || applicationActionMenu.visible
    onInteractingChanged: panelWindow.panelController.setHovered(interacting)
    Connections {
        target: panelWindow.panelController
        function onBackgroundQuitResult(error: string) {
            if (error && !panelWindow.openFlyout) {
                panelWindow.widgetHint(desktopButton, error);
                quitHintTimeout.restart();
            }
        }
        function onIconThemeChanged() {
            panelWindow.reloadingIcons = true;
            Qt.callLater(() => panelWindow.reloadingIcons = false);
        }
        function onMenuRequested() {
            panelWindow.showApplicationMenu(panelWindow.contentItem);
        }
        function onStructureChanged() {
            widgetPopup.dismiss();
            contents.remeasure();
        }
    }

    readonly property var statusOptions: panelModel.elements.find(e => e.type === "tray")?.options || ({})
    readonly property int desktopExtent: Presentation.desktopExtent(panelThickness)
    readonly property bool desktopEnabled: panelModel.elements.some(e => e.type === "tray" && e.options.desktop !== false)
    ToolButton {
        id: desktopButton
        objectName: "showDesktop"
        hoverEnabled: true
        readonly property real light: Presentation.statusBrightness(panelWindow.statusOptions, hovered)
        visible: panelWindow.desktopEnabled
        enabled: panelWindow.panelController.nativeTasksAvailable && !panelWindow.previewWindow
        Accessible.name: panelWindow.panelController.showingDesktop ? "Restore windows" : "Show desktop"
        width: panelWindow.vertical ? parent.width : panelWindow.desktopExtent
        height: panelWindow.vertical ? panelWindow.desktopExtent : parent.height
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        onClicked: panelWindow.panelController.toggleDesktop()
        background: Rectangle {
            anchors.centerIn: parent
            width: panelWindow.vertical ? panelWindow.highlightSpan : parent.width - 2 * Presentation.endInset
            height: panelWindow.vertical ? parent.height - 2 * Presentation.endInset : panelWindow.highlightSpan
            radius: Presentation.statusRadius(panelWindow.statusOptions)
            color: Presentation.statusHoverColor(panelWindow.statusOptions, desktopButton.hovered, desktopButton.down, desktopButton.visualFocus)
        }
        contentItem: Item {
            Rectangle {
                anchors.centerIn: parent
                width: Presentation.desktopDiameter(panelWindow.panelThickness)
                height: width
                radius: width / 2
                border.color: Qt.tint("#edf2f4", Qt.alpha("white", desktopButton.light))
                border.width: Math.max(2, Math.round(width / 8)) + desktopButton.light
                color: panelWindow.panelController.showingDesktop ? panelWindow.accent : "transparent"
            }
        }
    }

    PanelRegions {
        id: contents
        panel: panelWindow
        showDesktopButton: desktopButton.visible
    }

    PanelFlyout {
        panel: panelWindow
        id: trayPopup
        colors: panelWindow.trayColors
        objectName: "akpt-tray-menu"
        property point anchor
        onVisibleChanged: if (!visible)
            panelWindow.panelController.trayMenu.clear()
        Connections {
            target: panelWindow.panelController.trayMenu
            function onReady() {
                trayPopup.openAt(trayPopup.anchor, 300, Math.max(45, Math.min(500, trayList.contentHeight + 12)));
                trayList.forceActiveFocus();
            }
            function onDismissed() {
                trayPopup.dismiss();
            }
            function onFailed() {
                trayPopup.dismiss();
            }
        }
        ListView {
            id: trayList
            anchors.fill: parent
            anchors.margins: 6
            clip: true
            model: panelWindow.panelController.trayMenu.items
            header: ActionRow {
                rowColors: trayPopup.colors
                width: trayList.width
                height: visible ? implicitHeight : 0
                visible: panelWindow.panelController.trayMenu.canGoBack
                text: "‹ Back"
                onClicked: panelWindow.panelController.trayMenu.back()
            }
            Keys.onLeftPressed: panelWindow.panelController.trayMenu.back()
            Keys.onReturnPressed: panelWindow.panelController.selectTrayAction(currentIndex)
            delegate: ActionRow {
                rowColors: trayPopup.colors
                id: trayAction
                required property int index
                required property var modelData
                width: trayList.width
                height: modelData.separator ? 8 : 36
                enabled: modelData.enabled && !modelData.separator
                highlighted: ListView.isCurrentItem
                icon.color: "transparent"
                icon.name: modelData.icon
                text: (modelData.checked ? "✓ " : "") + modelData.text + (modelData.quit ? " · Force after 3s" : modelData.submenu ? "  ›" : "")
                MenuSeparator {
                    anchors.centerIn: parent
                    width: parent.width
                    visible: trayAction.modelData.separator
                }
                onClicked: panelWindow.panelController.selectTrayAction(index)
            }
            ScrollBar.vertical: ScrollBar {}
        }
    }

    MenuSurface {
        panel: panelWindow
        id: applicationMenu
        objectName: "akpt-launcher"
        transientParent: null
        flags: Qt.Tool | Qt.FramelessWindowHint
        color: "transparent"
        visible: false
        keepOpen: applicationActionMenu.visible

        readonly property rect avatarInput: launcher.avatarInput
        readonly property bool powerOpen: launcher.powerOpen
        function closePower() { launcher.closePower(); }
        readonly property rect menuInput: Qt.rect(launcher.leftPad, launcher.topPad,
            Math.max(1, width - launcher.leftPad - launcher.rightPad),
            Math.max(1, height - launcher.topPad - launcher.bottomPad))
        property string sourceId: ""
        LauncherView {
            store: panelWindow.widgetStore
            id: launcher
            colors: panelWindow.colorsFor(options)
            onDismiss: applicationMenu.dismiss()
            onOpenUsers: {
                if (panelWindow.previewWindow) return;
                if (panelWindow.panelController.openSettings("users")) applicationMenu.dismiss();
                else failure = "Could not open Users settings";
            }
            actionHost: panelWindow.previewWindow ? null : panelWindow
            anchors.fill: parent
            applications: panelWindow.reloadingIcons ? [] : panelWindow.panelController.applications
            onConfigure: {
                applicationMenu.dismiss();
                panelWindow.panelController.openStudio(applicationMenu.sourceId || panelWindow.panelModel.elements.find(e => e.type === "menu")?.id || "");
            }
            categories: panelWindow.panelController.applicationCategories
            pins: panelWindow.panelController.panel.launchers
            provider: panelWindow.panelController
            revision: panelWindow.panelController.widgetRevision
            options: Presentation.menuOptions(panelWindow.panelModel.elements.find(e => e.type === "menu" && (!applicationMenu.sourceId || applicationMenu.sourceId === e.id))?.options)
            accent: colors.primary

            onActivate: id => {
                if (!panelWindow.previewWindow && panelWindow.panelController.launchApplication(id))
                    applicationMenu.dismiss();
                else
                    failure = "Could not launch " + id;
            }
            onContext: (app, x, y) => {
                if (panelWindow.previewWindow)
                    return;
                applicationActionMenu.application = app;
                applicationActionMenu.popup(x, y);
            }
        }
    }

    Menu {
        id: applicationActionMenu
        parent: applicationMenu.contentItem
        popupType: Popup.Item
        padding: 6
        palette.windowText: launcher.colors.text
        palette.text: launcher.colors.text
        palette.buttonText: launcher.colors.text
        palette.highlight: launcher.colors.tertiary
        palette.highlightedText: "#ffffff"
        background: Rectangle {
            color: launcher.colors.background
            radius: 10
            border.color: launcher.colors.border
        }
        property var application: ({
                "actions": []
            })
        MenuItem {
            text: "Launch"
            onTriggered: {
                panelWindow.panelController.launchApplication(applicationActionMenu.application.id);
                applicationMenu.dismiss();
            }
        }
        MenuItem {
            text: "Pin to Another KDE Plasma Taskbar"
            onTriggered: panelWindow.panelController.pinApplication(applicationActionMenu.application.id)
        }
        MenuSeparator {
            visible: applicationActionMenu.application.actions && applicationActionMenu.application.actions.length > 0
        }
        Instantiator {
            model: applicationActionMenu.application.actions || []
            delegate: MenuItem {
                required property var modelData
                text: modelData.name
                icon.color: "transparent"
                icon.name: modelData.iconSource ? "" : modelData.iconName
                icon.source: modelData.iconSource || ""
                onTriggered: {
                    panelWindow.panelController.launchApplicationAction(applicationActionMenu.application.id, modelData.id);
                    applicationMenu.dismiss();
                }
            }
            onObjectAdded: (index, object) => applicationActionMenu.insertItem(index + 3, object)
            onObjectRemoved: (index, object) => applicationActionMenu.removeItem(object)
        }
    }

    WindowPreviews {
        id: windowList
        panel: panelWindow
    }
    PanelFlyout {
        panel: panelWindow
        id: windowPicker
        objectName: "akpt-window-picker"
        property string taskKey: ""
        readonly property var windows: visible ? panelWindow.panelController.tasks.find(t => t.taskKey === taskKey)?.windows || [] : []
        onWindowsChanged: if (visible && !windows.length) dismiss()
        function display(button) {
            colors = panelWindow.colorsFor(button.options);
            taskKey = button.modelData.taskKey;
            openAt(button.mapToItem(panelWindow.contentItem, 0, 0), 340, 14 + 36 * Math.min(9, button.count));
            pickerList.forceActiveFocus();
        }
        ListView {
            id: pickerList
            anchors.fill: parent
            anchors.margins: 7
            clip: true
            model: windowPicker.windows
            ScrollBar.vertical: ScrollBar {}
            Keys.onReturnPressed: (currentItem as ActionRow)?.click()
            delegate: ActionRow {
                rowColors: windowPicker.colors
                required property var modelData
                width: pickerList.width
                text: modelData.title
                highlighted: ListView.isCurrentItem
                onClicked: {
                    const row = modelData.row;
                    windowPicker.dismiss();
                    panelWindow.panelController.activateTask(row);
                }
            }
        }
    }
    TaskContextMenu {
        id: taskMenu
        panel: panelWindow
    }
    PanelFlyout {
        panel: panelWindow
        id: pinReview
        objectName: "akpt-pin-window"
        property var entry: ({})
        property var shortcut: ({})
        function showFor(task, proposal, point) {
            entry = task;
            shortcut = proposal;
            pinError.text = "";
            openAt(point, 416, 260);
        }
        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 16
            spacing: 10
            RowLayout {
                Image {
                    visible: !!pinReview.entry.iconSource
                    source: pinReview.entry.iconSource || ""
                    Layout.preferredWidth: 32
                    Layout.preferredHeight: 32
                    fillMode: Image.PreserveAspectFit
                }
                Label {
                    Layout.fillWidth: true
                    text: "Pin " + (pinReview.shortcut.name || "") + "?"
                    textFormat: Text.PlainText
                    elide: Text.ElideMiddle
                    color: pinReview.colors.text
                    font.pixelSize: 17
                    font.bold: true
                }
            }
            ScrollView {
                Layout.fillWidth: true
                Layout.fillHeight: true
                contentWidth: availableWidth
                clip: true
                Label {
                    width: parent.width
                    text: pinReview.shortcut.file || ""
                    textFormat: Text.PlainText
                    wrapMode: Text.WrapAnywhere
                    color: pinReview.colors.muted
                }
            }
            Label {
                id: pinError
                visible: !!text
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                color: "#ffba98"
            }
            Label {
                visible: !pinError.visible
                Layout.fillWidth: true
                text: "AKPT will open this executable directly, without launcher arguments. Only pin a program you trust."
                wrapMode: Text.Wrap
                color: pinReview.colors.muted
            }
            RowLayout {
                Layout.fillWidth: true
                StudioButton {
                    text: "Custom shortcut…"
                    onClicked: {
                        panelWindow.panelController.addShortcut(pinReview.entry.appId);
                        pinReview.dismiss();
                    }
                }
                Item { Layout.fillWidth: true }
                StudioButton { text: "Cancel"; onClicked: pinReview.dismiss() }
                StudioButton {
                    objectName: "confirmWindowPin"
                    text: "Pin"
                    primary: true
                    onClicked: {
                        pinError.text = panelWindow.panelController.pinWindow(pinReview.entry.row, pinReview.shortcut);
                        if (!pinError.text)
                            pinReview.dismiss();
                    }
                }
            }
        }
    }

    PanelFlyout {
        panel: panelWindow
        id: widgetPopup
        objectName: "akpt-widget"
        property point origin
        onVisibleChanged: if (!visible)
            popupWidget.pages = [];
        Connections {
            target: panelWindow.widgetStore
            function onFilesChanged() {
                widgetPopup.dismiss();
            }
        }
        MenuStack {
            store: panelWindow.widgetStore
            id: popupWidget
            colors: widgetPopup.colors
            anchors.fill: parent
            host: panelWindow
            provider: panelWindow.panelController
            applications: panelWindow.panelController.applications
            revision: panelWindow.panelController.widgetRevision
            accent: panelWindow.accent
            onDismiss: widgetPopup.dismiss()
        }
    }
    PanelFlyout {
        panel: panelWindow
        id: calendarPopup
        objectName: "akpt-calendar"
        CalendarView {
            id: calendar
            colors: calendarPopup.colors
            anchors.fill: parent
        }
    }
    PanelFlyout {
        panel: panelWindow
        id: menuActions
        colors: launcher.colors
        objectName: "akpt-menu-options"
        property string menuId: ""
        function display(button) {
            menuId = button.element.id;
            openAt(button.mapToItem(panelWindow.contentItem, 0, 0), 276, 46);
        }
        ActionRow {
            rowColors: menuActions.colors
            anchors.centerIn: parent
            width: parent.width - 10
            text: "Application menu options…"
            onClicked: {
                menuActions.dismiss();
                panelWindow.panelController.openStudio(menuActions.menuId);
            }
        }
    }
    PanelFlyout {
        panel: panelWindow
        id: runtimeMenu
        objectName: "akpt-panel-actions"
        Column {
            anchors.fill: parent
            anchors.margins: 5
            ActionRow {
                rowColors: runtimeMenu.colors
                text: "Open Panel Studio…"
                onClicked: {
                    runtimeMenu.dismiss();
                    panelWindow.panelController.openStudio("");
                }
            }
            ActionRow {
                rowColors: runtimeMenu.colors
                text: "Open applications"
                onClicked: {
                    runtimeMenu.dismiss();
                    panelWindow.showApplicationMenu(panelWindow.contentItem);
                }
            }
            ActionRow {
                rowColors: runtimeMenu.colors
                text: "Add custom application…"
                onClicked: {
                    runtimeMenu.dismiss();
                    panelWindow.panelController.addShortcut("");
                }
            }
        }
    }

    Connections {
        target: panelWindow.desktopStatus
        function onClipboardUnavailable() {
            panelWindow.widgetHint(panelWindow.contentItem, "KDE clipboard history is unavailable");
            clipboardHintTimeout.restart();
        }
    }
    Timer {
        id: clipboardHintTimeout
        interval: 3000
        onTriggered: panelWindow.widgetHint(panelWindow.contentItem, "")
    }
    function statusAction(entry, gesture, globalPoint, anchor, delta, options, inMenu = false) {
        const header = options?.header || {};
        if (panelWindow.previewWindow)
            return;
        if (gesture === "collapse") {
            panelWindow.desktopStatus.collapse(entry.identity || entry.key, true);
            return;
        }
        if (entry.system) {
            if (entry.key === "clipboard") {
                if (gesture === "activate") {
                    showHint.stop();
                    hintWindow.hide();
                    panelWindow.desktopStatus.showClipboardHistory();
                }
                return;
            }
            if (entry.key === "notifications" && gesture !== "scroll") {
                notificationPopup.colors = panelWindow.colorsFor(options);
                drawer.header = header;
                notificationPopup.sidebar = options?.notificationView !== "popover";
                notificationPopup.openAt(anchor, 416, notificationPopup.sidebar ? panelWindow.screen.height : 380);
                drawer.reset();
                return;
            }
            if (entry.key === "sound" && ["secondary", "scroll"].includes(gesture))
                panelWindow.panelController.changeVolume(gesture === "secondary" ? 0 : delta);
            else if (gesture !== "scroll") {
                systemPopup.colors = panelWindow.colorsFor(options);
                statusView.header = header;
                statusView.section = entry.key;
                statusView.title = entry.title;
                statusView.confirmHotspot = false;
                panelWindow.desktopStatus.view(entry.key);
                const heights = {power: 195, brightness: 175, bluetooth: 175, network: 526};
                systemPopup.openAt(anchor, 440, (heights[entry.key] || 464) + statusView.extraHeight);
            }
            return;
        }
        if (gesture === "context" && entry.key.startsWith("background:")) {
            backgroundMenu.display(entry, anchor, options, inMenu);
            return;
        }
        if (gesture === "showWindow") {
            panelWindow.panelController.showTrayWindow(entry.key, globalPoint.x, globalPoint.y);
            return;
        }
        if (gesture === "context" || (entry.isMenu && gesture === "activate")) {
            trayPopup.anchor = anchor;
            panelWindow.panelController.contextTrayItem(entry.key, globalPoint.x, globalPoint.y);
        } else if (gesture === "secondary")
            panelWindow.panelController.secondaryActivateTrayItem(entry.key, globalPoint.x, globalPoint.y);
        else if (gesture === "scroll")
            panelWindow.panelController.scrollTrayItem(entry.key, delta, "vertical");
        else
            panelWindow.panelController.activateTrayItem(entry.key, globalPoint.x, globalPoint.y);
    }

    BackgroundAppMenu {
        id: backgroundMenu
        panel: panelWindow
    }
    PanelFlyout {
        panel: panelWindow
        id: notificationPopup
        colors: panelWindow.trayColors
        property bool sidebar: true
        objectName: sidebar ? "akpt-notifications" : "akpt-notification-popup"
        NotificationDrawer {
            id: drawer
            colors: notificationPopup.colors
            onEditingCapture: notificationPopup.dismiss()
            anchors.fill: parent
            backend: panelWindow.desktopStatus
            onSettings: {
                notificationPopup.dismiss();
                panelWindow.panelController.openSettings("notifications");
            }
        }
    }

    PanelFlyout {
        panel: panelWindow
        id: systemPopup
        colors: panelWindow.trayColors
        objectName: "akpt-system"
        onVisibleChanged: if (!visible) {
            statusView.cancelJoin();
            panelWindow.desktopStatus.view("");
        }
        StatusView {
            id: statusView
            colors: systemPopup.colors
            anchors.fill: parent
            section: ""
            title: ""
            accent: colors.primary
            backend: panelWindow.desktopStatus
            battery: {
                const tick = panelWindow.panelController.widgetRevision;
                return panelWindow.panelController.widgetInfo("battery");
            }
            onSettings: {
                systemPopup.dismiss();
                panelWindow.panelController.openSettings(section);
            }
        }
    }
    PanelFlyout {
        panel: panelWindow
        id: trayVisibility
        colors: panelWindow.trayColors
        objectName: "akpt-tray-visibility"
        property var sourceStrip: null
        function display(source, anchor) {
            sourceStrip = source;
            colors = panelWindow.colorsFor(source.options);
            openAt(anchor, 460, Math.min(480, 104 + 42 * source.choices.length));
        }
        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 14
            spacing: 8
            Label { text: "Tray icons"; font.pixelSize: 16; font.bold: true; color: trayVisibility.colors.text }
            Label {
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                color: trayVisibility.colors.muted
                text: "Menu keeps the icon under the tray arrow. Hide removes it from both places without closing the app."
            }
            ListView {
                id: appChoices
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                model: trayVisibility.visible ? trayVisibility.sourceStrip?.choices ?? [] : []
                ScrollBar.vertical: ScrollBar {}
                delegate: RowLayout {
                    id: choice
                    required property var modelData
                    readonly property var strip: trayVisibility.sourceStrip
                    readonly property string itemId: strip.identity(modelData)
                    readonly property string visibilityId: strip.visibilityKey(modelData)
                    readonly property string label: modelData.title || itemId
                    readonly property string placement: panelWindow.desktopStatus.excluded.includes(visibilityId) ? "Hide" :
                        strip.shown.some(item => item.key === modelData.key) ? "Panel" : "Menu"
                    width: appChoices.width - 10
                    height: 42
                    spacing: 5
                    TrayIcon {
                        strip: choice.strip
                        modelData: choice.modelData
                        Layout.preferredWidth: 28
                        focusPolicy: Qt.NoFocus
                        background: null
                    }
                    Label {
                        Layout.fillWidth: true
                        text: choice.label
                        textFormat: Text.PlainText
                        elide: Text.ElideRight
                        color: trayVisibility.colors.text
                        ToolTip.text: text
                        ToolTip.visible: truncated && nameHover.hovered
                        HoverHandler { id: nameHover }
                    }
                    Repeater {
                        model: ["Panel", "Menu", "Hide"]
                        StudioButton {
                            required property string modelData
                            objectName: "place:" + choice.itemId + ":" + modelData
                            Layout.preferredWidth: 62
                            horizontalPadding: 4
                            text: modelData
                            primary: choice.placement === modelData
                            palette.highlightedText: trayVisibility.colors.selectedText
                            Accessible.name: choice.label + " · " + modelData
                            Accessible.checked: primary
                            onClicked: {
                                if (modelData === "Panel") choice.strip.folded = false;
                                panelWindow.desktopStatus.setTrayPlacement(choice.itemId, choice.visibilityId, modelData);
                            }
                        }
                    }
                }
            }
        }
    }
    TrayOverflow {
        id: overflow
        panel: panelWindow
    }
}
