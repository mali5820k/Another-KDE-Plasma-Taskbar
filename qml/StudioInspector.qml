// SPDX-License-Identifier: MIT
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs
import "Presentation.js" as Presentation

Item {
    id: ins
    objectName: "studioInspector"
    readonly property alias linkDialog: linkConfirm
    readonly property alias groupDialog: groupConfirm
    required property var workspace
    required property var backend
    required property var store
    required property var provider
    required property var catalog
    required property var apps
    required property var desktopAppearance
    readonly property alias themeFileControl: themeFile
    readonly property alias clearConfirmControl: clearConfirm
    readonly property alias reloadConfirmControl: reloadConfirm
    readonly property alias removeGroupDialogControl: removeGroupDialog
    readonly property alias assetControl: asset
    readonly property alias fontDialogControl: fontDialog
    readonly property alias exportFileControl: exportFile
    readonly property alias portableControl: portable
    readonly property alias publishDialogControl: publishDialog
    readonly property var selectedPanel: workspace.panel
    readonly property var theme: Presentation.popupColors(selectedPanel?.style, {}, workspace.panelAccent)
    readonly property var popupTheme: Presentation.popupColors(selectedPanel?.style, workspace.options, workspace.panelAccent)
    readonly property var selectedElement: workspace.element
    readonly property var selectedRegion: workspace.region
    readonly property var selectedNode: workspace.node
    readonly property int regionIndex: selectedPanel?.regions.findIndex(item => item.id === selectedRegion?.id) ?? -1
    readonly property var following: selectedPanel?.regions[regionIndex + 1]
    readonly property bool nativeItem: ["menu", "tray", "launchers"].includes(selectedElement?.type)
    readonly property bool textNode: ["text", "button", "popup"].includes(selectedNode.type)
    readonly property bool menuLayout: workspace.menuScope && workspace.menuSection !== "entry" && !(workspace.editingContent && workspace.path)
    readonly property bool repeating: (workspace.menuScope && !workspace.editingContent) || ["tray", "launchers"].includes(selectedElement?.type)
    property string tab: "Layout"
    FileDialog {
        id: themeFile
        nameFilters: ["Panel theme (*.json)"]
        defaultSuffix: "json"
        onAccepted: {
            if (fileMode === FileDialog.SaveFile)
                ins.backend.exportTheme(ins.selectedPanel.id, selectedFile);
            else
                ins.backend.importTheme(ins.selectedPanel.id, selectedFile);
        }
    }
    readonly property var source: current === "Sync" ? selectedElement : null
    readonly property var assignedGroup: workspace.syncGroupFor(source?.syncId)
    property var choices: ({})
    // Respect existing links first. For a new link, an explicit choice wins
    // over a matching ID. Multiple remaining candidates require a user choice.
    readonly property var targets: {
        if (!source || !group || !group.members.includes(selectedPanel.id)) return [];
        return workspace.panels.filter(peer => peer.id !== selectedPanel.id && group.members.includes(peer.id)).map(peer => {
            const items = peer.elements.filter(e => e.type === source.type && e.plugin === source.plugin &&
                (!e.syncId || e.syncId === source.syncId || (e.id === source.id &&
                    (group.id ? group.links.includes(e.syncId) : !ins.backend.groups.some(g => g.links.includes(e.syncId))))));
            const existing = items.find(item => !!item.syncId && item.syncId === source.syncId);
            const selected = existing || items.find(e => e.id === choices[peer.id]) || items.find(e => e.id === source.id) || (items.length === 1 ? items[0] : null);
            return {panel: peer, items, selected, existing: !!existing};
        });
    }
    readonly property bool canAssign: targets.length > 0 && targets.every(t => !!t.selected)
        && (assignedGroup?.id !== group?.id || targets.some(t => !t.existing))
    function inspectSync(id, toggle) {
        choices = {};
        if (assignedGroup) groupIndex = ins.syncGroups.findIndex(g => g.id === assignedGroup.id);
        else if (!group?.members.includes(selectedPanel?.id))
            groupIndex = Math.max(0, ins.syncGroups.findIndex(g => g.members.includes(selectedPanel?.id)));
        if (scroll?.contentItem) scroll.contentItem.contentY = 0;
        if (!toggle || !source) return;
        if (source.syncId) {
            ins.backend.unlinkComponent(selectedPanel.id, id);
            workspace.notice = "Unlinked in draft · Undo to restore";
        } else if (canAssign) {
            assignment.open();
        }
    }
    onGroupIndexChanged: choices = ({})
    readonly property string scopeText: workspace.linkedPanels.length > 1 ? "Linked · " + workspace.linkedPanels.length + " panels" : "Local · This component only"
    readonly property var groupChanges: {
        const revision = ins.workspace.panels;
        return current === "Sync" && group?.id && selectedPanel ? ins.backend.groupPreview(group.id, selectedPanel.id) : [];
    }
    onCurrentChanged: if (scroll?.contentItem) scroll.contentItem.contentY = 0
    property int groupIndex: 0
    readonly property var syncGroups: [workspace.defaultSyncGroup].concat(ins.backend.groups)
    readonly property var group: syncGroups[groupIndex] || null
    // A menu section edits the launcher itself. Only its item template and
    // custom children expose the ordinary widget controls.
    readonly property var tabs: {
        if (menuLayout) return ["Menu"];
        if (workspace.desktop) return ["Displays", "Presets"];
        if (!selectedElement) return selectedRegion ? ["Layout"] : ["Layout", "Style", "Behavior", "Sync"];
        const pages = ["Layout", "Style", "Data"];
        if (!nativeItem || workspace.editingContent) pages.push("Actions");
        pages.push("Reuse");
        if (!workspace.menuScope && !workspace.path) pages.push("Sync");
        return pages;
    }
    readonly property string current: tabs.includes(tab) ? tab : tabs[0]
    readonly property var activeStyle: workspace.simulated ? selectedNode.states?.[workspace.simulated] || {} : selectedNode
    function styleEdit(k, v) {
        if (!workspace.simulated) {
            workspace.patch({
                [k]: v
            });
            return;
        }
        const states = Object.assign({}, selectedNode.states || {});
        states[workspace.simulated] = Object.assign({}, activeStyle, {
            [k]: v
        });
        workspace.patch({
            states
        });
    }
    function toggle(list, key) {
        return list.includes(key) ? list.filter(k => k !== key) : list.concat([key]);
    }
    readonly property alias groupEditor: editGroup
    readonly property var categories: ({
        geometry: "Edge and thickness", behavior: "Length, margins and visibility",
        regions: "Regions and alignment", elements: "All components and overrides",
        style: "Panel colors and artwork", launchers: "Pinned applications"
    })
    readonly property var memberGroups: ins.backend.groups.filter(g => g.members.includes(selectedPanel?.id))
    readonly property var liveMembers: workspace.panels.filter(peer => peer.syncTaskOrder)
    readonly property string liveName: "Live sync · Pins and tray"
    readonly property var componentPeers: {
        if (!selectedPanel) return [];
        const links = new Set((selectedPanel.elements || []).map(e => e.syncId).filter(Boolean));
        return workspace.panels.filter(peer => peer.id !== selectedPanel?.id).map(peer => {
            const count = peer.elements.filter(item => links.has(item.syncId)).length;
            return {name: peer.name, count, all: count === selectedPanel.elements.length && count === peer.elements.length};
        }).filter(peer => peer.count);
    }
    function membershipSummary() {
        if (!selectedPanel) return "";
        const lines = [selectedPanel.syncTaskOrder ? liveName + " (" + liveMembers.length + " panels)" : "Pins and tray · Independent"];
        for (const peer of componentPeers)
            lines.push((peer.all ? "All components linked" : peer.count + " of " + selectedPanel.elements.length + " linked") + " · " + peer.name);
        for (const g of memberGroups) lines.push("Sync group · " + g.name);
        return lines.join("\n");
    }

    Connections {
        target: ins.workspace
        function onPanelIdChanged() {
            ins.groupIndex = Math.max(0, ins.syncGroups.findIndex(g => g.members.includes(ins.workspace.panelId)));
        }
        function onElementIdChanged() {
            if (ins.tab === "Sync" && !ins.workspace.path && !ins.workspace.menuScope)
                ins.inspectSync(ins.workspace.elementId, false);
            else ins.tab = "Layout";
        }
        function onRegionIdChanged() {
            if (ins.selectedRegion && !ins.selectedElement) ins.tab = "Layout";
        }
        function onDesktopChanged() {
            ins.tab = "Layout";
        }
        function onPathChanged() {
            ins.tab = "Layout";
        }
    }
    ColumnLayout {
        anchors.fill: parent
        spacing: 0
        Label {
            visible: ins.workspace.menuScope && ins.workspace.menuSection === "entry"
            text: "All application tiles"
            color: ins.workspace.green
            Layout.leftMargin: 14
            Layout.topMargin: 8
        }
        Label {
            textFormat: Text.PlainText
            text: {
                const studio = ins.workspace;
                if (studio.path && ins.selectedNode.studioName) return ins.selectedNode.studioName;
                if (studio.menuScope && !studio.path) {
                    const name = studio.options.sectionNames?.[studio.menuSection];
                    return name || (ins.menuLayout ? "Menu presentation" : "Template Application Item");
                }
                if (ins.menuLayout) return "Menu presentation";
                if (studio.desktop) return "Desktop";
                if (ins.selectedElement) return studio.path ? studio.titleCase(ins.selectedNode.type) : studio.label(ins.selectedElement);
                if (ins.selectedRegion) return studio.regionLabel(ins.selectedRegion) + " region";
                return ins.selectedPanel?.name || "Panels";
            }
            font.bold: true
            font.pixelSize: 18
            Layout.margins: 14
            Layout.fillWidth: true
            elide: Text.ElideRight
        }
        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 1
            color: ins.workspace.line
        }
        RowLayout {
            Layout.fillWidth: true
            Layout.margins: 7
            spacing: 1
            Repeater {
                model: ins.tabs
                StudioButton {
                    required property string modelData
                    Layout.fillWidth: true
                    Layout.minimumWidth: 0
                    horizontalPadding: 3
                    implicitHeight: 30
                    text: modelData
                    primary: ins.current === modelData
                    subtle: true
                    font.pixelSize: ins.width < 350 ? 12 : 13
                    objectName: modelData === "Sync" ? "syncPanels" : ""
                    onClicked: {
                        ins.tab = modelData;
                        if (modelData === "Sync") ins.inspectSync(ins.selectedElement?.id || "", false);
                    }
                }
            }
        }
        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 1
            color: ins.workspace.line
        }
        ScrollView {
            id: scroll
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            contentWidth: availableWidth
            ScrollBar.horizontal.policy: ScrollBar.AlwaysOff
            Loader {
                id: body
                width: scroll.availableWidth - 28
                x: 14
                y: 14
                sourceComponent: {
                    if (ins.menuLayout) return menuPage;
                    if (ins.workspace.desktop || ins.current === "Sync") return desktopPage;
                    if (!ins.selectedPanel) return emptyPage;
                    if (ins.selectedElement) return componentPage;
                    return ins.selectedRegion ? regionPage : panelPage;
                }
                onLoaded: scroll.contentItem.contentY = 0
            }
            contentHeight: body.height + 42
        }
    }
    Component {
        id: emptyPage
        InspectorControls.Full {
            text: "New panel"
            onClicked: ins.workspace.prompt("New panel")
        }
    }
    Component {
        id: panelPage
        InspectorPanel { inspector: ins }
    }
    Component {
        id: regionPage
        InspectorOptions {
            InspectorControls.Pick {
                caption: "Alignment"
                choices: ["start", "center", "end", "stretch"]
                choice: ins.selectedRegion?.alignment || ""
                onEdited: v => ins.backend.updateRegion(ins.selectedPanel.id, ins.regionIndex, ins.selectedRegion.end, v)
            }
            InspectorControls.NumberField {
                visible: !!ins.following && ins.following.start === ins.selectedRegion?.end
                caption: "End"
                unit: "%"
                low: Math.floor((ins.selectedRegion?.start || 0) / 100) + 1
                high: Math.ceil((ins.following?.end || 10000) / 100) - 1
                amount: (ins.selectedRegion?.end || 0) / 100
                onEdited: v => ins.backend.updateRegion(ins.selectedPanel.id, ins.regionIndex, v * 100, ins.selectedRegion.alignment)
            }
            InspectorControls.Tint {
                accent: ins.workspace.panelAccent
                caption: "Background"
                value: ins.selectedRegion?.background || "#00000000"
                onEdited: v => ins.backend.updateRegion(ins.selectedPanel.id, ins.regionIndex, ins.selectedRegion.end, ins.selectedRegion.alignment, v)
            }
            InspectorControls.Note {
                text: "Span  " + (ins.selectedRegion?.start || 0) / 100 + "% – " + (ins.selectedRegion?.end || 0) / 100 + "%"
            }
            InspectorControls.Note {
                text: "Drag a percentage marker to resize adjacent regions. Drop components here from the library or hierarchy."
            }
            InspectorControls.Full {
                text: "Edit panel"
                onClicked: ins.workspace.select()
            }
        }
    }
    Component {
        id: desktopPage
        InspectorDesktop { inspector: ins }
    }
    readonly property alias bulkDialog: bulk
    Dialog {
        id: bulk
        parent: Overlay.overlay
        anchors.centerIn: parent
        modal: true
        width: Math.min(420, parent.width - 30)
        property string region
        property string branchName
        property bool unlink
        property int selected: 0
        readonly property var groups: ins.syncGroups.filter(g => g.members.includes(ins.selectedPanel?.id) && g.members.length > 1)
        readonly property var group: groups[selected]
        readonly property var plan: visible && ins.selectedPanel && (unlink || group) ? ins.backend.syncBranch(ins.selectedPanel.id, region, group?.id || "", unlink, false) : ({})
        function begin(id, name, remove) {
            region = id;
            branchName = name;
            unlink = remove;
            selected = Math.max(0, groups.findIndex(g => g.id === ins.group?.id));
            open();
        }
        title: unlink ? "Stop syncing components?" : "Sync both ways?"
        contentItem: ColumnLayout {
            spacing: 10
            Label {
                Layout.fillWidth: true
                font.bold: true
                textFormat: Text.PlainText
                text: bulk.branchName
                elide: Text.ElideRight
            }
            StudioCombo {
                visible: !bulk.unlink && bulk.groups.length > 0
                Layout.fillWidth: true
                Accessible.name: "Destination sync group"
                model: bulk.groups.map(g => g.id ? g.name : "Default · All panels")
                currentIndex: bulk.selected
                onActivated: i => bulk.selected = i
            }
            InspectorControls.Note {
                visible: !bulk.unlink && !!bulk.group
                text: ins.workspace.panels.filter(p => bulk.group?.members.includes(p.id)).map(p => p.name).join("  ↔  ")
            }
            InspectorControls.Note {
                text: bulk.plan.error || (bulk.unlink
                    ? "Each panel keeps its current settings. Future edits to these components stay on this panel. Pin and tray order are managed separately."
                    : "Edit any of these panels to update the others. Each keeps its own layout.\n\n"
                      + "Start with the settings and actions on " + ins.selectedPanel?.name + " for "
                      + bulk.plan.changed + (bulk.plan.changed === 1 ? " component." : " components.")
                      + (bulk.plan.added ? " Missing components will be added (" + bulk.plan.added + ")." : "")
                      + " Existing links stay in place.")
            }
            InspectorControls.Full {
                visible: !bulk.unlink
                text: "New sync group…"
                onClicked: {
                    editGroup.begin(null);
                    editGroup.members = [ins.selectedPanel.id];
                }
            }
            RowLayout {
                Layout.fillWidth: true
                InspectorControls.Full { text: "Cancel"; onClicked: bulk.reject() }
                InspectorControls.Full {
                    objectName: "confirmBranchSync"
                    text: bulk.unlink ? "Stop syncing" : "Sync both ways"
                    enabled: !!bulk.plan.changed
                    primary: true
                    onClicked: bulk.accept()
                }
            }
        }
        onAccepted: {
            const result = ins.backend.syncBranch(ins.selectedPanel.id, region, group?.id || "", unlink, true);
            ins.workspace.notice = result.error || (unlink ? "Components unlinked" : "Components linked") + " · Apply to publish";
        }
    }
    readonly property alias assignmentDialog: assignment
    Dialog {
        id: assignment
        parent: Overlay.overlay
        anchors.centerIn: parent
        width: 420
        title: "Sync both ways?"
        modal: true
        standardButtons: Dialog.Ok | Dialog.Cancel
        contentItem: Label {
            wrapMode: Text.Wrap
            textFormat: Text.PlainText
            text: "Use " + (ins.source ? ins.workspace.label(ins.source) : "") + " from " + (ins.selectedPanel?.name || "") +
                  " in “" + (ins.group?.name || "") + "”? This replaces matching settings and actions on " +
                  ins.targets.map(t => t.panel.name).join(", ") + ". Future edits work both ways. Positions stay local." +
                  (ins.source?.syncId ? " This component will leave its previous link." : "")
        }
        onAccepted: {
            const peers = {};
            if (!ins.canAssign) return;
            for (const target of ins.targets) peers[target.panel.id] = target.selected.id;
            ins.workspace.notice = ins.backend.assignComponentGroup(ins.selectedPanel.id, ins.source.id, ins.group.id, peers)
                ? "Component linked in draft · Apply to publish" : "Could not assign component. Check the matches.";
        }
    }
    Dialog {
        id: removeGroupDialog
        parent: Overlay.overlay
        anchors.centerIn: parent
        modal: true
        width: 400
        title: "Remove group?"
        standardButtons: Dialog.Ok | Dialog.Cancel
        contentItem: InspectorControls.Note { text: "Remove “" + (ins.group?.name || "") + "” and unlink its components? Each panel keeps its settings." }
        onAccepted: {
            if (ins.group) ins.backend.removeGroup(ins.group.id);
            ins.groupIndex = 0;
        }
    }
    Dialog {
        id: editGroup
        parent: Overlay.overlay
        anchors.centerIn: parent
        width: Math.min(440, parent.width - 30)
        height: Math.min(620, parent.height - 28)
        modal: true
        title: key ? "Edit sync group" : "New sync group"
        property string key
        property var members: []
        property var fields: []
        property string error
        function begin(g) {
            key = g?.id || "";
            groupName.text = g?.name || "";
            members = g?.members || [];
            fields = g?.properties || [];
            error = "";
            open();
            groupName.forceActiveFocus();
            groupScroll.contentItem.contentY = 0;
        }
        contentItem: ColumnLayout {
            StudioField {
                id: groupName
                objectName: "syncGroupName"
                Layout.fillWidth: true
                placeholderText: "Group name"
            }
            InspectorControls.Note { text: "Choose at least two panels. Use the Sync column to share components both ways. Removing a panel keeps its settings." }
            ScrollView {
                id: groupScroll
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                contentWidth: availableWidth
                ColumnLayout {
                    width: groupScroll.availableWidth
                    Label { text: "Members"; font.bold: true }
                    Repeater {
                        model: ins.workspace.panels
                        StudioCheck {
                            required property var modelData
                            Layout.fillWidth: true
                            text: modelData.name + " · " + modelData.display
                            checked: editGroup.members.includes(modelData.id)
                            onClicked: editGroup.members = ins.toggle(editGroup.members, modelData.id)
                        }
                    }
                    InspectorControls.Section { id: extras; caption: "Optional one-time copy settings"; open: false }
                    Repeater {
                        model: extras.open ? Object.keys(ins.categories) : []
                        StudioCheck {
                            required property string modelData
                            Layout.fillWidth: true
                            text: ins.categories[modelData]
                            checked: editGroup.fields.includes(modelData)
                            onClicked: editGroup.fields = ins.toggle(editGroup.fields, modelData)
                        }
                    }
                }
            }
            InspectorControls.Note { visible: !!editGroup.error; text: editGroup.error; color: "#ffbc89" }
            RowLayout {
                StudioButton { text: "Cancel"; onClicked: editGroup.reject() }
                Item { Layout.fillWidth: true }
                StudioButton {
                    objectName: "saveSyncGroup"
                    text: "Save group"
                    primary: true
                    enabled: !!groupName.text.trim() && editGroup.members.length >= 2 && (!bulk.visible || editGroup.members.includes(ins.selectedPanel.id))
                    onClicked: {
                        const key = ins.backend.saveGroup(editGroup.key, groupName.text, editGroup.members, editGroup.fields);
                        if (!key) {
                            editGroup.error = "Check for settings already assigned to another group on these panels.";
                            return;
                        }
                        ins.groupIndex = ins.syncGroups.findIndex(g => g.id === key);
                        if (bulk.visible)
                            bulk.selected = bulk.groups.findIndex(g => g.id === key);
                        editGroup.accept();
                        ins.workspace.notice = "Group saved · Select a component to sync";
                    }
                }
            }
        }
    }
    Dialog {
        id: linkConfirm
        objectName: "linkConfirm"
        property string source
        property string element
        property string target
        property string peerId
        property string summary
        title: "Keep components in sync?"
        parent: Overlay.overlay
        anchors.centerIn: parent
        modal: true
        width: 420
        standardButtons: Dialog.Ok | Dialog.Cancel
        contentItem: Label { wrapMode: Text.Wrap; textFormat: Text.PlainText; text: linkConfirm.summary }
        onAccepted: ins.workspace.notice = ins.backend.linkComponent(source, element, target, peerId)
                    ? "Linked in draft · Apply to publish" : "Could not link. Check the selected components."
    }
    Dialog {
        id: groupConfirm
        title: "Copy group into draft?"
        parent: Overlay.overlay
        anchors.centerIn: parent
        width: 460
        modal: true
        standardButtons: Dialog.Ok | Dialog.Cancel
        contentItem: ScrollView {
            implicitHeight: Math.min(380, changes.implicitHeight)
            clip: true
            contentWidth: availableWidth
            ColumnLayout {
                id: changes
                width: parent.width
                Repeater {
                    model: ins.groupChanges
                    ColumnLayout {
                        required property var modelData
                        Layout.fillWidth: true
                        InspectorControls.Note { text: parent.modelData.name; font.bold: true; color: ins.workspace.green }
                        InspectorControls.Note { text: parent.modelData.added + " added · " + parent.modelData.replaced + " changed · " + parent.modelData.removed + " removed" }
                        InspectorControls.Note {
                            visible: !!parent.modelData.overrides || !!parent.modelData.detached
                            text: "Will replace " + parent.modelData.overrides + " local overrides and detach " + parent.modelData.detached + " component links."
                            color: "#ffbf80"
                        }
                    }
                }
            }
        }
        onAccepted: if (ins.group && ins.selectedPanel && ins.backend.syncGroup(ins.group.id, ins.selectedPanel.id))
            ins.workspace.notice = "Group copied into draft · Apply to publish"
    }
    Dialog {
        id: reloadConfirm
        parent: Overlay.overlay
        anchors.centerIn: parent
        modal: true
        title: "Discard edits and reload from disk?"
        standardButtons: Dialog.Ok | Dialog.Cancel
        onAccepted: {
            if (ins.backend.reloadLayout())
                ins.workspace.select();
        }
    }
    Dialog {
        id: clearConfirm
        width: 380
        parent: Overlay.overlay
        anchors.centerIn: parent
        modal: true
        title: "Clear saved files?"
        standardButtons: Dialog.Ok | Dialog.Cancel
        Label {
            width: 350
            wrapMode: Text.Wrap
            text: ins.backend.savedFiles.join("\n")
        }
        onAccepted: if (ins.backend.clearSavedFiles())
            ins.workspace.select()
    }
    Component {
        id: menuPage
        InspectorMenu { inspector: ins }
    }
    Component {
        id: componentPage
        InspectorOptions {
            InspectorControls.Pick {
                visible: ins.current === "Layout" && ins.workspace.editingContent && !!ins.workspace.path && !ins.workspace.path.includes("/")
                caption: "Position"
                choices: ["header", "search", "categories", "favorites", "grid", "footer"]
                names: ["Above header", "Above search", "Above categories", "Above favorites", "Above apps", "Below apps"]
                choice: ins.selectedNode.menuSlot || "header"
                onEdited: v => ins.workspace.patch({menuSlot: v})
            }
            InspectorControls.Note {
                text: ins.scopeText + (ins.workspace.editingContent ? " · Once in menu" : ins.workspace.menuScope ? " · All application tiles" : ins.repeating ? " · All items" : "")
            }
            InspectorLayout { inspector: ins }
            InspectorControls.Pick {
                visible: ins.current === "Style"
                caption: "Preview state"
                choices: ["normal", "hover", "pressed"].concat(ins.selectedElement?.type === "launchers" ? ["running", "active", "attention", "focused", "disabled"] : ins.selectedElement?.type === "tray" ? ["attention", "focused"] : ins.workspace.menuScope || ins.selectedNode.type === "button" ? ["focused"] : [])
                choice: ins.workspace.simulated || "normal"
                onEdited: v => ins.workspace.simulated = v === "normal" ? "" : v
            }
            InspectorStyle { inspector: ins }
            InspectorData { inspector: ins }
            InspectorActions { inspector: ins }
            InspectorReuse { inspector: ins }
        }
    }
    FontDialog {
        id: fontDialog
        onAccepted: ins.workspace.patch({
            fontFamily: selectedFont.family,
            bold: selectedFont.bold
        })
    }
    FileDialog {
        id: asset
        nameFilters: ["Images (*.jpg *.png *.webp *.gif *.svg *.jpeg)"]
        onAccepted: ins.workspace.patch({
            source: selectedFile.toString()
        })
    }
    FileDialog {
        id: portable
        fileMode: FileDialog.SaveFile
        defaultSuffix: "akptwidget"
        nameFilters: ["Portable widget (*.akptwidget)"]
        onAccepted: {
            const id = ins.workspace.sharedId && !ins.store.factory(ins.workspace.sharedId).root ? ins.workspace.sharedId : "custom." + ins.selectedElement.id;
            ins.workspace.notice = ins.store.exportPackage(selectedFile, id, ins.workspace.rootNode) ? "Package exported" : ins.store.error;
        }
    }
    FileDialog {
        id: exportFile
        fileMode: FileDialog.SaveFile
        defaultSuffix: "json"
        onAccepted: if (ins.store.editRoot(ins.workspace.rootNode) && !ins.store.exportWidget(selectedFile))
            ins.workspace.notice = ins.store.error
    }
    Dialog {
        id: publishDialog
        width: 380
        parent: Overlay.overlay
        anchors.centerIn: parent
        modal: true
        title: "Publish to all linked instances now?"
        standardButtons: Dialog.Ok | Dialog.Cancel
        Label {
            text: ins.workspace.sharedId + "\nCurrent layout: " + ins.workspace.publishedPanels.map(p => p.name).join(", ") + "\nOther layouts using this widget can also change."
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
            width: 350
        }
        onAccepted: {
            if (ins.store.publish(ins.workspace.sharedId, ins.workspace.rootNode, ins.workspace.baseline)) {
                ins.workspace.baseline = ins.store.load(ins.workspace.sharedId);
                ins.backend.setPresentation(ins.selectedPanel.id, ins.selectedElement.id, {});
                ins.workspace.notice = "Shared widget published";
            } else
                ins.workspace.notice = ins.store.error;
        }
    }
}
