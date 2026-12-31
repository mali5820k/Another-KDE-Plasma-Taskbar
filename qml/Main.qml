// SPDX-License-Identifier: MIT
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "Presentation.js" as Presentation

ApplicationWindow {
    id: studio
    title: "Another KDE Plasma Taskbar Manager — Panel Studio"
    visible: true
    width: Qt.application.arguments.includes("--wide") ? 1480 : Qt.application.arguments.includes("--compact") ? 1024 : Math.min(1480, Math.max(1024, Screen.width - 60))
    height: Qt.application.arguments.includes("--wide") ? 930 : Qt.application.arguments.includes("--compact") ? 700 : Math.min(930, Math.max(720, Screen.height - 100))
    minimumWidth: 960
    minimumHeight: 640
    readonly property color pane: "#1f2227"
    readonly property color floorColor: "#15171b"
    readonly property color muted: "#b4bbc2"
    readonly property color line: "#363b43"
    readonly property color green: "#98dba2"
    color: pane
    font.pixelSize: 14
    palette.window: pane
    palette.base: "#181b20"
    palette.button: "#2a2e35"
    palette.mid: "#686e76"
    palette.dark: line
    palette.light: line
    readonly property color ink: "#f3f5f6"
    palette.text: ink
    palette.buttonText: ink
    palette.windowText: ink
    palette.highlight: green
    palette.highlightedText: "#102012"
    palette.placeholderText: muted
    // Keep selection by stable IDs across manager model resets. Only the
    // nested path is positional, relative to the selected template root.
    property string panelId: ""
    function drag(active, entry, source, point) {
        if (!active) {
            ghost.Drag.drop();
            ghost.visible = false;
            return;
        }
        const p = source.mapToItem(contentItem, point);
        ghost.entry = entry;
        ghost.x = p.x;
        ghost.y = p.y;
        ghost.visible = true;
    }
    Rectangle {
        id: ghost
        property var entry: ({})
        visible: false
        z: 100
        Drag.active: visible
        Drag.source: ghost
        color: studio.green
        radius: 5
        width: caption.width + 20
        height: 32
        opacity: .85
        Label {
            id: caption
            anchors.centerIn: parent
            text: ghost.entry.name || ""
            color: studio.palette.highlightedText
        }
    }
    readonly property alias libraryDialog: library.dialog
    readonly property var panels: manager.panels
    readonly property int startCount: panels.filter(p => !manager.runtimePanelIds.includes(p.id) && !manager.pendingPanelIds.includes(p.id)).length
    readonly property var linkedPanels: element?.syncId ? panels.filter(p => p.elements.some(e => e.syncId === element.syncId)) : []
    readonly property var publishedPanels: sharedId ? panels.filter(p => p.elements.some(e =>
        (e.type === "clock" ? "org.akpt.clock" : e.plugin) === sharedId &&
        (!e.presentation?.type || (element?.syncId && e.syncId === element.syncId) ||
         (p.id === panel.id && e.id === elementId)))) : []
    readonly property var panel: panels.find(p => p.id === panelId) || panels[0] || null
    property string regionId: ""
    property string elementId: ""
    property int previewCount: 0
    property string path: ""
    property bool desktop: false
    property bool isolated: Qt.application.arguments.includes("--widget-studio")
    property bool guides: true
    readonly property alias previewItem: canvas.previewItem
    function trayPosition() { return canvas.trayPosition() }
    property string simulated: ""
    property var hoverExample: null
    onSimulatedChanged: if (simulated !== "hover") hoverExample = null
    property string notice: ""
    property var baseline: ({})
    readonly property var element: panel?.elements.find(e => e.id === elementId) || null
    readonly property var region: panel?.regions.find(r => r.id === (element?.regionId || regionId)) || null
    property string menuSection: "container"
    property bool menuEditing: false
    readonly property bool menuScope: menuEditing && element?.type === "menu"
    readonly property var options: element?.type === "menu" ? Presentation.menuOptions(element.options) : element?.options || ({})
    function openMenuEditor() {
        path = "";
        isolated = true;
        menuSection = "container";
        menuEditing = true;
    }
    function applyMenuStarter(starter) {
        if (!menuScope || !starter) return false;
        // Preserve the user's application template, profile, actions, images and custom children.
        const header = Object.assign({}, options.header, starter.header);
        const settings = Object.assign({favoritesLayout: "strip", searchBottom: false}, starter.layout, {header});
        if (starter.profile) {
            if (!header.user) header.accountName = true;
            if (!header.picture) {
                header.accountPicture = true;
                header.initials = true;
            }
            header.pictureSize = header.pictureSize ?? 40;
            header.pictureSide = header.pictureSide ?? "left";
            settings.powerMenu = true;
            if (!options.sessionActions?.length) settings.sessionActions = Object.keys(Presentation.sessionLabels);
        }
        return changeOptions(settings);
    }
    function changeOptions(delta) {
        const next = Object.assign({}, options, delta);
        for (const k of Object.keys(next))
            if (next[k] === null)
                delete next[k];
        return manager.setOptions(panel.id, element.id, next);
    }
    readonly property var menuContent: options.content ?? {type: "column", children: []}
    readonly property var entryTemplate: Presentation.applicationItem(options)
    readonly property bool editingContent: menuScope && menuSection === "content"
    function placeMenuNode(entry, part, targetPath = "") {
        if (!menuScope || (!entry.primitive && !entry.menuPart))
            return;
        // Work on a detached copy so a cross-scope move is a single undoable edit.
        const trees = JSON.parse(JSON.stringify({content: menuContent, entry: entryTemplate}));
        const destination = part === "entry" ? "entry" : "content";
        function at(root, route) {
            return route.split("/").filter(Boolean).reduce((n, i) => n?.children?.[Number(i)], root);
        }
        const root = trees[destination];
        let parent = at(root, targetPath);
        if (!parent)
            return;
        let before = null;
        if (!container(parent)) {
            if (!targetPath) {
                parent = trees[destination] = {type: "row", children: [parent]};
            } else {
                before = parent;
                parent = at(root, parentPath(targetPath));
            }
        }
        let item = {type: entry.type, text: entry.type === "text" ? "Text" : ""};
        if (entry.menuPart) {
            const path = entry.menuPath;
            if (!path || (destination === entry.menuPart && (path === targetPath || targetPath.startsWith(path + "/"))))
                return;
            const old = at(trees[entry.menuPart], parentPath(path));
            if (!old?.children)
                return;
            item = old.children.splice(Number(path.split("/").pop()), 1)[0];
            if (!item)
                return;
        }
        delete item.menuSlot;
        if (destination === "content" && parent === root)
            item.menuSlot = before?.menuSlot || (["container", "content"].includes(part) ? "header" : part);
        if (!parent.children)
            parent.children = [];
        const index = before ? parent.children.indexOf(before) : parent.children.length;
        parent.children.splice(index, 0, item);
        function locate(n, route) {
            if (n === item)
                return route;
            for (let i = 0; i < (n.children || []).length; ++i) {
                const result = locate(n.children[i], route ? route + "/" + i : String(i));
                if (result !== null)
                    return result;
            }
            return null;
        }
        const delta = {[destination]: trees[destination]};
        if (entry.menuPart)
            delta[entry.menuPart] = trees[entry.menuPart];
        if (changeOptions(delta)) {
            menuSection = destination;
            path = locate(trees[destination], "");
            notice = "";
        } else
            notice = "That element does not fit this parent.";
    }
    function storeTemplate(root) {
        return menuScope ? changeOptions({
            [editingContent ? "content" : "entry"]: root
        }) : manager.setPresentation(panel.id, element.id, root);
    }
    readonly property var rootNode: menuScope ? (editingContent ? menuContent : entryTemplate) : element ? templateFor(element) : ({})
    readonly property var node: path.split("/").filter(Boolean).reduce((n, i) => n?.children?.[Number(i)], rootNode) || rootNode
    readonly property bool vertical: panel?.edge === "left" || panel?.edge === "right"
    readonly property string sharedId: element?.type === "clock" ? "org.akpt.clock" : element?.plugin || ""
    readonly property color panelAccent: panel?.style.accent || appearance.accent
    function titleCase(s) {
        return s ? s[0].toUpperCase() + s.slice(1) : "";
    }
    function label(e) {
        if (e.options?.studioName) return e.options.studioName;
        return ({
                menu: "Start menu",
                launchers: "Tasks",
                tray: "System tray",
                clock: "Clock"
            })[e.type] || e.label;
    }
    function regionLabel(r) {
        if (r.name !== "Left" && r.name !== "Right") return r.name;
        return ({
                left: "Start",
                right: "End"
            })[r.id] || r.name;
    }
    function templateFor(e) {
        const version = widgetStore.revision;
        if (e.presentation?.type)
            return e.presentation;
        if (e.type === "clock" || e.type === "widget")
            return widgetStore.load(e.type === "clock" ? "org.akpt.clock" : e.plugin).root || {
                type: "text",
                text: "Missing widget"
            };
        if (e.type === "menu")
            return Presentation.startButton();
        if (e.type === "launchers")
            return { type: "icon", provider: "item" };
        if (e.type === "tray")
            return {
                type: "icon",
                provider: "item",
                size: 18
            };
        return {
            type: e.type
        };
    }
    function select(r = "", e = "", pathValue = "") {
        menuEditing = false;
        const sameInstance = elementId === e && !!e;
        desktop = false;
        regionId = r;
        elementId = e;
        path = pathValue;
        simulated = "";
        notice = "";
        if (!element)
            isolated = false;
        if (!sameInstance)
            baseline = sharedId ? widgetStore.load(sharedId) : ({});
    }
    readonly property var defaultSyncGroup: ({id: "", name: "Default", members: panels.map(p => p.id), properties: []})
    function syncGroupFor(link) {
        if (!link) return null;
        return manager.groups.find(g => g.links.includes(link)) ||
            (panels.every(p => p.elements.some(e => e.syncId === link)) ? defaultSyncGroup : null);
    }
    function toggleSyncBranch(region, name, unlink) {
        inspector.bulkDialog.begin(region, name, unlink);
    }
    function openSync(id = elementId, toggle = false) {
        const item = panel?.elements.find(e => e.id === id);
        select(item?.regionId || "", item?.id || "");
        inspector.tab = "Sync";
        inspector.inspectSync(item?.id || "", toggle);
    }
    function displaySummary(p) {
        if (!p.mirrorDisplays) return p.display;
        const included = manager.displayNames.filter(d => d === p.display || !p.excludedDisplays.includes(d));
        if (included.length === manager.displayNames.length) return "All displays";
        return included.join(", ");
    }
    function choosePanel(id) {
        select();
        panelId = id;
    }
    function change(values) {
        manager.applyPanel(panel.id, Object.assign({}, panel, panel.style, {
            margin: panel.floatingMargin
        }, values));
    }
    function mutate(operation, nextPath) {
        if (!element || !widgetStore.editRoot(rootNode) || !operation() || !storeTemplate(widgetStore.document.root)) {
            notice = widgetStore.error || "Unable to edit this component";
            return;
        }
        path = nextPath;
        notice = "";
    }
    function patch(props) {
        mutate(() => widgetStore.setNode(path, props), path);
    }
    function parentPath(p) {
        return p.slice(0, Math.max(0, p.lastIndexOf("/")));
    }
    function container(n) {
        return ["row", "column", "grid", "popup"].includes(n.type);
    }
    function append(kind) {
        if (menuScope) {
            const parent = container(node) ? path : parentPath(path);
            const slot = editingContent && !parent ? node.menuSlot || "header" : menuSection;
            placeMenuNode({primitive: true, type: kind}, slot, parent);
            return;
        }
        if (!element) {
            notice = "Select a component first";
            return;
        }
        let target = container(node) ? path : parentPath(path);
        if (!container(rootNode)) {
            const wrapped = {
                type: "row",
                children: [rootNode,
                    {
                        type: kind,
                        text: kind === "text" ? "Text" : ""
                    }
                ]
            };
            if (storeTemplate(wrapped))
                path = "1";
            return;
        }
        const parent = target.split("/").filter(Boolean).reduce((n, i) => n.children[Number(i)], rootNode);
        mutate(() => widgetStore.addNode(target, kind), (target ? target + "/" : "") + (parent.children?.length || 0));
    }
    function shiftComponent(delta) {
        if (!element || !region) return;
        const siblings = panel.elements.filter(x => x.regionId === region.id);
        const index = siblings.findIndex(x => x.id === element.id);
        if (index < 0 || index + delta < 0 || index + delta >= siblings.length) return;
        manager.place(panel.id, element.id, region.id, siblings[index + (delta < 0 ? -1 : 2)]?.id || "", false);
    }
    function moveNode(delta) {
        let parts = path.split("/");
        parts.push(Number(parts.pop()) + delta);
        mutate(() => widgetStore.moveNode(path, delta), parts.join("/"));
    }
    function insert(entry, r, before = "") {
        if (entry.primitive) {
            append(entry.type);
            return;
        }
        if (!panel)
            return;
        if (entry.existing) {
            if (entry.existing === before)
                return;
            const id = manager.place(panel.id, entry.existing, r, before, false);
            if (id)
                select(r, id);
        } else {
            const oldIds = panel.elements.map(e => e.id);
            if (manager.addElement(panel.id, entry.type, entry.name, entry.plugin || "", r, before))
                select(r, panel.elements.find(e => !oldIds.includes(e.id)).id);
            else
                notice = "Unable to insert component";
        }
    }
    function duplicate() {
        const id = manager.place(panel.id, element.id, region.id, "", true);
        if (id)
            select(region.id, id);
    }
    function removeSelected() {
        if (path)
            mutate(() => widgetStore.removeNode(path), parentPath(path));
        else if (element) {
            let r = region.id;
            manager.removeElement(panel.id, element.id);
            select(r);
        }
    }
    function prompt(action, targetDisplay = "") {
        if (action === "Clone panel") {
            const displays = manager.displayNames;
            const suggested = targetDisplay || displays.find(d => !panels.some(p => p.display === d))
                || displays.find(d => d !== panel?.display) || panel?.display;
            cloneDisplay.currentIndex = displays.indexOf(suggested);
        }
        nameDialog.action = action;
        nameInput.text = action === "Clone panel" ? panel.name + " copy" : "";
        linkClone.checked = false;
        nameDialog.open();
        nameInput.forceActiveFocus();
        nameInput.selectAll();
    }
    Connections {
        target: manager
        function onPanelRemoved(id) {
            if (studio.panelId === id || !studio.panelId)
                studio.choosePanel(studio.panels[0]?.id || "");
        }
    }
    function requestRemoval() {
        if (!panel)
            return;
        confirmation.targetId = panel.id;
        confirmation.targetName = panel.name + " · " + panel.display;
        confirmation.open();
    }
    function history(redo) {
        if (redo)
            manager.redo();
        else
            manager.undo();
        if (!element)
            select(region?.id || "");
        else
            path = "";
    }
    property var queuedRequests: []
    function handleRequest(request) {
        if (visibility === Window.Minimized)
            showNormal();
        requestActivate();
        if (shortcut.visible) {
            // Never reset a partially filled form or change its destination.
            if (request.pin && request.panel === panel?.id && request.identity === shortcut.identity &&
                request.pid === shortcut.sourcePid)
                return;
            if (!queuedRequests.some(r => r.panel === request.panel && r.pin === request.pin &&
                    r.identity === request.identity && r.pid === request.pid && r.menu === request.menu))
                queuedRequests.push(request);
            return;
        }
        if (request.panel && !panels.some(p => p.id === request.panel)) {
            notice = "This panel is missing from the draft. Undo its removal or reload the layout.";
            return;
        }
        if (request.panel && request.panel !== panel?.id)
            choosePanel(request.panel);
        if (request.pin) {
            const tasks = panel?.elements.find(e => e.type === "launchers");
            if (tasks)
                select(tasks.regionId, tasks.id);
            addApplication(request.identity, request.pid);
        } else if (request.menu) {
            const menu = panel?.elements.find(e => e.id === request.menu && e.type === "menu");
            if (menu) {
                select(menu.regionId, menu.id);
                openMenuEditor();
            }
        }
    }
    Connections {
        target: studioRequests
        function onRequested(request) { studio.handleRequest(request); }
    }
    function addApplication(identity, pid = 0) {
        shortcut.sourcePid = pid;
        shortcut.bundle = pid ? applicationCatalog.appImageInfo(pid) : ({});
        shortcut.identity = identity;
        shortcut.open();
    }
    ShortcutEditor {
        catalog: applicationCatalog
        id: shortcut
        property double sourcePid: 0
        onClosed: Qt.callLater(() => {
            while (!shortcut.visible && studio.queuedRequests.length)
                studio.handleRequest(studio.queuedRequests.shift());
        })
        onRegistered: (id, pin) => {
            if (pin && studio.panel)
                manager.setLaunchers(studio.panel.id, Array.from(studio.panel.launchers).concat(id).join(","));
            studio.notice = pin ? "Shortcut created · Apply the panel to save its pin" : "Shortcut created";
        }
    }
    Component.onCompleted: {
        const args = Qt.application.arguments;
        const requestedPanel = args.find(v => v.startsWith("--panel="))?.slice(8);
        if (requestedPanel || args.includes("--add-shortcut") || args.some(v => v.startsWith("--edit-menu="))) {
            handleRequest({panel: requestedPanel || "", menu: args.find(v => v.startsWith("--edit-menu="))?.slice(12) || "",
                           pin: args.includes("--add-shortcut"), identity: args.find(v => v.startsWith("--associate="))?.slice(12) || "",
                           pid: Number(args.find(v => v.startsWith("--bundle-pid="))?.slice(13) || 0)});
            return;
        }
        if (args.includes("--smoke-test") && args.includes("--sync-preview")) {
            const other = manager.clonePanel(panel.id, "Second panel", panel.display);
            const group = manager.saveGroup("", "Desk displays", [panel.id, other], []);
            manager.assignComponentGroup(panel.id, "clock", group, {[other]: "clock"});
            select("right", "clock");
            openSync();
            return;
        }
        if (Qt.application.arguments.includes("--smoke-test") && Qt.application.arguments.includes("--menu-preview")) {
            const start = panel?.elements.find(e => e.type === "menu");
            if (start) {
                select(start.regionId, start.id);
                openMenuEditor();
                const starter = args.find(arg => arg.startsWith("--starter="));
                if (starter) applyMenuStarter(Presentation.menuStarters[Number(starter.split("=")[1])]);
                if (args.includes("--header-preview")) {
                    menuSection = "header";
                    changeOptions({
                        header: {
                            title: "Applications",

                            user: "Alex",
                            size: 23,
                            align: "left",
                            padding: 8,
                            fill: "#303944",
                            userColor: "#a8d5b7"
                        }
                    });
                }
                const photo = args.find(a => a.startsWith("--avatar="));
                if (photo) {
                    menuSection = "header";
                    changeOptions({header: Object.assign({}, options.header, {picture: photo.slice(9), pictureSide: "free", pictureSize: 104, align: "center"})});
                }
                if (Qt.application.arguments.includes("--grid-preview")) {
                    if (!args.includes("--header-preview"))
                        menuSection = "grid";
                    changeOptions({
                        columns: 3,
                        rowHeight: 86,
                        favorites: true,
                        categories: false
                    });
                }
                return;
            }
        }
        if (Qt.application.arguments.includes("--smoke-test") && Qt.application.arguments.includes("--tasks-preview")) {
            select("center", "tasks");
            previewCount = args.includes("--labels-preview") ? 3 : 20;
            if (args.includes("--hover-preview")) {
                inspector.tab = "Style";
                simulated = "hover";
                previewCount = 5;
            }
            if (args.includes("--labels-preview"))
                changeOptions({displayMode: "icons and names", hoverEffect: "glow"});
            if (args.includes("--distributed-preview"))
                change({distributed: true});
            return;
        }
        if (!requestedPanel && args.includes("--smoke-test") && args.includes("--clock-preview")) {
            const clock = panel?.elements.find(e => e.type === "clock");
            if (clock) select(clock.regionId, clock.id);
        }
    }
    Connections {
        target: manager
        function onStatusChanged() {
            studio.notice = "";
        }
    }
    Shortcut {
        sequences: [StandardKey.Undo]
        enabled: manager.canUndo
        onActivated: studio.history(false)
    }
    Shortcut {
        sequences: [StandardKey.Redo]
        enabled: manager.canRedo
        onActivated: studio.history(true)
    }
    Shortcut {
        sequences: [StandardKey.Save]
        onActivated: studio.prompt("Save Preset")
    }
    onClosing: close => {
        if (manager.dirty) {
            close.accepted = false;
            discard.open();
        }
    }
    Dialog {
        id: discard
        anchors.centerIn: parent
        modal: true
        title: "Discard unapplied changes and close?"
        standardButtons: Dialog.Discard | Dialog.Cancel
        onDiscarded: {
            manager.revert();
            studio.close();
        }
    }
    Dialog {
        id: confirmation
        objectName: "studioConfirmation"
        property string targetId: ""
        property string targetName
        readonly property string phase: manager.panelStates[targetId] || ""
        readonly property bool running: phase === "Recovering" || phase === "Starting" || manager.runtimePanelIds.includes(targetId) || manager.pendingPanelIds.includes(targetId)
        title: !targetId ? "Clear undo and redo history?" : running ? "Stop and remove panel?" : "Remove panel?"
        anchors.centerIn: parent
        width: Math.min(420, studio.width - 32)
        modal: true
        contentItem: Label {
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
            text: !confirmation.targetId ? "This clears undo and redo for all panels. Your current draft and applied layout stay unchanged."
                : confirmation.running ? "Stop " + confirmation.targetName + " now and remove it from the draft? Choose Apply to save the removal."
                : "Remove " + confirmation.targetName + " from this layout? Choose Apply to save the change."
        }
        footer: DialogButtonBox {
            StudioButton {
                text: "Cancel"
                DialogButtonBox.buttonRole: DialogButtonBox.RejectRole
            }
            StudioButton {
                objectName: "confirmStudioAction"
                text: confirmation.running ? "Stop and Remove" : confirmation.targetId ? "Remove Panel" : "Clear History"
                DialogButtonBox.buttonRole: DialogButtonBox.AcceptRole
            }
        }
        onAccepted: {
            if (!targetId)
                manager.clearHistory();
            else
                manager.removePanel(targetId);
        }
    }
    Dialog {
        id: nameDialog
        property string action
        title: cloning ? "Create a separate taskbar" : action
        anchors.centerIn: parent
        readonly property bool cloning: action === "Clone panel"
        width: cloning ? 420 : 360
        modal: true
        standardButtons: Dialog.Ok | Dialog.Cancel
        contentItem: ColumnLayout {
            spacing: 10
            StudioField {
                id: nameInput
                objectName: "dialogName"
                Layout.fillWidth: true
                placeholderText: nameDialog.action === "Import widget" ? "Optional new widget ID" : "Name"
                onAccepted: nameDialog.accept()
            }
            Label {
                visible: nameDialog.cloning
                text: "Display for the new panel"
            }
            StudioCombo {
                id: cloneDisplay
                objectName: "cloneDisplay"
                Layout.fillWidth: true
                model: manager.displayNames
                visible: nameDialog.cloning
                Accessible.name: "Display for the new panel"
            }
            StudioCheck {
                id: linkClone
                objectName: "linkCloneComponents"
                visible: nameDialog.cloning
                enabled: !!studio.panel?.elements.length
                Layout.fillWidth: true
                text: "Keep all components in sync with the original"
            }
            Label {
                visible: nameDialog.cloning
                Layout.fillWidth: true
                color: studio.muted
                wrapMode: Text.Wrap
                text: (studio.panel?.mirrorDisplays && cloneDisplay.currentText !== studio.panel.display &&
                      !studio.panel.excludedDisplays.includes(cloneDisplay.currentText)
                    ? "This copy replaces the shared taskbar on this display. " : "")
                    + (linkClone.checked ? "Edit existing components on either panel to update both. Each panel keeps its own layout and new components."
                    : "Components can be edited independently. The copy inherits the original’s pin and tray sync setting.")
            }
        }
        onAccepted: {
            const n = nameInput.text.trim();
            if (!n && action !== "Import widget")
                return;
            if (action === "Import widget") {
                if (!widgetStore.importWidget(library.importUrl, n) || !widgetStore.save())
                    studio.notice = widgetStore.error;
                else
                    studio.notice = "Widget added to library";
            } else if (action === "Save Preset")
                manager.savePreset(n);
            else if (action === "Save Theme")
                manager.saveTheme(studio.panel.id, n);
            else if (action === "New panel") {
                if (manager.addPanel(n, studio.panel?.id || ""))
                    studio.choosePanel(studio.panels[studio.panels.length - 1].id);
            } else if (action === "Clone panel") {
                let id = manager.clonePanel(studio.panel.id, n, cloneDisplay.currentText, linkClone.enabled && linkClone.checked);
                if (id)
                    studio.choosePanel(id);
            } else {
                const root = action === "New widget" ? {
                    type: "row",
                    children: [
                        {
                            type: "text",
                            text: n
                        }
                    ]
                } : studio.rootNode;
                if (widgetStore.publish(n, root, {}))
                    studio.insert({
                        type: "widget",
                        name: n,
                        plugin: n
                    }, studio.region?.id || studio.panel.regions[0].id);
                else
                    studio.notice = widgetStore.error;
            }
        }
    }
    ColumnLayout {
        anchors.fill: parent
        spacing: 0
        RowLayout {
            Layout.fillWidth: true
            Layout.margins: 14
            spacing: studio.width < 1170 ? 5 : 9
            Rectangle {
                Layout.preferredWidth: 28
                Layout.preferredHeight: 23
                radius: 5
                color: "transparent"
                border.width: 2
                border.color: studio.green
                Rectangle {
                    x: 5
                    y: 15
                    width: 18
                    height: 3
                    radius: 1
                    color: studio.green
                }
            }
            Label {
                text: "Panel Studio"
                visible: studio.width >= 1240
                font.bold: true
                font.pixelSize: 21
                Layout.rightMargin: 12
            }
            StudioCombo {
                objectName: "panelPicker"
                textElide: Text.ElideMiddle
                Accessible.name: "Panel and display"
                ToolTip.visible: (hovered || visualFocus) && !popup.visible && !!displayText
                ToolTip.delay: 350
                ToolTip.text: displayText
                enabled: studio.panels.length > 0
                Layout.minimumWidth: 110
                delegate: ItemDelegate {
                    required property string modelData
                    required property int index
                    width: ListView.view.width
                    highlighted: ListView.isCurrentItem
                    ToolTip.visible: (hovered || visualFocus) && contentItem.truncated
                    ToolTip.text: modelData
                    contentItem: Label {
                        text: parent.modelData
                        textFormat: Text.PlainText
                        elide: Text.ElideMiddle
                        color: parent.highlighted ? studio.palette.highlightedText : studio.palette.text
                    }
                    background: Rectangle {
                        color: parent.highlighted ? studio.green : parent.hovered ? "#363d46" : studio.pane
                    }
                }
                Layout.preferredWidth: Math.min(340, studio.width - (studio.width >= 1240 ? 1005 : 845))
                model: studio.panels.map(p => p.name + "  ·  " + studio.displaySummary(p))
                currentIndex: studio.panels.findIndex(p => p.id === studio.panel?.id)
                onActivated: i => studio.choosePanel(studio.panels[i].id)
            }
            StudioButton {
                text: "+"
                hint: "New panel"
                Accessible.name: hint
                onClicked: studio.prompt("New panel")
            }
            StudioButton {
                objectName: "clonePanel"
                text: "Clone"
                hint: "Clone selected panel"
                enabled: !!studio.panel
                onClicked: studio.prompt("Clone panel")
            }
            StudioButton {
                objectName: "removePanel"
                text: "−"
                font.pixelSize: 19
                enabled: !!studio.panel && !manager.pendingPanelIds.includes(studio.panel.id)
                hint: "Remove selected panel"
                Accessible.name: hint
                onClicked: studio.requestRemoval()
            }
            Item {
                Layout.fillWidth: true
            }
            StudioButton {
                text: "↶"
                font.pixelSize: 21
                hint: "Undo"
                Accessible.name: hint
                enabled: manager.canUndo
                onClicked: studio.history(false)
            }
            StudioButton {
                text: "↷"
                font.pixelSize: 21
                hint: "Redo"
                Accessible.name: hint
                enabled: manager.canRedo
                onClicked: studio.history(true)
            }
            StudioButton {
                text: "Revert"
                enabled: manager.dirty
                onClicked: {
                    manager.revert();
                    studio.select();
                }
            }
            StudioButton {
                objectName: "clearHistory"
                text: studio.width < 1170 ? "Clear History" : "Clear Undo History"
                horizontalPadding: studio.width < 1170 ? 6 : 12
                enabled: manager.canUndo || manager.canRedo
                hint: "Clear undo and redo for all panels, keeping the current draft"
                onClicked: {
                    confirmation.targetId = "";
                    confirmation.open();
                }
            }
            StudioButton {
                text: "Save Preset"
                hint: "Save as a named layout preset"
                onClicked: studio.prompt("Save Preset")
            }
            StudioButton {
                objectName: "panelPower"
                readonly property string targetId: studio.panel?.id || ""
                readonly property string phase: manager.panelStates[targetId] || ""
                readonly property bool running: phase === "Recovering" || phase === "Starting" || manager.runtimePanelIds.includes(targetId)
                readonly property bool pending: manager.pendingPanelIds.includes(targetId)
                visible: running || pending || manager.savedPanelIds.includes(targetId)
                enabled: !!targetId && !pending && phase !== "Stopping"
                text: phase === "Stopping" ? "Stopping…" : pending ? "Updating…" :
                      phase === "Recovering" ? "Cancel restart" : phase === "Failed" ? "Retry start" :
                      running ? "Stop Panel" : "Start Saved Panel"
                hint: running ? "Stop only this panel until you apply again" : "Start just this panel with its saved settings. Your edits stay in Studio."
                Layout.minimumWidth: 106
                onClicked: running ? manager.stopPanel(targetId) : manager.launchPanel(targetId)
            }
            StudioButton {
                objectName: "applyLayout"
                text: studio.startCount ? "Apply and Start" : "Apply Changes"
                primary: true
                hint: studio.startCount ? "Save all changes and start " + studio.startCount
                    + (studio.startCount === 1 ? " stopped panel" : " stopped panels")
                    : "Save changes and update all running panels"
                enabled: !manager.pendingPanelIds.length
                onClicked: manager.applyLayout()
            }
        }
        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 1
            color: studio.line
        }
        RowLayout {
            Layout.margins: 9
            spacing: 6
            StudioButton {
                text: "Panel"
                primary: !studio.isolated && !studio.desktop
                subtle: true
                onClicked: {
                    studio.isolated = false;
                    studio.select();
                }
            }
            StudioButton {
                text: studio.element?.type === "menu" ? "Button" : "Component"
                primary: studio.isolated && !studio.menuScope
                subtle: true
                enabled: !!studio.element
                onClicked: {
                    studio.isolated = true;
                    studio.menuEditing = false;
                    studio.path = "";
                }
            }
            StudioButton {
                visible: studio.element?.type === "menu"
                text: "Menu"
                primary: studio.menuScope
                subtle: true
                onClicked: studio.openMenuEditor()
            }
            Rectangle {
                Layout.preferredWidth: 1
                Layout.preferredHeight: 23
                color: studio.line
                Layout.leftMargin: 6
                Layout.rightMargin: 6
            }
            StudioButton {
                text: "Desktop"
                subtle: true
                primary: studio.desktop && inspector.current !== "Sync"
                onClicked: {
                    studio.select();
                    studio.desktop = true;
                    inspector.tab = "Displays";
                }
            }
            Repeater {
                model: studio.menuScope ? ["Start menu", "Menu presentation"] : studio.desktop ? [] : [studio.panel?.name, studio.region ? studio.regionLabel(studio.region) : "", studio.element ? studio.label(studio.element) : "", studio.path ? studio.titleCase(studio.node.type) : ""].filter(Boolean)
                StudioButton {
                    required property string modelData
                    required property int index
                    subtle: true
                    text: "›   " + modelData
                    horizontalPadding: 4
                    Layout.maximumWidth: studio.menuScope ? 190 : 145
                    onClicked: if (studio.menuScope) {
                        if (index === 0)
                            studio.select(studio.region.id, studio.element.id);
                        else
                            studio.path = "";
                    } else
                        studio.select(index > 0 ? studio.region.id : "", index > 1 ? studio.element.id : "", index > 2 ? studio.path : "")
                }
            }
            Item {
                Layout.fillWidth: true
            }
            StudioButton {
                visible: studio.linkedPanels.length > 1
                text: "Linked · " + studio.linkedPanels.length + " panels"
                hint: studio.linkedPanels.map(p => p.name).join("\n")
                subtle: true
                onClicked: studio.openSync()
            }

        }
        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 1
            color: studio.line
        }
        ColumnLayout {
            visible: !studio.panel && !studio.desktop
            Layout.fillWidth: true
            Layout.fillHeight: true
            Item { Layout.fillHeight: true }
            Label {
                Layout.alignment: Qt.AlignHCenter
                text: "No panels in this layout"
                font.pixelSize: 20
            }
            StudioButton {
                Layout.alignment: Qt.AlignHCenter
                primary: true
                text: "Create panel"
                onClicked: studio.prompt("New panel")
            }
            Item { Layout.fillHeight: true }
        }
        SplitView {
            visible: !!studio.panel || studio.desktop
            Layout.fillWidth: true
            Layout.fillHeight: true
            handle: Rectangle {
                implicitWidth: 3
                color: SplitHandle.hovered ? studio.green : studio.line
            }
            StudioLibrary {
                id: library
                s: studio
                SplitView.preferredWidth: Math.min(284, studio.width * .2)
                SplitView.minimumWidth: 185
            }
            StudioCanvas {
                id: canvas
                s: studio
                SplitView.fillWidth: true
                SplitView.minimumWidth: 350
            }
            StudioInspector {
                id: inspector
                backend: manager
                store: widgetStore
                provider: previewProvider
                catalog: applicationCatalog
                apps: installedApps
                desktopAppearance: appearance
                workspace: studio
                SplitView.preferredWidth: Math.max(312, studio.width * .246)
                SplitView.minimumWidth: 285
            }
        }
        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 1
            color: studio.line
        }
        RowLayout {
            Layout.leftMargin: 12
            Layout.rightMargin: 12
            Layout.preferredHeight: 29
            Label {
                text: manager.dirty ? "●  Unapplied" : "Preview"
                color: studio.green
                font.pixelSize: 12
            }
            Label {
                text: studio.notice || manager.status
                elide: Text.ElideRight
                Layout.fillWidth: true
                color: studio.muted
                font.pixelSize: 12
            }
            Label {
                text: "Another KDE Plasma Taskbar"
                color: studio.muted
                font.pixelSize: 12
            }
        }
    }
}
