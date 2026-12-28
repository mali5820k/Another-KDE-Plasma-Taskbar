import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ApplicationWindow {
    id: window
    visible: true
    width: 1340
    height: 750
    minimumWidth: 640
    minimumHeight: 540
    title: "Another KDE Plasma Taskbar Manager | Region Layout"
    property string selectedPanel: "panel-1"
    property string selectedGroup: "group-1"
    property string page: "panels"
    property bool allDisplays: false
    property string pendingRemovalId: ""
    property string pendingRemovalName: ""
    function reconcileSelection() {
        if (!manager.panels.some(p => p.id === selectedPanel)) selectedPanel = manager.panels[0]?.id ?? ""
        if (!manager.groups.some(g => g.id === selectedGroup)) selectedGroup = manager.groups[0]?.id ?? ""
    }
    Component.onCompleted: reconcileSelection()
    Connections {
        target: manager
        function onChanged() {
            window.reconcileSelection()
            if (syncReview.visible) syncReview.close()
        }
    }
    function createNamedObject() {
        if (!newName.text.trim()) return
        if (page === "panels") manager.addPanel(newName.text.trim())
        else if (selectedPanel.length) manager.addGroup(newName.text.trim(), [selectedPanel])
        newName.clear()
    }
    function askRemovePanel(id, name) {
        pendingRemovalId = id
        pendingRemovalName = name
        removePanelDialog.open()
    }
    property var panelInfo: {
        for (const p of manager.panels) if (p.id === selectedPanel) return p
        return null
    }
    property var groupInfo: {
        for (const g of manager.groups) if (g.id === selectedGroup) return g
        return null
    }
    function confirmSync(group) {
        if (!group || !panelInfo || !group.members.includes(selectedPanel)) return
        syncReview.groupId = group.id
        syncReview.sourceId = selectedPanel
        const targets = manager.panels.filter(p => p.id !== selectedPanel && group.members.includes(p.id))
        syncReview.summary = "Copy " + group.properties.join(", ") + " from " + panelInfo.name
            + " to " + targets.map(p => p.name).join(", ") + "? Display assignments stay local."
        if (targets.length && group.properties.length) syncReview.open()
    }
    Dialog {
        id: syncReview
        property string groupId
        property string sourceId
        property string summary
        modal: true
        title: "Apply synchronized settings?"
        anchors.centerIn: Overlay.overlay
        width: Math.min(window.width - 60, 440)
        standardButtons: Dialog.Apply | Dialog.Cancel
        onApplied: { manager.syncGroup(groupId,sourceId); close() }
        Label { width: parent.width; wrapMode: Text.Wrap; text: syncReview.summary; textFormat: Text.PlainText }
    }
    function choice(options, value) {
        return Math.max(0, options.map(option => option.toLowerCase().replace(" ", "-")).indexOf(value))
    }
    function applyPanel() {
        if (!panelInfo) return
        return manager.applyPanel(selectedPanel, {
            accent: systemAccent.checked ? "" : manualAccent.text.trim(),
            background: panelBackground.text.trim(), radius: panelRadius.value,
            name: panelName.text, edge: panelEdge.currentText.toLowerCase(), height: panelHeight.value,
            lengthMode: panelLengthMode.currentText.toLowerCase(),
            lengthValue: panelLengthMode.currentText === "Percent" ? panelLengthValue.value * 100 :
                         panelLengthMode.currentText === "Fixed" ? panelLengthValue.value : 10000,
            alignment: panelAlignment.currentText.toLowerCase(), margin: floatingMargin.value,
            visibility: panelVisibility.currentText.toLowerCase().replace(" ", "-"),
            leftEnd: leftBoundary.value, rightStart: rightBoundary.value,
            left: leftRegionAlignment.currentText.toLowerCase(),
            center: centerRegionAlignment.currentText.toLowerCase(),
            right: rightRegionAlignment.currentText.toLowerCase()
        })
    }
    function updateLaunchers(items) {
        if (!panelInfo) return
        manager.setLaunchers(selectedPanel, items.join(","))
    }
    function moveLauncher(index, offset) {
        if (!panelInfo) return
        let list = Array.from(panelInfo.launchers)
        const other = index + offset
        if (other < 0 || other >= list.length) return
        const tmp = list[index]
        list[index] = list[other]
        list[other] = tmp
        updateLaunchers(list)
    }
    function removeLauncher(index) {
        if (!panelInfo) return
        let list = Array.from(panelInfo.launchers)
        list.splice(index, 1)
        updateLaunchers(list)
    }
    function startLivePanel() {
        if (!panelInfo) return
        if (applyPanel()) manager.launchPanel(selectedPanel)
    }
    function addLauncher() {
        if (!panelInfo || !newLauncher.text.trim()) return
        let list = Array.from(panelInfo.launchers)
        const candidate = newLauncher.text.trim()
        if (list.indexOf(candidate) >= 0) return
        list.push(candidate)
        updateLaunchers(list)
        newLauncher.clear()
    }
    property var displayPositions: [{ x: 12, y: 10 }, { x: 330, y: 10 }, { x: 170, y: 230 }]
    function resetDisplayPositions() {
        displayPositions = [{ x: 12, y: 10 }, { x: 330, y: 10 }, { x: 170, y: 230 }]
    }
    WidgetEditor { id: studio; visible: Qt.application.arguments.includes("--widget-studio") }
    header: ToolBar {
        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 16
            anchors.rightMargin: 16
            Label { text: window.width > 900 ? "Another KDE Plasma Taskbar" : "AKPT"; font.pixelSize: 19; font.bold: true }
            Label { text: "Panel and widget editor"; visible: window.width > 1150; color: palette.text }
            Item { Layout.fillWidth: true }
            Button { text: "Undo"; enabled: manager.canUndo; onClicked: manager.undo() }
            Button { text: "Redo"; enabled: manager.canRedo; onClicked: manager.redo() }
            Button { text: "Save"; onClicked: { if (page === "panels" && panelInfo && !allDisplays) { if (!applyPanel()) return } manager.saveLayout() } }
            Button { text: "Widget Studio"; onClicked: studio.show() }
            Button { text: "Saved files…"; onClicked: savedFilesDialog.open() }
        }
    }
    Dialog {
        id: cloneDialog
        title: "Clone taskbar"
        modal: true
        anchors.centerIn: Overlay.overlay
        width: Math.min(window.width - 60, 430)
        standardButtons: Dialog.Ok | Dialog.Cancel
        onOpened: {
            cloneName.text = panelInfo ? panelInfo.name + " (Copy)" : "Taskbar (Copy)"
            cloneDisplay.currentIndex = Math.max(0, manager.displayNames.indexOf(panelInfo ? panelInfo.display : "Primary Display"))
        }
        onAccepted: {
            const newId = manager.clonePanel(selectedPanel, cloneName.text, cloneDisplay.currentText)
            if (newId.length) { selectedPanel = newId; page = "panels"; allDisplays = false }
        }
        ColumnLayout {
            width: parent.width
            spacing: 12
            Label { text: "Copies launchers, position, and thickness. Sync membership is not copied."; wrapMode: Text.Wrap; Layout.fillWidth: true }
            Label { text: "New taskbar name" }
            TextField { id: cloneName; Layout.fillWidth: true }
            Label { text: "Place on display" }
            ComboBox { id: cloneDisplay; Layout.fillWidth: true; model: manager.displayNames }
        }
    }
    Dialog {
        id: savedFilesDialog
        title: "Saved Another KDE Plasma Taskbar configurations"
        modal: true
        anchors.centerIn: Overlay.overlay
        width: Math.min(window.width - 60, 500)
        standardButtons: Dialog.Close
        ColumnLayout {
            width: parent.width
            spacing: 10
            Label { text: "Layout presets"; font.bold: true }
            RowLayout {
                TextField { id: presetName; Layout.fillWidth: true; placeholderText: "New preset name" }
                Button { text: "Save copy"; onClicked: if (manager.savePreset(presetName.text.trim())) presetName.clear() }
            }
            RowLayout {
                ComboBox { id: presetPicker; Layout.fillWidth: true; model: manager.presets }
                Button {
                    text: "Restore layout"
                    enabled: !manager.runtimeActive && presetPicker.currentIndex >= 0
                    onClicked: if (manager.restorePreset(presetPicker.currentText)) {
                        selectedPanel = manager.panels[0]?.id ?? ""
                        selectedGroup = manager.groups[0]?.id ?? ""
                        savedFilesDialog.close()
                    }
                }
            }
            Label { text: "Stop all panels to restore. Undo reverses a restore. Presets keep widget references."; wrapMode: Text.Wrap; Layout.fillWidth: true }
            Label { text: manager.status; wrapMode: Text.Wrap; Layout.fillWidth: true }
            Label { text: "Current configuration files"; font.bold: true }
            Label {
                Layout.fillWidth: true
                text: manager.savedFiles.length ? manager.savedFiles.join("\n") : "No saved layouts found."
                wrapMode: Text.WrapAnywhere
            }
            Label { text: manager.storagePath; Layout.fillWidth: true; wrapMode: Text.WrapAnywhere; color: palette.mid }
            Label { text: "Removing these files also resets the taskbar definitions and history. Other files and Plasma settings are untouched."; Layout.fillWidth: true; wrapMode: Text.Wrap }
            Button { text: "Clear saved configurations…"; enabled: manager.savedFiles.length > 0; onClicked: confirmClearDialog.open() }
        }
    }
    Dialog {
        id: removePanelDialog
        title: "Remove taskbar?"
        modal: true
        anchors.centerIn: Overlay.overlay
        width: Math.min(window.width - 60, 440)
        standardButtons: Dialog.Yes | Dialog.Cancel
        onAccepted: {
            const toRemove = pendingRemovalId
            if (manager.removePanel(toRemove)) {
                if (selectedPanel === toRemove)
                    selectedPanel = manager.panels.length ? manager.panels[0].id : ""
            }
            pendingRemovalId = ""
        }
        onRejected: pendingRemovalId = ""
        Label {
            width: parent.width
            wrapMode: Text.Wrap
            text: "Delete '" + pendingRemovalName + "' from Another KDE Plasma Taskbar? If this panel is running, its real Wayland surface will be stopped first. The Plasma panel configuration is not changed."
        }
    }
    Dialog {
        id: confirmClearDialog
        title: "Confirm removal"
        modal: true
        anchors.centerIn: Overlay.overlay
        width: Math.min(window.width - 60, 440)
        standardButtons: Dialog.Yes | Dialog.Cancel
        onAccepted: {
            if (manager.clearSavedFiles()) {
                selectedPanel = "panel-1"
                selectedGroup = "group-1"
                savedFilesDialog.close()
            }
        }
        Label {
            width: parent.width
            wrapMode: Text.Wrap
            text: "Remove " + manager.savedFiles.length + " saved Another KDE Plasma Taskbar layout file(s) and restore the starter definitions? This cannot be undone."
        }
    }
    // One outer viewport owns vertical scrolling across both editor sections.
    // Neither the taskbar inspector nor preview has a nested scrollbar.
    ScrollView {
        id: workspaceScroll
        anchors.fill: parent
        contentWidth: availableWidth
        clip: true
        ScrollBar.horizontal.policy: ScrollBar.AlwaysOff
        ScrollBar.vertical.policy: ScrollBar.AsNeeded
        RowLayout {
            id: workspaceRow
            width: workspaceScroll.availableWidth
            height: Math.max(workspaceScroll.availableHeight, implicitHeight)
            spacing: 12
            Frame {
            Layout.preferredWidth: workspaceScroll.availableWidth < 980 ? 205 : 250
            Layout.minimumWidth: 178
            Layout.fillHeight: true
            ColumnLayout {
                anchors.fill: parent
                Label { text: "Workspace"; font.bold: true }
                Button { text: "Taskbars"; Layout.fillWidth: true; onClicked: { page = "panels"; allDisplays = false } }
                Button { text: "All displays"; Layout.fillWidth: true; onClicked: { page = "panels"; allDisplays = true } }
                Button { text: "Sync groups"; Layout.fillWidth: true; onClicked: page = "groups" }
                Rectangle { height: 1; Layout.fillWidth: true; color: palette.mid }
                Label { text: page === "panels" ? "Create taskbar" : "Create sync group"; font.bold: true }
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 4
                    Button {
                        text: "+ New"
                        highlighted: true
                        enabled: newName.text.trim().length > 0
                        palette.buttonText: "#76d592"
                        ToolTip.visible: hovered
                        ToolTip.text: page === "panels" ? "Create a named taskbar" : "Create a named sync group"
                        onClicked: window.createNamedObject()
                    }
                    TextField {
                        id: newName
                        Layout.fillWidth: true
                        Layout.minimumWidth: 0
                        placeholderText: page === "panels" ? "Taskbar name" : "Group name"
                        onAccepted: window.createNamedObject()
                    }
                }
                Rectangle { height: 1; Layout.fillWidth: true; color: palette.mid }
                Label { text: page === "panels" ? "Taskbars" : "Named groups"; font.bold: true }
                ListView {
                    Layout.fillHeight: true
                    Layout.fillWidth: true
                    clip: true
                    spacing: 4
                    model: page === "panels" ? manager.panels : manager.groups
                    delegate: RowLayout {
                        required property var modelData
                        width: ListView.view.width
                        spacing: 4
                        Button {
                            Layout.fillWidth: true
                            text: modelData.name
                            highlighted: page === "panels" ? selectedPanel === modelData.id : selectedGroup === modelData.id
                            onClicked: {
                                if (page === "panels") { selectedPanel = modelData.id; allDisplays = false }
                                else selectedGroup = modelData.id
                            }
                        }
                        Button {
                            visible: page === "panels"
                            text: "✕"
                            palette.buttonText: "#ed6b6b"
                            Layout.preferredWidth: 40
                            ToolTip.visible: hovered
                            ToolTip.text: "Remove this taskbar"
                            onClicked: window.askRemovePanel(modelData.id, modelData.name)
                        }
                    }
                }
                Label { text: "Display assignment uses detected outputs."; wrapMode: Text.Wrap; Layout.fillWidth: true; color: palette.text; font.pixelSize: 11 }
            }
        }
        Frame {
            Layout.fillWidth: true
            Layout.minimumWidth: 0
            Layout.preferredHeight: page === "panels" && !allDisplays ? panelEditorGrid.implicitHeight + 24 : Math.max(720,workspaceScroll.availableHeight)
            Layout.fillHeight: true
            StackLayout {
                anchors.fill: parent
                currentIndex: page === "groups" ? 1 : (allDisplays ? 2 : 0)
                GridLayout {
                    id: panelEditorGrid
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Layout.alignment: Qt.AlignTop
                    columns: workspaceScroll.availableWidth >= 1250 ? 2 : 1
                    columnSpacing: 10
                    rowSpacing: 10
                    Item {
                        id: editorScroll
                        Layout.fillWidth: true
                        Layout.preferredWidth: 500
                        Layout.minimumWidth: 0
                        Layout.fillHeight: false
                        Layout.alignment: Qt.AlignTop
                        Layout.preferredHeight: editorContent.implicitHeight
                        implicitHeight: editorContent.implicitHeight
                        clip: false
                    ColumnLayout {
                        id: editorContent
                        width: editorScroll.width
                        spacing: 12
                        RowLayout {
                            Label { text: "Taskbar inspector"; font.pixelSize: 23; font.bold: true; Layout.fillWidth: true }
                            Button {
                                property bool live: manager.runtimePanelIds.includes(selectedPanel)
                                text: live ? "Stop panel" : "Start panel"
                                enabled: !!panelInfo && (live || manager.runtimeAvailable)
                                highlighted: true
                                onClicked: live ? manager.stopPanel(selectedPanel) : window.startLivePanel()
                            }
                        }
                        Label { text: panelInfo ? panelInfo.display + " · " + panelInfo.id : "Select a taskbar"; color: palette.text }
                        Label { text: manager.status; Layout.fillWidth: true; wrapMode: Text.Wrap; color: palette.text; font.pixelSize: 12 }
                        Label { text: "Friendly name" }
                        TextField { id: panelName; Layout.fillWidth: true; text: panelInfo ? panelInfo.name : "" }
                        RowLayout {
                            Label { text: "Display" }
                            ComboBox {
                                id: assignedDisplay
                                Layout.maximumWidth: 220
                                model: manager.displayNames
                                currentIndex: Math.max(0, manager.displayNames.indexOf(panelInfo ? panelInfo.display : "Primary Display"))
                                onActivated: { if (panelInfo) manager.setPanelDisplay(selectedPanel, currentText) }
                            }
                        }
                        RowLayout {
                            Label { text: "Edge" }
                            ComboBox {
                                id: panelEdge
                                Layout.maximumWidth: 200
                                model: ["Bottom", "Top", "Left", "Right"]
                                currentIndex: Math.max(0, ["bottom","top","left","right"].indexOf(panelInfo?.edge ?? "bottom"))
                            }
                            Label { text: "Thickness" }
                            SpinBox { id: panelHeight; from: 16; to: 256; value: panelInfo ? panelInfo.height : 44 }
                        }
                        Label { text: "Panel surface"; font.bold: true }
                        GridLayout {
                            Layout.fillWidth: true
                            columns: 4
                            Label { text: "Length" }
                            ComboBox {
                                id: panelLengthMode
                                model: ["Fill", "Percent", "Fixed", "Fit"]
                                currentIndex: window.choice(model, panelInfo?.lengthMode ?? "fill")
                            }
                            SpinBox {
                                id: panelLengthValue
                                from: panelLengthMode.currentText === "Fixed" ? 64 : 10
                                to: panelLengthMode.currentText === "Fixed" ? 16384 : 100
                                value: panelInfo ? (panelInfo.lengthMode === "percent" ? Math.round(panelInfo.lengthValue / 100) : panelInfo.lengthValue) : 100
                                enabled: panelLengthMode.currentText === "Percent" || panelLengthMode.currentText === "Fixed"
                            }
                            Label { text: panelLengthMode.currentText === "Percent" ? "%" : panelLengthMode.currentText === "Fixed" ? "px" : "" }
                            Label { text: "Alignment" }
                            ComboBox {
                                id: panelAlignment
                                model: ["Start", "Center", "End"]
                                currentIndex: window.choice(model, panelInfo?.alignment ?? "center")
                            }
                            Label { text: "Floating gap" }
                            SpinBox { id: floatingMargin; from: 0; to: 256; value: panelInfo ? panelInfo.floatingMargin : 0 }
                            Label { text: "Visibility" }
                            ComboBox {
                                id: panelVisibility
                                model: ["Always", "Autohide", "Dodge Windows"]
                                currentIndex: window.choice(model, panelInfo?.visibility ?? "always")
                                Layout.columnSpan: 3
                            }
                        }
                        Label { text: "Panel appearance"; font.bold: true }
                        RowLayout {
                            CheckBox { id: systemAccent; text: "Desktop accent"; checked: !panelInfo?.style.accent }
                            TextField {
                                id: manualAccent
                                Layout.fillWidth: true
                                enabled: !systemAccent.checked
                                text: panelInfo?.style.accent || appearance.accent.toString()
                                placeholderText: "#RRGGBB"
                            }
                        }
                        RowLayout {
                            Label { text: "Fill" }
                            TextField { id: panelBackground; text: panelInfo?.style.background ?? "#ed1a1d24"; Layout.fillWidth: true; placeholderText: "#AARRGGBB" }
                            Label { text: "Corners" }
                            SpinBox {
                                id: panelRadius; from: -1; to: 128; value: panelInfo?.style.radius ?? -1
                                textFromValue: value => value < 0 ? "Auto" : String(value)
                            }
                        }
                        Label { text: "Regions"; font.bold: true }
                        Label {
                            Layout.fillWidth: true
                            wrapMode: Text.Wrap
                            color: palette.text
                            text: "Boundaries are percentages of the panel's usable length. Contents align inside their own region, so resizing the panel does not scramble the layout."
                        }
                        GridLayout {
                            Layout.fillWidth: true
                            columns: 4
                            Label { text: "Left ends" }
                            SpinBox { id: leftBoundary; from: 5; to: rightBoundary.value - 5; value: panelInfo && panelInfo.regions.length >= 3 ? Math.round(panelInfo.regions[0].end / 100) : 20 }
                            Label { text: "Right starts" }
                            SpinBox { id: rightBoundary; from: leftBoundary.value + 5; to: 95; value: panelInfo && panelInfo.regions.length >= 3 ? Math.round(panelInfo.regions[2].start / 100) : 80 }
                            Label { text: "Left contents" }
                            ComboBox { id: leftRegionAlignment; model: ["Start", "Center", "End", "Stretch"]; currentIndex: window.choice(model, panelInfo?.regions[0]?.alignment ?? "start") }
                            Label { text: "Center contents" }
                            ComboBox { id: centerRegionAlignment; model: ["Start", "Center", "End", "Stretch"]; currentIndex: window.choice(model, panelInfo?.regions[1]?.alignment ?? "center") }
                            Label { text: "Right contents" }
                            ComboBox { id: rightRegionAlignment; model: ["Start", "Center", "End", "Stretch"]; currentIndex: window.choice(model, panelInfo?.regions[2]?.alignment ?? "end") }
                        }
                        Label { text: "Pinned launchers (ordered desktop IDs)"; font.bold: true }
                        Frame {
                            Layout.fillWidth: true
                            ColumnLayout {
                                width: parent.width
                                spacing: 4
                                Repeater {
                                    model: panelInfo ? panelInfo.launchers : []
                                    delegate: RowLayout {
                                        required property string modelData
                                        required property int index
                                        Layout.fillWidth: true
                                        Label { text: (index + 1) + "."; color: palette.mid }
                                        Label { text: modelData; Layout.fillWidth: true; Layout.minimumWidth: 0; elide: Text.ElideMiddle }
                                        Button { text: "↑"; Layout.preferredWidth: 35; enabled: index > 0; onClicked: window.moveLauncher(index, -1) }
                                        Button { text: "↓"; Layout.preferredWidth: 35; enabled: panelInfo && index < panelInfo.launchers.length - 1; onClicked: window.moveLauncher(index, 1) }
                                        Button { text: "✕"; Layout.preferredWidth: 35; palette.buttonText: "#ed6b6b"; onClicked: window.removeLauncher(index) }
                                    }
                                }
                                RowLayout {
                                    Layout.fillWidth: true
                                    TextField { id: newLauncher; Layout.fillWidth: true; Layout.minimumWidth: 0; placeholderText: "org.example.App.desktop"; onAccepted: window.addLauncher() }
                                    Button { text: "Add"; enabled: newLauncher.text.trim().length > 0; onClicked: window.addLauncher() }
                                }
                            }
                        }
                        Label { text: "Panel components"; font.bold: true }
                        Frame {
                            Layout.fillWidth: true
                            ColumnLayout {
                                width: parent.width
                                spacing: 4
                                Repeater {
                                    model: panelInfo ? panelInfo.elements : []
                                    delegate: RowLayout {
                                        required property var modelData
                                        required property int index
                                        Layout.fillWidth: true
                                        Label { text: (index + 1) + "."; color: palette.mid }
                                        Label { text: modelData.label + "  [" + modelData.type + " · " + modelData.regionId + "]"; Layout.fillWidth: true; Layout.minimumWidth: 0; elide: Text.ElideRight;
                                            ToolTip.visible: hover.hovered; ToolTip.text: modelData.plugin.length ? modelData.plugin : modelData.type
                                            HoverHandler { id: hover }
                                        }
                                        ComboBox {
                                            model: panelInfo ? panelInfo.regions.map(r => r.id) : []
                                            currentIndex: Math.max(0, model.indexOf(modelData.regionId))
                                            Layout.preferredWidth: 92
                                            onActivated: manager.setElementRegion(selectedPanel, modelData.id, currentText)
                                        }
                                        Button { text: "↑"; Layout.preferredWidth: 35; enabled: index > 0; onClicked: manager.moveElement(selectedPanel, modelData.id, -1) }
                                        Button { text: "↓"; Layout.preferredWidth: 35; enabled: panelInfo && index < panelInfo.elements.length - 1; onClicked: manager.moveElement(selectedPanel, modelData.id, 1) }
                                        Button { text: "✕"; Layout.preferredWidth: 35; palette.buttonText: "#ed6b6b"; onClicked: manager.removeElement(selectedPanel, modelData.id) }
                                    }
                                }
                                RowLayout {
                                    Layout.fillWidth: true
                                    ComboBox { id: newElementType; model: ["Menu", "Launchers", "Spacer", "Separator", "Clock", "Tray", "Widget"]; Layout.preferredWidth: 120 }
                                    TextField { id: newElementLabel; placeholderText: "Element name"; Layout.fillWidth: true; Layout.minimumWidth: 0 }
                                }
                                RowLayout {
                                    Layout.fillWidth: true
                                    ComboBox {
                                        id: newElementPlugin
                                        visible: newElementType.currentText === "Widget"
                                        editable: true
                                        model: widgetStore.ids
                                        Layout.fillWidth: true
                                        Layout.minimumWidth: 0
                                        ToolTip.visible: hovered
                                        ToolTip.text: "Choose a built-in live widget or type another provider ID"
                                    }
                                    ComboBox { id: newElementRegion; model: panelInfo ? panelInfo.regions.map(r => r.id) : []; Layout.preferredWidth: 105 }
                                    Button {
                                        text: "+ Add element"
                                        enabled: !!panelInfo && newElementLabel.text.trim().length > 0 && (newElementType.currentText !== "Widget" || newElementPlugin.editText.trim().length > 0)
                                        onClicked: {
                                            if (manager.addElement(selectedPanel, newElementType.currentText.toLowerCase(), newElementLabel.text.trim(), newElementPlugin.editText.trim(), newElementRegion.currentText)) {
                                                newElementLabel.clear(); newElementPlugin.currentIndex = 0
                                            }
                                        }
                                    }
                                }
                            }
                        }
                        Flow {
                            Layout.fillWidth: true
                            Layout.minimumWidth: 0
                            spacing: 6
                            Button { text: "Apply changes"; enabled: !!panelInfo; onClicked: window.applyPanel() }
                            Button { text: "■ Stop all"; visible: manager.runtimeActive; onClicked: manager.stopAllPanels() }
                            Button { text: "Clone taskbar…"; enabled: !!panelInfo; onClicked: cloneDialog.open() }
                            Button { text: "✕ Delete definition"; palette.buttonText: "#ed6b6b"; enabled: !!panelInfo; onClicked: window.askRemovePanel(selectedPanel, panelInfo.name) }
                        }
                        Label {
                            Layout.fillWidth: true
                            wrapMode: Text.Wrap
                            color: manager.runtimePanelIds.includes(selectedPanel) ? palette.highlight : palette.mid
                            text: manager.runtimePanelIds.includes(selectedPanel) ? "This definition is live. Right-click the rendered bar for an emergency Close action."
                                : manager.runtimeActive ? manager.runtimePanelIds.length + " other Another KDE Plasma Taskbar panel(s) are live."
                                : manager.runtimeAvailable ? "No standalone Another KDE Plasma Taskbar panel is running." : "Standalone panel runtime is unavailable in this build."
                        }
                        Rectangle { Layout.fillWidth: true; height: 1; color: palette.mid }
                        Label { text: "Your Plasma panel stays in place."; wrapMode: Text.Wrap; Layout.fillWidth: true; color: palette.text }
                        Item { Layout.fillHeight: true }
                    }
                }
                    Item {
                        id: sideScroll
                        Layout.fillWidth: true
                        Layout.preferredWidth: 440
                        Layout.minimumWidth: 0
                        Layout.fillHeight: false
                        Layout.alignment: Qt.AlignTop
                        Layout.preferredHeight: sideContent.implicitHeight
                        implicitHeight: sideContent.implicitHeight
                        clip: false
                        ColumnLayout {
                            id: sideContent
                            width: sideScroll.width
                            spacing: 10
                        Label { text: panelInfo && panelInfo.elements.length ? "Layout preview · " + panelInfo.elements.map(e => e.label).join("  |  ") : "Layout preview"; font.bold: true; Layout.fillWidth: true; elide: Text.ElideRight }
                        Rectangle {
                            id: previewCanvas
                            Layout.fillWidth: true
                            Layout.minimumWidth: 0
                            implicitHeight: 180
                            clip: true
                            color: palette.base
                            border.color: palette.mid
                            radius: 7
                            // The inspector previews the uncommitted selection too.
                            readonly property string previewEdge: panelEdge.currentText.toLowerCase()
                            readonly property bool vertical: previewEdge === "left" || previewEdge === "right"
                            readonly property int thickness: Math.min(95, Math.max(16, panelHeight.value))
                            readonly property int previewMargin: 14
                            readonly property int surfaceGap: Math.min(24, Math.round(floatingMargin.value / 5))
                            readonly property real panelFraction: panelLengthMode.currentText === "Percent" ? panelLengthValue.value / 100
                                : panelLengthMode.currentText === "Fixed" ? Math.min(1, panelLengthValue.value / 1920)
                                : panelLengthMode.currentText === "Fit" ? 0.55 : 1
                            readonly property int itemPadding: Math.max(4, Math.round(thickness * 0.15))
                            readonly property int itemSpacing: Math.max(4, Math.round(thickness * 0.10))
                            readonly property int iconSize: Math.max(10, Math.min(40, thickness - (itemPadding * 2)))
                            readonly property var owningGroups: manager.groups.filter(g => panelInfo && g.members.includes(selectedPanel) && g.properties.includes("launchers"))
                            readonly property string ownerDescription: owningGroups.length ? "Pinned launchers synced by: " + owningGroups.map(g => g.name).join(", ") : "Pinned launchers are local to this panel"
                            readonly property int traySpace: Math.max(8, Math.round(iconSize * 0.65)) + itemPadding * 2 + itemSpacing
                            readonly property int availableLength: Math.max(0, ((vertical ? previewBar.height : previewBar.width) - itemPadding * 2) * (rightBoundary.value - leftBoundary.value) / 100 - itemPadding * 2)
                            readonly property int launcherCapacity: Math.max(0, Math.floor((availableLength + itemSpacing) / (iconSize + itemSpacing)))
                            readonly property int launcherCount: panelInfo ? panelInfo.launchers.length : 0
                            readonly property int visibleLaunchers: Math.min(launcherCount, Math.max(0, launcherCapacity - (launcherCount > launcherCapacity ? 1 : 0)))
                            readonly property int hiddenLaunchers: launcherCount - visibleLaunchers
                            readonly property int iconRadius: Math.max(3, Math.round(iconSize * 0.18))
                            Rectangle {
                                id: previewBar
                                width: previewCanvas.vertical ? Math.min(previewCanvas.thickness, Math.max(0, previewCanvas.width - 2 * previewCanvas.previewMargin)) : Math.max(64, (previewCanvas.width - 2 * previewCanvas.previewMargin) * previewCanvas.panelFraction)
                                height: previewCanvas.vertical ? Math.max(64, (previewCanvas.height - 2 * previewCanvas.previewMargin) * previewCanvas.panelFraction) : Math.min(previewCanvas.thickness, Math.max(0, previewCanvas.height - 2 * previewCanvas.previewMargin))
                                x: previewCanvas.vertical ? (previewCanvas.previewEdge === "right" ? previewCanvas.width - width - previewCanvas.previewMargin - previewCanvas.surfaceGap : previewCanvas.previewMargin + previewCanvas.surfaceGap)
                                     : panelAlignment.currentText === "Start" ? previewCanvas.previewMargin
                                     : panelAlignment.currentText === "End" ? previewCanvas.width - width - previewCanvas.previewMargin
                                     : (previewCanvas.width - width) / 2
                                y: !previewCanvas.vertical ? (previewCanvas.previewEdge === "bottom" ? previewCanvas.height - height - previewCanvas.previewMargin - previewCanvas.surfaceGap : previewCanvas.previewMargin + previewCanvas.surfaceGap)
                                     : panelAlignment.currentText === "Start" ? previewCanvas.previewMargin
                                     : panelAlignment.currentText === "End" ? previewCanvas.height - height - previewCanvas.previewMargin
                                     : (previewCanvas.height - height) / 2
                                radius: Math.max(6, Math.round(Math.min(width, height) * 0.18))
                                color: palette.button
                                border.color: palette.highlight

                                Item {
                                    id: previewContents
                                    anchors.fill: parent
                                    anchors.margins: previewCanvas.itemPadding
                                    clip: true
                                    readonly property int trayIconSize: Math.max(8, Math.round(previewCanvas.iconSize * 0.65))
                                    function region(regionId) {
                                        if (!panelInfo) return { start: 0, end: 10000, alignment: "start" }
                                        for (const item of panelInfo.regions) if (item.id === regionId) return item
                                        return { start: 0, end: 10000, alignment: "start" }
                                    }
                                    function regionStart(regionId) {
                                        return (previewCanvas.vertical ? height : width) * region(regionId).start / 10000
                                    }
                                    function regionLength(regionId) {
                                        const item = region(regionId)
                                        return (previewCanvas.vertical ? height : width) * (item.end - item.start) / 10000
                                    }
                                    function contentStart(regionId, contentLength) {
                                        const item = region(regionId)
                                        const available = regionLength(regionId)
                                        if (item.alignment === "end") return regionStart(regionId) + Math.max(0, available - contentLength)
                                        if (item.alignment === "center") return regionStart(regionId) + Math.max(0, (available - contentLength) / 2)
                                        return regionStart(regionId)
                                    }

                                    Repeater {
                                        model: panelInfo ? panelInfo.regions : []
                                        delegate: Rectangle {
                                            required property var modelData
                                            x: previewCanvas.vertical ? 0 : previewContents.width * modelData.start / 10000
                                            y: previewCanvas.vertical ? previewContents.height * modelData.start / 10000 : 0
                                            width: previewCanvas.vertical ? previewContents.width : previewContents.width * (modelData.end - modelData.start) / 10000
                                            height: previewCanvas.vertical ? previewContents.height * (modelData.end - modelData.start) / 10000 : previewContents.height
                                            color: "transparent"
                                            border.color: palette.mid
                                            opacity: 0.65
                                            Label { anchors.left: parent.left; anchors.top: parent.top; anchors.margins: 2; text: modelData.name; font.pixelSize: 8; opacity: 0.7 }
                                        }
                                    }

                                    Repeater {
                                        model: panelInfo ? panelInfo.regions : []
                                        delegate: Item {
                                            id: regionElementDelegate
                                            required property var modelData
                                            anchors.fill: parent
                                            Row {
                                                visible: !previewCanvas.vertical
                                                spacing: 3
                                                x: previewContents.contentStart(regionElementDelegate.modelData.id, width)
                                                anchors.verticalCenter: parent.verticalCenter
                                                Repeater {
                                                    model: panelInfo ? panelInfo.elements.filter(e => e.regionId === regionElementDelegate.modelData.id && e.type !== "launchers" && e.type !== "tray") : []
                                                    delegate: Rectangle {
                                                        required property var modelData
                                                        width: modelData.type === "separator" ? 2 : Math.max(12, previewCanvas.iconSize * 0.65)
                                                        height: Math.min(previewCanvas.iconSize * 0.65, previewContents.height)
                                                        radius: modelData.type === "separator" ? 0 : 3
                                                        color: modelData.type === "separator" ? palette.mid : palette.highlight
                                                        opacity: 0.55
                                                        ToolTip.visible: elementPreviewHover.hovered
                                                        ToolTip.text: modelData.label + "\n" + modelData.regionId + " region"
                                                        HoverHandler { id: elementPreviewHover }
                                                    }
                                                }
                                            }
                                            Column {
                                                visible: previewCanvas.vertical
                                                spacing: 3
                                                y: previewContents.contentStart(regionElementDelegate.modelData.id, height)
                                                anchors.horizontalCenter: parent.horizontalCenter
                                                Repeater {
                                                    model: panelInfo ? panelInfo.elements.filter(e => e.regionId === regionElementDelegate.modelData.id && e.type !== "launchers" && e.type !== "tray") : []
                                                    delegate: Rectangle {
                                                        required property var modelData
                                                        width: Math.min(previewCanvas.iconSize * 0.65, previewContents.width)
                                                        height: modelData.type === "separator" ? 2 : Math.max(12, previewCanvas.iconSize * 0.65)
                                                        radius: modelData.type === "separator" ? 0 : 3
                                                        color: modelData.type === "separator" ? palette.mid : palette.highlight
                                                        opacity: 0.55
                                                    }
                                                }
                                            }
                                        }
                                    }

                                    // Explicit orientation layouts keep every icon within the vertical bar.
                                    Column {
                                        visible: previewCanvas.vertical
                                        anchors.left: parent.left
                                        y: previewContents.contentStart("center", height)
                                        spacing: previewCanvas.itemSpacing
                                        Repeater {
                                            model: panelInfo ? panelInfo.launchers.slice(0, previewCanvas.visibleLaunchers) : []
                                            delegate: Rectangle {
                                                width: Math.min(previewCanvas.iconSize, previewContents.width)
                                                height: width
                                                radius: previewCanvas.iconRadius
                                                color: palette.highlight
                                                opacity: 0.75
                                                ToolTip.visible: verticalMouse.containsMouse
                                                ToolTip.text: modelData + "\n" + previewCanvas.ownerDescription
                                                MouseArea { id: verticalMouse; anchors.fill: parent; hoverEnabled: true }
                                            }
                                        }
                                        Rectangle {
                                            visible: previewCanvas.hiddenLaunchers > 0
                                            width: Math.min(previewCanvas.iconSize, previewContents.width)
                                            height: width
                                            radius: previewCanvas.iconRadius
                                            color: palette.mid
                                            Label { anchors.centerIn: parent; text: "+" + previewCanvas.hiddenLaunchers; font.pixelSize: 10 }
                                            ToolTip.visible: overflowVertical.containsMouse
                                            ToolTip.text: previewCanvas.hiddenLaunchers + " more launcher(s)"
                                            MouseArea { id: overflowVertical; anchors.fill: parent; hoverEnabled: true }
                                        }
                                    }
                                    Column {
                                        visible: previewCanvas.vertical
                                        // Grey squares represent a decorative mock system tray,
                                        // never additional hidden launchers.
                                        anchors.horizontalCenter: parent.horizontalCenter
                                        y: previewContents.contentStart("right", height)
                                        spacing: Math.max(2, Math.floor(previewCanvas.itemSpacing / 2))
                                        Rectangle {
                                            width: Math.min(previewContents.trayIconSize, previewContents.width)
                                            height: width
                                            radius: 3
                                            color: palette.mid
                                            opacity: 0.65
                                            ToolTip.visible: verticalTrayHover.containsMouse
                                            ToolTip.text: "Live runtime uses registered StatusNotifier items"
                                            MouseArea { id: verticalTrayHover; anchors.fill: parent; hoverEnabled: true }
                                        }
                                    }
                                    Row {
                                        visible: !previewCanvas.vertical
                                        x: previewContents.contentStart("center", width)
                                        anchors.verticalCenter: parent.verticalCenter
                                        spacing: previewCanvas.itemSpacing
                                        Repeater {
                                            model: panelInfo ? panelInfo.launchers.slice(0, previewCanvas.visibleLaunchers) : []
                                            delegate: Rectangle {
                                                width: Math.min(previewCanvas.iconSize, previewContents.height)
                                                height: width
                                                radius: previewCanvas.iconRadius
                                                color: palette.highlight
                                                opacity: 0.75
                                                ToolTip.visible: horizontalMouse.containsMouse
                                                ToolTip.text: modelData + "\n" + previewCanvas.ownerDescription
                                                MouseArea { id: horizontalMouse; anchors.fill: parent; hoverEnabled: true }
                                            }
                                        }
                                    }
                                    Row {
                                        visible: !previewCanvas.vertical
                                        x: previewContents.contentStart("right", width)
                                        anchors.verticalCenter: parent.verticalCenter
                                        spacing: previewCanvas.itemSpacing
                                        Rectangle {
                                            width: Math.min(previewContents.trayIconSize, previewContents.height)
                                            height: width
                                            radius: 3
                                            color: palette.mid
                                            opacity: 0.65
                                            ToolTip.visible: horizontalTrayHover.containsMouse
                                            ToolTip.text: "Live runtime uses registered StatusNotifier items"
                                            MouseArea { id: horizontalTrayHover; anchors.fill: parent; hoverEnabled: true }
                                        }
                                    }
                                }
                            }
                        }
                        Label { text: "Ordered panel element map"; visible: !!panelInfo && panelInfo.elements.length > 0; font.bold: true; Layout.fillWidth: true }
                        Flow {
                            Layout.fillWidth: true
                            width: parent.width
                            spacing: 5
                            visible: !!panelInfo && panelInfo.elements.length > 0
                            Repeater {
                                model: panelInfo ? panelInfo.elements : []
                                delegate: Rectangle {
                                    required property var modelData
                                    color: palette.button
                                    border.color: palette.mid
                                    radius: 4
                                    implicitHeight: 28
                                    implicitWidth: elementLabel.implicitWidth + 18
                                    Label {
                                        id: elementLabel
                                        anchors.centerIn: parent
                                        text: modelData.type === "spacer" ? "↔ " + modelData.label : modelData.label
                                        font.pixelSize: 11
                                    }
                                    ToolTip.visible: elementHover.hovered
                                    ToolTip.text: modelData.type + (modelData.plugin ? "\n" + modelData.plugin : "") + "\nLayout preview"
                                    HoverHandler { id: elementHover }
                                }
                            }
                        }
                        Label { text: "Preview: colored squares represent pinned launchers and +N indicates overflow. Start the definition to see live tasks and tray items."; wrapMode: Text.Wrap; Layout.fillWidth: true; color: palette.text }
                        Label {
                            text: previewCanvas.ownerDescription
                            color: previewCanvas.owningGroups.length ? palette.highlight : palette.mid
                            wrapMode: Text.Wrap
                            Layout.fillWidth: true
                        }
                            Rectangle { height: 1; Layout.fillWidth: true; color: palette.mid }
                            Label { text: "Sync groups for this taskbar"; font.pixelSize: 18; font.bold: true }
                            Label { text: "Change membership here without switching pages."; color: palette.text; wrapMode: Text.Wrap; Layout.fillWidth: true }
                            Repeater {
                                model: manager.groups
                                delegate: Frame {
                                    required property var modelData
                                    Layout.fillWidth: true
                                    ColumnLayout {
                                        width: parent.width
                                        RowLayout {
                                            Layout.fillWidth: true
                                            CheckBox {
                                                id: membership
                                                text: modelData.name
                                                enabled: !!panelInfo
                                                checked: !!panelInfo && modelData.members.includes(selectedPanel)
                                                Layout.fillWidth: true
                                                ToolTip.visible: hovered
                                                ToolTip.text: "Controls: " + modelData.properties.join(", ")
                                                onClicked: {
                                                    let members = Array.from(modelData.members)
                                                    if (checked && !members.includes(selectedPanel)) members.push(selectedPanel)
                                                    if (!checked) members = members.filter(id => id !== selectedPanel)
                                                    if (!manager.setGroupMembers(modelData.id, members)) checked = !checked
                                                }
                                            }
                                            Button {
                                                text: "Sync now"
                                                enabled: membership.checked && modelData.members.length > 1 && modelData.properties.length > 0
                                                onClicked: window.confirmSync(modelData)
                                                ToolTip.visible: hovered
                                                ToolTip.text: "Review which settings will be copied"
                                            }
                                        }
                                        Label { text: "Shared settings: " + modelData.properties.join(", "); color: palette.text; Layout.fillWidth: true; wrapMode: Text.Wrap }
                                    }
                                }
                            }
                            Label { text: "Each domain can belong to only one group per panel, preventing competing owners."; color: palette.mid; Layout.fillWidth: true; wrapMode: Text.Wrap }
                            Item { Layout.fillHeight: true }
                        }
                    }
                }
                ScrollView {
                    clip: true
                    ColumnLayout {
                        width: parent.width
                        spacing: 12
                        Label { text: "Sync-group inspector"; font.pixelSize: 23; font.bold: true }
                        Label { text: groupInfo ? groupInfo.id : "Select a group"; color: palette.mid }
                        TextField { id: groupName; Layout.fillWidth: true; text: groupInfo ? groupInfo.name : ""; placeholderText: "Group name" }
                        Button { text: "Rename group"; enabled: !!groupInfo; onClicked: manager.renameGroup(selectedGroup, groupName.text) }
                        Label { text: "Group members"; font.bold: true }
                        Repeater {
                            model: manager.panels
                            delegate: CheckBox {
                                required property var modelData
                                text: modelData.name
                                checked: !!groupInfo && groupInfo.members.includes(modelData.id)
                                onClicked: {
                                    if (!groupInfo) return
                                    let updated = Array.from(groupInfo.members)
                                    if (checked && !updated.includes(modelData.id)) updated.push(modelData.id)
                                    if (!checked) updated = updated.filter(x => x !== modelData.id)
                                    if (!manager.setGroupMembers(selectedGroup, updated)) checked = !checked
                                }
                            }
                        }
                        Label { text: "Synchronized domains"; font.bold: true }
                        Repeater {
                            model: [
                                { label: "Pinned launchers", domain: "launchers" },
                                { label: "Background, accent and corners", domain: "style" },
                                { label: "Edge and thickness", domain: "geometry" },
                                { label: "Length, alignment, floating and visibility", domain: "behavior" },
                                { label: "Region boundaries and alignment", domain: "regions" },
                                { label: "Ordered panel elements", domain: "elements" }
                            ]
                            delegate: CheckBox {
                                required property var modelData
                                text: modelData.label
                                checked: !!groupInfo && groupInfo.properties.includes(modelData.domain)
                                enabled: !!groupInfo
                                onClicked: {
                                    if (!groupInfo) return
                                    let updated = Array.from(groupInfo.properties)
                                    if (checked && !updated.includes(modelData.domain)) updated.push(modelData.domain)
                                    if (!checked) updated = updated.filter(x => x !== modelData.domain)
                                    if (!updated.length || !manager.setGroupProperties(selectedGroup, updated)) checked = !checked
                                }
                            }
                        }
                        RowLayout {
                            Button { text: "Sync from selected taskbar"; enabled: !!groupInfo && !!panelInfo && groupInfo.members.includes(selectedPanel) && groupInfo.members.length > 1 && groupInfo.properties.length > 0; onClicked: window.confirmSync(groupInfo) }
                            Button { text: "Remove group"; enabled: !!groupInfo; onClicked: { manager.removeGroup(selectedGroup); selectedGroup = manager.groups.length ? manager.groups[0].id : "" } }
                        }
                        Item { Layout.fillHeight: true }
                    }
                }
                ScrollView {
                    clip: true
                    ColumnLayout {
                        width: parent.width
                        spacing: 14
                        Label { text: "All displays"; font.pixelSize: 23; font.bold: true }
                        Label { text: "A layout preview of detected displays and their Another KDE Plasma Taskbar definitions. Click a taskbar to edit it."; wrapMode: Text.Wrap; Layout.fillWidth: true; color: palette.text }
                        RowLayout {
                            Layout.fillWidth: true
                            Label { text: "Drag display previews to arrange them (session-only)."; Layout.fillWidth: true; color: palette.mid }
                            Button { text: "Reset arrangement"; onClicked: window.resetDisplayPositions() }
                        }
                        Item {
                            Layout.fillWidth: true
                            implicitHeight: 440
                            Repeater {
                                model: manager.displayNames
                                delegate: Rectangle {
                                    id: displayCard
                                    required property string modelData
                                    required property int index
                                    width: 292; height: 190
                                    x: window.displayPositions[index]?.x ?? 12 + (index % 2) * 318
                                    y: window.displayPositions[index]?.y ?? 10 + Math.floor(index / 2) * 220
                                    radius: 7
                                    color: palette.button
                                    border.color: palette.mid
                                    z: displayDrag.active ? 10 : 0
                                    Text { text: displayCard.modelData + "  ⋮⋮"; color: palette.buttonText; anchors.left: parent.left; anchors.leftMargin: 12; anchors.top: parent.top; anchors.topMargin: 7 }
                                    DragHandler {
                                        id: displayDrag
                                        target: displayCard
                                        onActiveChanged: {
                                            if (!active) {
                                                let a = window.displayPositions.slice()
                                                a[displayCard.index] = { x: Math.max(0, displayCard.x), y: Math.max(0, displayCard.y) }
                                                window.displayPositions = a
                                            }
                                        }
                                    }
                                    Rectangle {
                                        id: monitorCanvas
                                        x: 9; y: 34; width: parent.width - 18; height: 120
                                        radius: 5; color: palette.base; border.color: palette.mid
                                        Repeater {
                                            model: manager.panels.filter(p => p.display === displayCard.modelData)
                                            delegate: Rectangle {
                                                required property var modelData
                                                readonly property bool vertical: modelData.edge === "left" || modelData.edge === "right"
                                                readonly property int barThickness: Math.max(5, Math.min(20, Math.round(modelData.height / 4)))
                                                readonly property int edgeSlot: manager.panels.filter(p => p.display === modelData.display && p.edge === modelData.edge).findIndex(p => p.id === modelData.id)
                                                readonly property int edgeOffset: Math.max(0, edgeSlot) * (barThickness + 3)
                                                width: vertical ? barThickness : monitorCanvas.width - 16
                                                height: vertical ? monitorCanvas.height - 16 : barThickness
                                                x: modelData.edge === "left" ? 8 + edgeOffset : modelData.edge === "right" ? monitorCanvas.width - width - 8 - edgeOffset : 8
                                                y: modelData.edge === "top" ? 8 + edgeOffset : modelData.edge === "bottom" ? monitorCanvas.height - height - 8 - edgeOffset : 8
                                                radius: 3
                                                color: selectedPanel === modelData.id ? palette.highlight : palette.mid
                                                ToolTip.visible: barHover.containsMouse
                                                ToolTip.text: modelData.name + " (" + modelData.edge + ")"
                                                MouseArea {
                                                    id: barHover; anchors.fill: parent; hoverEnabled: true
                                                    onClicked: { selectedPanel = modelData.id; allDisplays = false }
                                                }
                                            }
                                        }
                                    }
                                    Text {
                                        anchors.bottom: parent.bottom; anchors.horizontalCenter: parent.horizontalCenter
                                        anchors.bottomMargin: 8; color: palette.buttonText
                                        text: manager.panels.filter(p => p.display === displayCard.modelData).length + " panel definitions"
                                    }
                                }
                            }
                        }
                        Item { Layout.fillHeight: true }
                    }
                }
            }
        }
        }
    }
}
