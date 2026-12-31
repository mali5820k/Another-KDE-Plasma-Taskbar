// SPDX-License-Identifier: MIT
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs

ColumnLayout {
    id: library
    required property var s
    spacing: 6
    property var folded: ({})
    function glyph(type) {
        return ({
                menu: "⠿",
                launchers: "▣",
                clock: "◷",
                tray: "♧",
                widget: "◇",
                spacer: "↔",
                separator: "│",
                row: "▥",
                column: "▤",
                text: "T",
                icon: "☆",
                grid: "▦",
                avatar: "◉",
                image: "▧",
                button: "▭",
                progress: "◒",
                popup: "▢"
            })[type] || "◇";
    }
    readonly property var entries: [
        {
            type: "menu",
            name: "Start menu"
        },
        {
            type: "launchers",
            name: "Tasks"
        },
        {
            type: "tray",
            name: "System tray"
        },
        {
            type: "clock",
            name: "Clock"
        },
        {
            type: "spacer",
            name: "Spacer"
        },
        {
            type: "separator",
            name: "Separator"
        }
    ].concat(widgetStore.ids.filter(id => id !== "org.akpt.clock").map(id => ({
                type: "widget",
                name: library.widgetName(id) || ({
                        "org.akpt.battery": "Battery",
                        "org.akpt.systemmonitor": "System monitor"
                    })[id] || id,
                plugin: id
            })), ["row", "column", "grid", "text", "icon", "button", "image", "avatar", "progress", "spacer", "separator", "popup"].map(t => ({
                type: t,
                name: t === "avatar" ? "Initials avatar" : t === "popup" ? "Menu button" : s.titleCase(t),
                primitive: true
            })))
    function widgetName(id) {
        const name = widgetStore.load(id).metadata?.name;
        return typeof name === "string" ? name.trim().slice(0, 80) : "";
    }
    function rename(info, text) {
        const name = text.trim();
        if (!name || name === info.name)
            return;
        if (info.key === "panel")
            manager.renamePanel(s.panel.id, name);
        else if (info.key.startsWith("r:"))
            manager.renameRegion(s.panel.id, info.r, name);
        else if (info.path)
            s.patch({studioName: name});
        else if (s.menuScope)
            s.changeOptions({sectionNames: Object.assign({}, s.options.sectionNames, {[info.part]: name})});
        else
            s.changeOptions({studioName: name});
    }
    // Flatten only expanded rows for the ListView. Sync state still comes
    // from all descendants, including the ones hidden by a collapsed branch.
    function hierarchy() {
        if (!s.panel)
            return [];
        const rows = [];
        function add(r) {
            if (s.menuScope && !r.path)
                r.name = s.options.sectionNames?.[r.part] || r.name;
            rows.push(r);
            return !folded[r.key];
        }
        function visit(n, p, depth, r, e, part = "") {
            let name = s.menuScope && n.field ? n.field === "genericName" ? "Description" : s.titleCase(n.field) : n.provider === "clock" ? (n.field === "date" ? "Date" : "Time") : n.text || s.titleCase(n.type);
            if (n.type === "icon")
                name = n.provider === "item" ? (e.type === "tray" ? "Status icon" : "Application icon") : "Icon · " + (n.icon || "Default");
            if (add({
                key: (part || e.id) + "/" + p,
                part,
                depth,
                name: n.studioName || name,
                r: r.id,
                e: e.id,
                path: p,
                type: n.type,
                branch: !!n.children?.length
            }))
                (n.children || []).forEach((child, i) => visit(child, p + "/" + i, depth + 1, r, e, part));
        }
        if (s.menuScope) {
            const e = s.element;
            if (!add({key: "container", part: "container", name: "Menu container", depth: 0, type: "region", branch: true}))
                return rows;
            for (const [part, name] of [["header", "Header"], ["search", "Search"], ["categories", "Categories"], ["favorites", "Favorites"], ["grid", "Application grid"], ["footer", ""]]) {
                (s.menuContent.children || []).forEach((child, i) => {
                    if ((child.menuSlot || "header") === part)
                        visit(child, String(i), 1, s.region, e, "content");
                });
                if (part === "footer")
                    continue;
                if (add({key: part, part, name, depth: 1, type: "region", branch: part === "grid"}) && part === "grid") {
                    if (add({key: "entry", part: "entry", depth: 2, name: "Template Application Item",
                             r: s.region.id, e: e.id, type: s.entryTemplate.type, branch: true}))
                        (s.entryTemplate.children || []).forEach((child, i) => visit(child, String(i), 3, s.region, e, "entry"));
                }
            }
            return rows;
        }
        if (add({
            key: "panel",
            name: s.panel.name,
            depth: 0,
            branch: true,
            type: "panel"
        })) {
            for (const r of s.panel.regions) {
                if (!add({
                    key: "r:" + r.id,
                    depth: 1,
                    name: ["Left","Center","Right"].includes(r.name) ? s.regionLabel(r) + " region" : r.name,
                    r: r.id,
                    branch: true,
                    type: "region"
                }))
                    continue;
                for (const e of s.panel.elements.filter(e => e.regionId === r.id)) {
                    const n = s.templateFor(e);
                    if (add({
                        key: "e:" + e.id,
                        depth: 2,
                        name: s.label(e),
                        syncId: e.syncId,
                        r: r.id,
                        e: e.id,
                        type: e.type,
                        branch: !!n.children?.length
                    }))
                        (n.children || []).forEach((child, i) => visit(child, String(i), 3, r, e));
                }
            }
        }
        return rows;
    }
    StudioField {
        id: search
        searchField: true
        objectName: "librarySearch"
        Layout.fillWidth: true
        Layout.margins: 10
        Layout.bottomMargin: 2
        placeholderText: "Search components…"
        background: Rectangle {
            radius: 5
            color: library.s.palette.base
            border.color: search.activeFocus ? library.s.green : library.s.line
        }
    }
    RowLayout {
        Layout.leftMargin: 10
        Layout.rightMargin: 10
        Label {
            visible: library.width >= 250
            text: "Library"
            font.bold: true
            Layout.fillWidth: true
        }
        StudioButton {
            text: library.width >= 250 ? "Manage" : "Library…"
            Layout.fillWidth: library.width < 250
            objectName: "libraryManager"
            onClicked: management.open()
        }
        StudioButton {
            text: "＋"
            hint: "New widget"
            enabled: !!library.s.panel
            onClicked: library.s.prompt("New widget")
        }
        StudioButton {
            text: "⇩"
            hint: "Import widget"
            onClicked: importFile.open()
        }
    }
    readonly property alias dialog: management
    LibraryManager {
        id: management
        studio: library.s
        Component.onCompleted: if (Qt.application.arguments.includes("--smoke-test") && Qt.application.arguments.includes("--library-preview"))
            Qt.callLater(() => management.open())
    }
    property url importUrl
    FileDialog {
        id: importFile
        nameFilters: ["Widgets (*.json)"]
        onAccepted: {
            library.importUrl = selectedFile;
            library.s.prompt("Import widget");
        }
    }
    ListView {
        id: paletteList
        Layout.fillWidth: true
        Layout.leftMargin: 10
        Layout.rightMargin: 8
        Layout.preferredHeight: library.height * (library.s.menuScope ? .325 : .27)
        clip: true
        spacing: 4
        ScrollBar.vertical: ScrollBar {}
        model: library.entries.filter(e => (e.name + " " + (e.plugin || "")).toLowerCase().includes(search.text.toLowerCase()))
        delegate: Column {
            id: entry
            required property var modelData
            required property int index
            width: paletteList.width - 5
            function category(e) {
                return e.primitive ? "Primitives" : e.plugin ? "Widgets" : "Components";
            }
            Label {
                visible: entry.index === 0 || !!paletteList.model[entry.index - 1] && entry.category(entry.modelData) !== entry.category(paletteList.model[entry.index - 1])
                height: visible ? 26 : 0
                text: entry.category(entry.modelData)
                color: library.s.muted
                font.pixelSize: 12
                verticalAlignment: Text.AlignVCenter
            }
            StudioButton {
                width: parent.width
                implicitHeight: 30
                leading: true
                objectName: "library:" + entry.modelData.type
                text: library.glyph(entry.modelData.type) + "     " + entry.modelData.name
                hint: entry.modelData.primitive ? "Insert into selected component" : "Click to add or drag onto a region"
                onClicked: library.s.insert(entry.modelData, library.s.region?.id || library.s.panel?.regions[0]?.id || "")
                DragHandler {
                    target: null
                    onActiveChanged: library.s.drag(active, entry.modelData, parent, centroid.position)
                    onCentroidChanged: if (active)
                        library.s.drag(true, entry.modelData, parent, centroid.position)
                }
            }
        }
    }
    Rectangle {
        Layout.fillWidth: true
        Layout.margins: 8
        Layout.preferredHeight: 1
        color: library.s.line
    }
    RowLayout {
        Layout.fillWidth: true
        Layout.leftMargin: 7
        spacing: 4
        Label {
            visible: !library.s.menuScope
            text: "Sync"
            font.bold: true
            font.pixelSize: 12
            horizontalAlignment: Text.AlignHCenter
            Layout.preferredWidth: 38
        }
        Label {
            text: library.s.menuScope ? "Menu hierarchy" : "Panel hierarchy"
            font.bold: true
            Layout.fillWidth: true
        }
    }
    ListView {
        id: tree
        objectName: "panelTree"
        Layout.fillWidth: true
        Layout.fillHeight: true
        Layout.margins: 7
        clip: true
        model: library.hierarchy()
        function reveal() {
            let i = model.findIndex(row => (library.s.menuScope ? (row.part || "entry") === library.s.menuSection : !library.s.desktop && (row.e || "") === library.s.elementId && (row.r || "") === (library.s.region?.id || "")) && (row.path || "") === library.s.path);
            if (i >= 0) {
                currentIndex = i;
                positionViewAtIndex(i, ListView.Contain);
            }
        }
        function revealSelection() {
            const s = library.s;
            const region = s.region?.id;
            const ancestors = s.menuScope ? ["container"] : ["panel", "r:" + region];
            if (s.menuScope && s.menuSection === "entry")
                ancestors.push("grid");
            if (s.path) {
                ancestors.push(s.menuScope ? s.menuSection : "e:" + s.elementId);
                for (let p = s.parentPath(s.path); p; p = s.parentPath(p))
                    ancestors.push((s.menuScope ? s.menuSection : s.elementId) + "/" + p);
            }
            if (ancestors.some(k => library.folded[k])) {
                const next = Object.assign({}, library.folded);
                ancestors.forEach(k => delete next[k]);
                library.folded = next;
            }
            reveal();
        }
        activeFocusOnTab: true
        onModelChanged: Qt.callLater(reveal)
        Connections {
            target: library.s
            function onRegionIdChanged() { Qt.callLater(tree.revealSelection); }
            function onMenuScopeChanged() { Qt.callLater(tree.revealSelection); }
            function onPanelIdChanged() { Qt.callLater(tree.revealSelection); }
            function onMenuSectionChanged() {
                Qt.callLater(tree.revealSelection);
            }
            function onPathChanged() {
                Qt.callLater(tree.revealSelection);
            }
            function onElementIdChanged() {
                Qt.callLater(tree.revealSelection);
            }
        }
        ScrollBar.vertical: ScrollBar {}
        delegate: Item {
            id: row
            required property int index
            required property var modelData
            readonly property var info: modelData
            objectName: library.s.menuScope ? "menuRow:" + info.key : "syncRow:" + info.key
            readonly property var transfer: library.s.menuScope ? {
                menuPath: info.path, menuPart: info.part, name: info.name
            } : {existing: info.e, name: info.name}
            width: tree.width - 4
            readonly property bool hasSync: !library.s.menuScope && info.depth <= 2
            readonly property bool syncRow: hasSync && info.depth === 2
            readonly property bool showGroup: syncRow && !!info.syncId
            readonly property string groupName: library.s.syncGroupFor(info.syncId)?.name || "Direct link"
            readonly property var descendants: !hasSync || syncRow ? [] :
                (library.s.panel?.elements || []).filter(e => !info.r || e.regionId === info.r)
            readonly property int stateOfLinks: {
                if (syncRow) return info.syncId ? Qt.Checked : Qt.Unchecked;
                const count = descendants.filter(e => !!e.syncId).length;
                return !count ? Qt.Unchecked : count === descendants.length ? Qt.Checked : Qt.PartiallyChecked;
            }
            function toggleLink() {
                if (library.s.panels.length === 1) library.s.openSync(info.e || "");
                else if (syncRow) library.s.openSync(info.e, true);
                else if (descendants.length) library.s.toggleSyncBranch(info.r || "", info.name, stateOfLinks === Qt.Checked);
            }
            height: showGroup ? 46 : 31
            function startRename() {
                editor.text = info.name;
                editor.visible = true;
                editor.forceActiveFocus();
                editor.selectAll();
            }
            Accessible.name: info.name
            Accessible.role: Accessible.TreeItem
            Accessible.description: "Enter to select, F2 to rename, Control and Up or Down to reorder components"
            function choose() {
                if (library.s.menuScope) {
                    library.s.path = info.path || "";
                    library.s.menuSection = info.part || "entry";
                } else
                    library.s.select(info.r || "", info.e || "", info.path || "");
            }
            Accessible.onPressAction: choose()
            Keys.onReturnPressed: choose()
            Keys.onSpacePressed: hasSync ? toggleLink() : choose()
            Keys.onPressed: event => {
                if (editor.visible) return;
                if (event.key === Qt.Key_F2) {
                    event.accepted = true;
                    choose();
                    startRename();
                } else if ((event.modifiers & Qt.ControlModifier) && (event.key === Qt.Key_Up || event.key === Qt.Key_Down)
                           && (info.path || (!library.s.menuScope && info.e))) {
                    event.accepted = true;
                    const delta = event.key === Qt.Key_Up ? -1 : 1;
                    const nested = !!info.path;
                    choose();
                    if (nested) library.s.moveNode(delta);
                    else library.s.shiftComponent(delta);
                    Qt.callLater(tree.revealSelection);
                }
            }
            Rectangle {
                border.width: row.activeFocus ? 1 : 0
                border.color: library.s.green
                readonly property int indent: library.s.menuScope ? 0 : 38 + row.info.depth * 7
                x: library.s.menuScope ? row.info.depth * 12 : 0
                width: parent.width - x
                height: parent.height - 1
                radius: 5
                color: (library.s.menuScope ? (row.info.part || "entry") === library.s.menuSection && (row.info.path || "") === library.s.path : !library.s.desktop && (row.info.e || "") === library.s.elementId && (row.info.r || "") === (library.s.region?.id || "") && (row.info.path || "") === library.s.path) ? Qt.alpha(library.s.green, .29) : hit.containsMouse ? Qt.alpha(library.s.green, .12) : "transparent"
                Label {
                    x: parent.indent + 19
                    width: parent.width - x - 3
                    y: row.showGroup ? 4 : (parent.height - height) / 2
                    visible: !editor.visible
                    font.pixelSize: row.info.key === "entry" ? 12 : 14
                    text: (row.info.part === "grid" || row.info.key === "entry" ? "▦" : row.info.depth < 2 ? "▭" : library.glyph(row.info.type)) + "   " + row.info.name
                    elide: Text.ElideRight
                    textFormat: Text.PlainText
                }
                MouseArea {
                    id: hit
                    anchors.fill: parent
                    hoverEnabled: true
                    onDoubleClicked: mouse => {
                        if (mouse.x >= parent.indent + 19)
                            row.startRename();
                    }
                    onClicked: mouse => {
                        tree.currentIndex = row.index;
                        row.forceActiveFocus();
                        if (mouse.x >= parent.indent && mouse.x < parent.indent + 19 && row.info.branch) {
                            let f = Object.assign({}, library.folded);
                            f[row.info.key] = !f[row.info.key];
                            library.folded = f;
                        } else
                            row.choose();
                    }
                }
                Label {
                    anchors.verticalCenter: parent.verticalCenter
                    x: parent.indent + 6
                    visible: row.info.branch === true
                    text: library.folded[row.info.key] ? "›" : "⌄"
                }
                StudioButton {
                    visible: row.hasSync && library.s.panels.length === 1
                    anchors.verticalCenter: parent.verticalCenter
                    x: 4
                    width: 30
                    height: 28
                    horizontalPadding: 0
                    subtle: true
                    text: library.s.panel?.mirrorDisplays ? "✓" : "–"
                    palette.text: library.s.panel?.mirrorDisplays ? library.s.green : library.s.muted
                    hint: (library.s.panel?.mirrorDisplays ? "Shared across displays" : "One display") + " · View sync settings"
                    onClicked: row.toggleLink()
                }
                StudioCheck {
                    id: syncBox
                    visible: row.hasSync && library.s.panels.length > 1
                    enabled: row.syncRow || row.descendants.length > 0
                    objectName: row.syncRow ? "syncComponent-" + row.info.e : "syncBranch-" + row.info.key
                    Accessible.name: "Sync " + row.info.name
                    width: 24
                    x: 11
                    anchors.verticalCenter: parent.verticalCenter
                    tristate: !row.syncRow
                    checkState: row.stateOfLinks
                    nextCheckState: () => row.stateOfLinks
                    onClicked: row.toggleLink()
                }
                Label {
                    visible: row.showGroup
                    text: row.groupName
                    color: row.info.syncId ? library.s.green : library.s.muted
                    textFormat: Text.PlainText
                    x: parent.indent + 19
                    y: 25
                    font.pixelSize: 12
                    width: parent.width - x - 3
                    elide: Text.ElideRight
                }
                StudioField {
                    id: editor
                    objectName: "rename:" + row.info.key
                    visible: false
                    x: parent.indent + 19
                    width: parent.width - x
                    height: parent.height
                    maximumLength: 80
                    Keys.onEscapePressed: visible = false
                    onEditingFinished: {
                        if (visible) {
                            visible = false;
                            library.rename(row.info, text);
                        }
                    }
                }
                DragHandler {
                    target: null
                    enabled: !editor.visible && (library.s.menuScope ? !!row.info.path : row.info.depth === 2)
                    onActiveChanged: library.s.drag(active, row.transfer, row, centroid.position)
                    onCentroidChanged: if (active)
                        library.s.drag(true, row.transfer, row, centroid.position)
                }
                DropArea {
                    anchors.fill: parent
                    enabled: library.s.menuScope || row.info.depth === 1 || row.info.depth === 2
                    onDropped: drop => {
                        if (library.s.menuScope)
                            library.s.placeMenuNode(drop.source.entry, row.info.part, row.info.path || "");
                        else
                            library.s.insert(drop.source.entry, row.info.r, row.info.e || "");
                    }
                    Rectangle {
                        width: parent.width
                        height: 2
                        color: library.s.green
                        visible: parent.containsDrag
                    }
                }
            }
        }
    }
    RowLayout {
        Layout.leftMargin: 8
        Layout.bottomMargin: 8
        StudioButton {
            text: "Duplicate"
            enabled: !library.s.menuScope && !!library.s.element && !library.s.path
            onClicked: library.s.duplicate()
        }
        StudioButton {
            text: "Remove"
            enabled: !!library.s.element && (!library.s.menuScope || !!library.s.path)
            onClicked: library.s.removeSelected()
        }
    }
}
