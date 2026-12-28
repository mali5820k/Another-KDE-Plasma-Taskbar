// SPDX-License-Identifier: MIT
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Window

Window {
    id: panelWindow
    readonly property var panelModel: panelController.panel
    visible: false
    color: "transparent"
    flags: Qt.FramelessWindowHint
    readonly property color accent: panelModel.style.accent || appearance.accent
    readonly property bool vertical: panelModel.edge === "left" || panelModel.edge === "right"
    readonly property int panelThickness: panelModel.height || 44
    readonly property int itemSize: Math.max(22, Math.min(42, panelThickness - 10))
    readonly property int itemGap: Math.max(3, Math.round(panelThickness * 0.09))

    function showApplicationMenu(anchorItem) {
        if (applicationMenu.visible) { applicationMenu.hide(); return }
        applicationSearch.clear()
        applicationMenu.updateFilter()
        panelController.showFlyout(applicationMenu, anchorItem.mapToItem(panelWindow.contentItem, 0, 0))
        applicationSearch.forceActiveFocus()
    }

    Rectangle {
        anchors.fill: parent
        color: panelModel.style.background
        border.color: "#686f80"
        border.width: 1
        radius: panelModel.style.radius >= 0 ? panelModel.style.radius : panelModel.floatingMargin > 0 ? Math.min(14, panelThickness / 3) : 0
    }

    MouseArea {
        anchors.fill: parent
        acceptedButtons: Qt.RightButton
        onClicked: mouse => {
            runtimeMenu.x = mouse.x
            runtimeMenu.y = mouse.y
            runtimeMenu.open()
        }
    }

    HoverHandler {
        id: panelHover
    }
    readonly property bool interacting: panelHover.hovered || trayPopup.visible || applicationMenu.visible || taskMenu.visible
                                         || runtimeMenu.visible || applicationActionMenu.visible
    onInteractingChanged: panelController.setHovered(interacting)
    Connections {
        target: panelController
        function onMenuRequested() { panelWindow.showApplicationMenu(panelWindow.contentItem) }
        function onPanelChanged() { contents.remeasure() }
    }

    Item {
        id: contents
        z: 2
        anchors.fill: parent
        anchors.margins: Math.max(3, Math.round(panelThickness * 0.10))
        clip: true

        function regionElements(regionId) {
            return panelModel.elements.filter(element => element.regionId === regionId)
        }

        function remeasure() { measureTimer.restart() }

        Timer {
            id: measureTimer
            interval: 0
            onTriggered: {
                var extent = contents.anchors.margins * 2
                for (var i = 0; i < regionRepeater.count; ++i) {
                    var item = regionRepeater.itemAt(i)
                    if (item && item.modelData.end > item.modelData.start) extent = Math.max(extent, contents.anchors.margins * 2 + item.usedExtent * 10000 / (item.modelData.end - item.modelData.start))
                }
                panelController.updateContentExtent(Math.ceil(extent))
            }
        }

        Repeater {
            id: regionRepeater
            model: panelModel.regions
            delegate: Flickable {
                id: regionItem
                contentWidth: panelWindow.vertical ? width : Math.max(width, usedExtent)
                contentHeight: panelWindow.vertical ? Math.max(height, usedExtent) : height
                boundsBehavior: Flickable.StopAtBounds
                ScrollBar.horizontal: ScrollBar { policy: regionItem.contentWidth > regionItem.width ? ScrollBar.AlwaysOn : ScrollBar.AlwaysOff }
                ScrollBar.vertical: ScrollBar { policy: regionItem.contentHeight > regionItem.height ? ScrollBar.AlwaysOn : ScrollBar.AlwaysOff }
                required property var modelData
                function gap(repeater, available) {
                    if (modelData.alignment !== "stretch" || repeater.count < 2 || panelModel.lengthMode === "fit")
                        return panelWindow.itemGap
                    let sum = 0
                    for (let i=0; i<repeater.count; ++i) {
                        const item=repeater.itemAt(i)
                        if (item) sum += panelWindow.vertical ? item.implicitHeight : item.implicitWidth
                    }
                    return Math.max(panelWindow.itemGap, (available-sum)/(repeater.count-1))
                }
                readonly property real usedExtent: panelWindow.vertical ? verticalItems.implicitHeight : horizontalItems.implicitWidth
                onUsedExtentChanged: contents.remeasure()
                Component.onCompleted: contents.remeasure()
                x: panelWindow.vertical ? 0 : contents.width * modelData.start / 10000
                y: panelWindow.vertical ? contents.height * modelData.start / 10000 : 0
                width: panelWindow.vertical ? contents.width : contents.width * (modelData.end - modelData.start) / 10000
                height: panelWindow.vertical ? contents.height * (modelData.end - modelData.start) / 10000 : contents.height
                clip: true

                Row {
                    id: horizontalItems
                    visible: !panelWindow.vertical
                    spacing: regionItem.gap(horizontalRepeater, regionItem.width)
                    anchors.verticalCenter: parent.verticalCenter
                    x: modelData.alignment === "end" ? Math.max(0, parent.width - width)
                       : modelData.alignment === "center" ? Math.max(0, (parent.width - width) / 2) : 0
                    Repeater {
                        id: horizontalRepeater
                        model: !panelWindow.vertical ? contents.regionElements(regionItem.modelData.id) : []
                        delegate: ElementDelegate { vertical: false }
                    }
                }

                Column {
                    id: verticalItems
                    visible: panelWindow.vertical
                    spacing: regionItem.gap(verticalRepeater, regionItem.height)
                    anchors.horizontalCenter: parent.horizontalCenter
                    y: modelData.alignment === "end" ? Math.max(0, parent.height - height)
                       : modelData.alignment === "center" ? Math.max(0, (parent.height - height) / 2) : 0
                    Repeater {
                        id: verticalRepeater
                        model: panelWindow.vertical ? contents.regionElements(regionItem.modelData.id) : []
                        delegate: ElementDelegate { vertical: true }
                    }
                }
            }
        }
    }

    component ElementDelegate: Item {
        id: elementRoot
        objectName: "element:" + element.id
        required property var modelData
        readonly property var element: modelData
        required property bool vertical
        readonly property bool isTasks: element.type === "launchers"
        readonly property bool isTray: element.type === "tray"
        readonly property bool isSeparator: element.type === "separator"
        readonly property bool isSpacer: element.type === "spacer"
        readonly property bool isWidget: element.type === "widget" || element.type === "clock"
        readonly property string widgetId: element.type === "clock" ? "org.akpt.clock" : (element.plugin || "")
        implicitWidth: vertical ? panelWindow.itemSize : isTasks ? taskItems.implicitWidth
            : isTray ? trayItems.implicitWidth : isSeparator ? 2 : isSpacer ? 14
            : isWidget ? Math.max(1, customWidget.implicitWidth + 8) : panelWindow.itemSize
        implicitHeight: vertical ? (isTasks ? taskItems.implicitHeight : isTray ? trayItems.implicitHeight
            : isSeparator ? 2 : isSpacer ? 14 : isWidget ? customWidget.implicitHeight + 4 : panelWindow.itemSize) : panelWindow.itemSize

        WidgetNode {
            id: customWidget
            anchors.centerIn: parent
            node: {
                const revision = widgetStore.revision
                if (!elementRoot.isWidget) return {}
                return widgetStore.load(elementRoot.widgetId).root || ({"type":"text","text":"Missing widget"})
            }
            scale: elementRoot.vertical ? Math.min(1, parent.width / implicitWidth) : Math.min(1, parent.height / implicitHeight)
            accent: panelWindow.accent
            dataSource: panelController
            revision: panelController.widgetRevision
        }
        Rectangle {
            anchors.fill: parent
            visible: !elementRoot.isWidget && !elementRoot.isTasks && !elementRoot.isTray && !elementRoot.isSpacer
            radius: elementRoot.isSeparator ? 0 : 7
            color: elementRoot.isSeparator ? "#7b8190" : elementRoot.element.type === "menu" ? panelWindow.accent : "#333844"
            border.color: elementRoot.isSeparator ? color : "#596171"
            opacity: elementRoot.isSeparator ? 0.8 : 1
        }

        Label {
            id: widgetLabel
            anchors.centerIn: parent
            visible: !elementRoot.isWidget && !elementRoot.isTasks && !elementRoot.isTray && !elementRoot.isSeparator && !elementRoot.isSpacer
            color: "#f3f5f7"
            font.pixelSize: 16
            text: elementRoot.element.type === "menu" ? "◆" : String(elementRoot.element.label || "?").charAt(0).toUpperCase()
        }

        MouseArea {
            anchors.fill: parent
            visible: elementRoot.element.type === "menu"
            cursorShape: Qt.PointingHandCursor
            onClicked: panelWindow.showApplicationMenu(elementRoot)
        }

        Grid {
            id: taskItems
            visible: elementRoot.isTasks
            width: elementRoot.vertical ? panelWindow.itemSize : implicitWidth
            height: elementRoot.vertical ? implicitHeight : panelWindow.itemSize
            spacing: panelWindow.itemGap
            columns: elementRoot.vertical ? 1 : -1
            rows: elementRoot.vertical ? -1 : 1
            Repeater {
                model: elementRoot.isTasks ? panelController.tasks : []
                delegate: Rectangle {
                    id: taskDelegate
                    objectName: "taskButton"
                    required property var modelData
                    width: panelWindow.itemSize
                    height: panelWindow.itemSize
                    radius: 8
                    color: modelData.active ? panelWindow.accent : taskHover.hovered ? "#485164" : "#343a47"
                    border.color: modelData.minimized ? "#606778" : modelData.active ? "#8fbaff" : "#626b7d"
                    border.width: modelData.active ? 2 : 1
                    ToolButton {
                        anchors.fill: parent
                        palette.buttonText: "#f3f5f7"
                        icon.name: taskDelegate.modelData.iconName
                        text: taskDelegate.modelData.iconName.length ? "" : String(taskDelegate.modelData.name || "?").charAt(0).toUpperCase()
                        display: AbstractButton.TextBesideIcon
                        enabled: taskDelegate.modelData.window || taskDelegate.modelData.newInstance
                        Accessible.name: taskDelegate.modelData.title
                        onClicked: {
                            const task = taskDelegate.modelData
                            if (task.windows.length > 1) { taskMenu.task = task; taskMenu.popup() }
                            else if (task.active && task.minimizable) panelController.toggleTaskMinimized(task.row)
                            else panelController.activateTask(task.row)
                        }
                        onPressAndHold: {
                            taskMenu.task = taskDelegate.modelData
                            taskMenu.popup()
                        }
                    }
                    MouseArea {
                        anchors.fill: parent
                        acceptedButtons: Qt.MiddleButton | Qt.RightButton
                        onClicked: mouse => {
                            if (mouse.button === Qt.MiddleButton) panelController.newTaskInstance(taskDelegate.modelData.row)
                            else { taskMenu.task = taskDelegate.modelData; taskMenu.popup() }
                        }
                    }
                    Rectangle {
                        anchors.bottom: parent.bottom
                        anchors.horizontalCenter: parent.horizontalCenter
                        visible: taskDelegate.modelData.window
                        width: parent.width * 0.50; height: 3; radius: 2
                        color: taskDelegate.modelData.active ? "white" : panelWindow.accent
                    }
                    Label {
                        anchors.right: parent.right
                        visible: taskDelegate.modelData.windows.length > 1
                        text: taskDelegate.modelData.windows.length
                        color: "white"
                        background: Rectangle { radius: 3; color: "#262932" }
                    }
                    ToolTip.visible: taskHover.hovered
                    ToolTip.text: !modelData.window && !modelData.newInstance ? "Unavailable: " + modelData.name : modelData.title
                    HoverHandler { id: taskHover }
                }
            }
        }

        Grid {
            id: trayItems
            visible: elementRoot.isTray
            width: elementRoot.vertical ? panelWindow.itemSize : implicitWidth
            height: elementRoot.vertical ? implicitHeight : panelWindow.itemSize
            spacing: Math.max(2, panelWindow.itemGap - 1)
            columns: elementRoot.vertical ? 1 : -1
            rows: elementRoot.vertical ? -1 : 1
            Repeater {
                model: elementRoot.isTray ? panelController.trayItems : []
                delegate: ToolButton {
                    id: trayDelegate
                    required property var modelData
                    width: panelWindow.itemSize
                    height: panelWindow.itemSize
                    icon.name: modelData.iconName
                    icon.source: modelData.iconSource || ""
                    text: (modelData.iconName.length || (modelData.iconSource || "").length) ? "" : String(modelData.title || "?").charAt(0).toUpperCase()
                    display: AbstractButton.TextBesideIcon
                    ToolTip.visible: hovered
                    ToolTip.text: modelData.title
                    function contextMenu() {
                        const point=mapToGlobal(0,0)
                        trayPopup.anchor=mapToItem(panelWindow.contentItem,0,0)
                        panelController.contextTrayItem(modelData.key,point.x,point.y)
                    }
                    onClicked: {
                        const point=mapToGlobal(0,0)
                        if (modelData.isMenu) contextMenu()
                        else panelController.activateTrayItem(modelData.key,point.x,point.y)
                    }
                    onPressAndHold: contextMenu()
                    MouseArea {
                        anchors.fill: parent
                        acceptedButtons: Qt.MiddleButton | Qt.RightButton
                        onClicked: mouse => {
                            const point=mapToGlobal(mouse.x,mouse.y)
                            if (mouse.button===Qt.MiddleButton)
                                panelController.secondaryActivateTrayItem(trayDelegate.modelData.key,point.x,point.y)
                            else trayDelegate.contextMenu()
                        }
                        onWheel: wheel => panelController.scrollTrayItem(trayDelegate.modelData.key,wheel.angleDelta.y,"vertical")
                    }
                }
            }
        }
    }

    Popup {
        id: trayPopup
        property point anchor
        popupType: Popup.Window
        focus: true
        width: Math.min(300, Screen.width - 20)
        height: Math.min(Screen.height - 40, trayList.contentHeight + padding * 2)
        x: panelModel.edge === "right" ? -width - 4 : panelModel.edge === "left" ? panelWindow.width + 4
           : Math.max(0, Math.min(panelWindow.width - width, anchor.x))
        y: panelModel.edge === "bottom" ? -height - 4 : panelModel.edge === "top" ? panelWindow.height + 4
           : Math.max(0, Math.min(panelWindow.height - height, anchor.y))
        onClosed: panelController.trayMenu.clear()
        Connections {
            target: panelController.trayMenu
            function onReady() { if (!trayPopup.visible) trayPopup.open(); trayList.forceActiveFocus() }
            function onDismissed() { trayPopup.close() }
            function onFailed() { trayPopup.close() }
        }
        contentItem: ListView {
            id: trayList
            clip: true
            model: panelController.trayMenu.items
            header: Button {
                width: trayList.width
                height: visible ? implicitHeight : 0
                visible: panelController.trayMenu.canGoBack
                text: "‹ Back"
                onClicked: panelController.trayMenu.back()
            }
            Keys.onLeftPressed: panelController.trayMenu.back()
            Keys.onReturnPressed: panelController.trayMenu.select(currentIndex)
            delegate: ItemDelegate {
                required property int index
                required property var modelData
                width: trayList.width
                height: modelData.separator ? 8 : implicitHeight
                enabled: modelData.enabled && !modelData.separator
                highlighted: ListView.isCurrentItem
                icon.name: modelData.icon
                text: (modelData.checked ? "✓ " : "") + modelData.text + (modelData.submenu ? "  ›" : "")
                MenuSeparator { anchors.centerIn: parent; width: parent.width; visible: modelData.separator }
                onClicked: panelController.trayMenu.select(index)
            }
            ScrollBar.vertical: ScrollBar {}
        }
    }

    Window {
        id: applicationMenu
        transientParent: panelWindow
        flags: Qt.Tool | Qt.FramelessWindowHint
        color: "transparent"
        visible: false
        onActiveChanged: if (!active && !applicationActionMenu.visible) hide()
        Shortcut { sequence: "Escape"; onActivated: applicationMenu.hide() }
        Rectangle { anchors.fill: parent; color: "#f2252933"; border.color: "#6d7586"; radius: 14 }
        property var filteredApplications: []
        property string selectedCategory: ""
        function categoryLabel(category) {
            const labels = {"AudioVideo":"Audio & Video","Development":"Development","Education":"Education","HealthFitness":"Health & Fitness","Game":"Games","Graphics":"Graphics","Network":"Internet","Office":"Office","Science":"Science","Settings":"Settings","System":"System","Utility":"Utilities"}
            return labels[category] || category
        }
        property string failure: ""
        function launch(id) {
            if (panelController.launchApplication(id)) hide()
            else failure = "Could not launch " + id
        }
        function updateFilter() {
            failure = ""
            const needle = applicationSearch.text.trim().toLowerCase()
            filteredApplications = panelController.applications.filter(app => {
                const categoryMatch = !selectedCategory || app.categories.includes(selectedCategory)
                const haystack = [app.name, app.genericName].concat(app.keywords || []).concat(app.categories || []).join(" ").toLowerCase()
                return categoryMatch && (!needle || haystack.includes(needle))
            })
        }
        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 12
            spacing: 10
            RowLayout {
                Label { text: "Applications"; color: "#f4f6f8"; font.pixelSize: 22; font.bold: true; Layout.fillWidth: true }
                ToolButton { text: "×"; Accessible.name: "Close menu"; onClicked: applicationMenu.hide() }
            }
            TextField {
                id: applicationSearch
                Layout.fillWidth: true
                placeholderText: "Search applications"
                onTextChanged: applicationMenu.updateFilter()
                Keys.onDownPressed: { applicationList.currentIndex = 0; applicationList.forceActiveFocus() }
                onAccepted: if (applicationList.count) applicationMenu.launch(applicationMenu.filteredApplications[0].id)
            }
            ComboBox {
                id: categoryPicker
                Layout.fillWidth: true
                model: [""].concat(panelController.applicationCategories)
                textRole: ""
                delegate: ItemDelegate { required property var modelData; width: categoryPicker.width; text: modelData.length ? applicationMenu.categoryLabel(modelData) : "All applications" }
                contentItem: Label { leftPadding: 10; verticalAlignment: Text.AlignVCenter; text: categoryPicker.currentText.length ? applicationMenu.categoryLabel(categoryPicker.currentText) : "All applications"; color: "#f4f6f8" }
                onCurrentTextChanged: { applicationMenu.selectedCategory = currentText || ""; applicationMenu.updateFilter() }
            }
            ListView {
                id: applicationList
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                spacing: 3
                model: applicationMenu.filteredApplications
                Keys.onReturnPressed: if (currentIndex >= 0) applicationMenu.launch(model[currentIndex].id)
                Keys.onUpPressed: event => {
                    if (currentIndex <= 0) applicationSearch.forceActiveFocus()
                    else event.accepted = false
                }
                delegate: ItemDelegate {
                    required property var modelData
                    width: applicationList.width
                    text: modelData.genericName.length ? modelData.name + "\n" + modelData.genericName : modelData.name
                    icon.name: modelData.iconName
                    onClicked: {
                        applicationMenu.launch(modelData.id)
                    }
                    onPressAndHold: {
                        applicationActionMenu.application = modelData
                        applicationActionMenu.popup()
                    }
                    TapHandler {
                        acceptedButtons: Qt.RightButton
                        onTapped: {
                            applicationActionMenu.application = parent.modelData
                            applicationActionMenu.popup()
                        }
                    }
                    ToolTip.visible: hovered
                    ToolTip.text: "Click to launch, right-click or hold for pinning and application actions"
                }
                ScrollBar.vertical: ScrollBar {}
            }
            Label {
                Layout.fillWidth: true
                text: applicationMenu.failure || (applicationList.count === 0 ? "No matching applications" : panelController.nativeTasksAvailable ? "Live KWin tasks enabled" : "Launcher fallback mode")
                color: "#9fa8ba"
                font.pixelSize: 11
            }
        }
    }

    Menu {
        id: applicationActionMenu
        parent: applicationMenu.contentItem
        popupType: Popup.Item
        property var application: ({"actions":[]})
        MenuItem { text: "Launch"; onTriggered: { panelController.launchApplication(applicationActionMenu.application.id); applicationMenu.hide() } }
        MenuItem { text: "Pin to Another KDE Plasma Taskbar"; onTriggered: panelController.pinApplication(applicationActionMenu.application.id) }
        MenuSeparator { visible: applicationActionMenu.application.actions && applicationActionMenu.application.actions.length > 0 }
        Instantiator {
            model: applicationActionMenu.application.actions || []
            delegate: MenuItem {
                required property var modelData
                text: modelData.name
                icon.name: modelData.iconName
                onTriggered: { panelController.launchApplicationAction(applicationActionMenu.application.id,modelData.id); applicationMenu.hide() }
            }
            onObjectAdded: (index, object) => applicationActionMenu.insertItem(index + 3, object)
            onObjectRemoved: (index, object) => applicationActionMenu.removeItem(object)
        }
    }

    Menu {
        id: taskMenu
        popupType: Popup.Window
        property var task: ({})
        Instantiator {
            model: taskMenu.task.windows?.length > 1 ? taskMenu.task.windows : []
            delegate: MenuItem {
                required property var modelData
                text: (modelData.active ? "● " : "") + modelData.title
                onTriggered: panelController.activateTask(modelData.row)
            }
            onObjectAdded: (index, object) => taskMenu.insertItem(index, object)
            onObjectRemoved: (index, object) => taskMenu.removeItem(object)
        }
        MenuItem { text: "Activate"; enabled: !!taskMenu.task.window || !!taskMenu.task.newInstance; onTriggered: panelController.activateTask(taskMenu.task.row) }
        MenuItem { text: "New window"; enabled: !!taskMenu.task.newInstance; onTriggered: panelController.newTaskInstance(taskMenu.task.row) }
        MenuItem { text: taskMenu.task.minimized ? "Restore" : "Minimize"; enabled: !!taskMenu.task.minimizable; onTriggered: panelController.toggleTaskMinimized(taskMenu.task.row) }
        MenuItem { text: taskMenu.task.pinned ? "Unpin from Another KDE Plasma Taskbar" : "Pin to Another KDE Plasma Taskbar"; onTriggered: panelController.toggleTaskPinned(taskMenu.task.row) }
        MenuSeparator {}
        MenuItem { text: "Close"; enabled: !!taskMenu.task.closable; onTriggered: panelController.closeTask(taskMenu.task.row) }
        MenuItem { text: "Close this Another KDE Plasma Taskbar panel"; onTriggered: panelController.quit() }
    }

    Menu {
        id: runtimeMenu
        popupType: Popup.Window
        MenuItem { text: "Open applications"; onTriggered: panelWindow.showApplicationMenu(panelWindow.contentItem) }
        MenuSeparator {}
        MenuItem { text: "Close this Another KDE Plasma Taskbar panel"; onTriggered: panelController.quit() }
    }
}
