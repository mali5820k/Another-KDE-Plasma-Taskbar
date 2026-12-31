// SPDX-License-Identifier: MIT
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "Presentation.js" as Presentation

Item {
    id: launcher
    required property var store
    required property var colors
    required property var applications
    required property var categories
    required property var options
    required property var pins
    required property var provider
    required property int revision
    required property color accent
    property bool editing: false
    property string simulated: ""
    property string failure: ""
    property string selection: ""
    property string selectedPath: ""
    signal placeNode(string path, int px, int py)
    signal placeAvatar(int px, int py)
    property var sampleAccount: null
    readonly property var header: {
        const h = Object.assign({}, options.header);
        if (h.accountName || h.accountPicture || h.initials) {
            const account = sampleAccount || provider.widgetInfo("account");
            if (h.accountName) h.user = account.name;
            if (h.accountPicture && !h.picture) h.picture = account.avatar;
            if (h.initials) h.monogram = h.user ? provider.initials(h.user) : account.initials;
        }
        return h;
    }
    readonly property var images: options.sectionImages || ({})
    readonly property bool floating: header.pictureSide === "free" && (!!header.picture || !!header.initials)
    readonly property int reach: floating ? Math.ceil((header.pictureSize ?? 96) / 2) : 0
    readonly property int bodyWidth: options.width || 520
    readonly property int bodyHeight: options.height || 560
    function overflow(distance) {
        return editing ? reach : Math.max(0, Math.ceil(reach - distance));
    }
    readonly property int leftPad: overflow(bodyWidth * (header.pictureX ?? 5000) / 10000)
    readonly property int rightPad: overflow(bodyWidth * (1 - (header.pictureX ?? 5000) / 10000))
    readonly property int topPad: overflow(bodyHeight * (header.pictureY ?? 0) / 10000)
    readonly property int bottomPad: overflow(bodyHeight * (1 - (header.pictureY ?? 0) / 10000))
    signal activate(string desktopId)
    signal context(var application, real x, real y)
    signal configure
    signal openUsers
    property bool powerOpen: false
    readonly property rect avatarInput: floating && portrait.z >= 0 && actionHost ?
        Qt.rect(portrait.x, portrait.y, portrait.width, portrait.height) : Qt.rect(0, 0, 0, 0)
    function closePower() {
        powerOpen = false;
        if (power.visible) power.forceActiveFocus();
    }
    signal dismiss
    signal inspect(string part)
    signal inspectTemplate(string path)
    signal inspectContent(string path)
    property var actionHost: null
    component MenuContent: Column {
        id: section
        required property string position
        Layout.fillWidth: true
        visible: childrenRect.height > 0
        spacing: 5
        Repeater {
            model: (launcher.options.content?.children ?? []).map((node, i) => ({node, i})).filter(entry => (!entry.node.placement || entry.node.placement === "flow") && (entry.node.menuSlot || "header") === section.position)
            delegate: WidgetNode {
                required property var modelData
                objectName: "menuContent:" + nodePath
                nodePath: String(modelData.i)
                node: modelData.node
                dataSource: launcher.provider
                revision: launcher.revision
                accent: launcher.accent
                preview: launcher.editing || !launcher.actionHost
                designing: launcher.editing
                onMoved: (path, px, py) => launcher.placeNode(path, px, py)
                menuHost: nestedMenus
                popupHost: launcher.actionHost
                selectedPath: launcher.selection === "content" ? launcher.selectedPath : ""
                width: node.widthMode === "fill" ? section.width : Math.min(section.width, implicitWidth)
                x: node.alignment === "end" ? section.width - width : node.alignment === "start" ? 0 : (section.width - width) / 2
                onPicked: path => launcher.inspectContent(path)
            }
        }
    }
    readonly property int columns: options.columns || 1
    readonly property int rowHeight: Presentation.rowHeight(options)
    readonly property bool light: color.r * .299 + color.g * .587 + color.b * .114 > .58
    readonly property color ink: light ? "#20262d" : "#f4f6f8"
    readonly property var templateNode: Presentation.applicationItem(Object.assign({}, options, {background: color.toString()}))
    readonly property var filtered: {
        const needle = search.visible ? search.text.trim().toLowerCase() : "";
        const category = options.categories !== false ? selectedCategory : "";
        return applications.filter(app => (!category || app.categories.includes(category)) && (!needle || [app.name, app.genericName].concat(app.keywords || [], app.categories || []).join(" ").toLowerCase().includes(needle)));
    }
    readonly property var favorites: pins.map(pin => applications.find(a => a.id === pin)).filter(Boolean)
    readonly property string placement: options.favoritesLayout || "strip"
    readonly property bool side: !!options.favorites && (placement === "side" || placement === "tiles") && body.width >= 440
    readonly property bool home: !!options.favorites && placement === "home" && favorites.length > 0
    property string selectedCategory: ""
    property bool showCategories: false
    // Hiding categories destroys its delegates. Restore focus from the
    // launcher, which stays alive when the category model is cleared.
    function selectCategory(category) {
        search.clear();
        selectedCategory = category;
        showCategories = false;
        list.positionViewAtBeginning();
        list.forceActiveFocus();
    }
    function categoryLabel(key) {
        return ({AudioVideo: "Audio & Video", Development: "Development", Education: "Education",
            Game: "Games", Graphics: "Graphics", Network: "Internet", Office: "Office",
            Settings: "Settings", System: "System", Utility: "Utilities"})[key] || key;
    }
    readonly property bool filtering: (search.visible && !!search.text.trim()) || !!selectedCategory
    property bool browsing: false
    readonly property bool pinnedPage: home && !filtering && !browsing
    readonly property var results: pinnedPage ? favorites : filtered
    onPlacementChanged: {
        browsing = false;
        showCategories = false;
        selectedCategory = "";
    }
    onOptionsChanged: if (options.categories === false) {
        showCategories = false;
        selectedCategory = "";
    }
    // Each collection is one tab stop. Arrow keys navigate its model,
    // independently of which delegates the view has instantiated.
    function cycleFocus(reverse) {
        const stops = [];
        function collect(item) {
            if (!item.visible || !item.enabled) return;
            if (item instanceof GridView || item instanceof ListView) {
                if (item.count) stops.push(item);
                return;
            }
            if (item.activeFocusOnTab) {
                stops.push(item);
                return;
            }
            for (const child of item.children) collect(child);
        }
        collect(powerOpen ? powerChoices : nestedMenus.visible ? nestedMenus : launcher);
        if (!stops.length) return;
        const current = stops.findIndex(item => item.activeFocus);
        const next = current < 0 ? (reverse ? stops.length - 1 : 0)
                                : (current + (reverse ? -1 : 1) + stops.length) % stops.length;
        const target = stops[next];
        if ((target instanceof GridView || target instanceof ListView) && target.currentIndex < 0)
            target.currentIndex = 0;
        target.forceActiveFocus(reverse ? Qt.BacktabFocusReason : Qt.TabFocusReason);
    }
    Shortcut {
        sequence: "Tab"
        enabled: !launcher.editing && launcher.visible && launcher.Window.active
        onActivated: launcher.cycleFocus(false)
    }
    Shortcut {
        sequence: "Shift+Tab"
        enabled: !launcher.editing && launcher.visible && launcher.Window.active
        onActivated: launcher.cycleFocus(true)
    }
    function reset() {
        powerOpen = false;
        browsing = false;
        nestedMenus.pages = [];
        search.clear();
        selectedCategory = "";
        showCategories = false;
        failure = "";
        list.currentIndex = list.count ? 0 : -1;
        list.positionViewAtBeginning();
        if (search.visible)
            search.forceActiveFocus();
        else
            cycleFocus(false);
    }
    function choose(app) {
        if (!app)
            return;
        if (editing)
            inspect("entry");
        else
            activate(app.id);
    }
    implicitWidth: bodyWidth + leftPad + rightPad
    implicitHeight: bodyHeight + topPad + bottomPad
    readonly property color color: colors.background
    clip: true
    Rectangle {
        id: body
        objectName: "menuBody"
        x: launcher.leftPad
        y: launcher.topPad
        width: Math.max(1, launcher.width - x - launcher.rightPad)
        height: Math.max(1, launcher.height - y - launcher.bottomPad)
        z: -101
        radius: 12
        color: launcher.color
        border.color: launcher.colors.border
        BackgroundPicture { picture: launcher.images.container || "" }
    }
    MouseArea {
        anchors.fill: parent
        z: -100
        acceptedButtons: Qt.AllButtons
        onPressed: mouse => {
            if (!body.contains(mapToItem(body, mouse.x, mouse.y))) {
                if (!launcher.editing)
                    launcher.dismiss();
            } else if (launcher.editing)
                launcher.inspect("container");
        }
    }
    component ProfileLink: AbstractButton {
        anchors.fill: parent
        visible: !launcher.editing && !!launcher.actionHost && !nestedMenus.visible && !launcher.powerOpen
        hoverEnabled: true
        Accessible.name: "Open Users settings"
        ToolTip.text: Accessible.name
        ToolTip.visible: hovered
        ToolTip.delay: 500
        background: Rectangle {
            radius: height / 2
            color: parent.hovered ? Qt.alpha(launcher.accent, .16) : "transparent"
            border.color: parent.visualFocus ? launcher.accent : "transparent"
        }
        onClicked: launcher.openUsers()
    }
    ProfileLink { parent: profileHeader.profileImage }
    ProfileLink { parent: profileHeader.profileName; activeFocusOnTab: !profileHeader.inlinePicture }
    FloatingAvatar {
        id: portrait
        body: body
        ProfileLink {
            objectName: "avatarLink"
            enabled: portrait.z >= 0
            containmentMask: QtObject {
                function contains(point: point): bool {
                    const r = portrait.width / 2;
                    return Math.hypot(point.x - r, point.y - r) <= r;
                }
            }
        }
        visible: launcher.floating && !nestedMenus.visible
        initials: launcher.floating && !launcher.header.picture ? (launcher.header.user ? launcher.provider.initials(launcher.header.user) : launcher.provider.widgetInfo("account").initials) : ""
        settings: launcher.header
        accent: launcher.accent
        editing: launcher.editing
        selected: launcher.selection === "header"
        onPlaced: (px, py) => launcher.placeAvatar(px, py)
        onInspect: launcher.inspect("header")
    }
    ColumnLayout {
        id: searchBlock
        spacing: 8
        MenuContent { position: "search" }
        StudioField {
            id: search
            searchField: true
            backgroundImage: launcher.images.search || ""
            objectName: "launcherSearch"
            Layout.fillWidth: true
            visible: launcher.options.search !== false
            placeholderText: launcher.options.placeholder || "Search applications"
            onActiveFocusChanged: if (activeFocus && launcher.editing)
                launcher.inspect("search")
            onTextChanged: {
                launcher.failure = "";
                launcher.showCategories = false;
                launcher.selectedCategory = "";
            }
            onAccepted: if (!launcher.showCategories) launcher.choose(launcher.results[list.currentIndex])
            Keys.onDownPressed: {
                if (launcher.showCategories) {
                    categoryList.forceActiveFocus();
                } else if (list.count) {
                    if (text.trim()) list.moveCurrentIndexDown();
                    list.forceActiveFocus();
                }
            }
            Keys.onRightPressed: event => {
                if (cursorPosition === length && !selectedText && text.trim() &&
                        !launcher.showCategories && launcher.columns > 1 && list.count) {
                    list.moveCurrentIndexRight();
                    list.forceActiveFocus();
                } else event.accepted = false;
            }
        }
    }
    Pane {
        enabled: !nestedMenus.visible
        anchors.fill: body
        padding: 12
        topPadding: launcher.floating && (launcher.header.pictureZ ?? 1) >= 0 && (launcher.header.pictureY ?? 0) === 0 ? 12 + launcher.reach : 12
        bottomPadding: launcher.floating && (launcher.header.pictureZ ?? 1) >= 0 && launcher.header.pictureY === 10000 ? 12 + launcher.reach : 12
        background: null
        palette.text: launcher.ink
        palette.buttonText: launcher.ink
        palette.windowText: launcher.ink
        palette.base: launcher.colors.secondary
        palette.button: launcher.colors.tertiary
        palette.window: launcher.color
        palette.placeholderText: launcher.light ? "#53616b" : "#c6cdd5"
        palette.highlight: launcher.accent
        contentItem: ColumnLayout {
            spacing: 8
            MenuContent { position: "header" }
            PopoverHeader {
                id: profileHeader
                title: "Applications"
                titleSize: 20
                ink: launcher.ink
                settings: launcher.header
                backgroundImage: launcher.images.header || ""
                TapHandler {
                    acceptedButtons: launcher.editing ? Qt.LeftButton : Qt.RightButton
                    onTapped: launcher.editing ? launcher.inspect("header") : launcher.configure()
                }
            }
            LayoutItemProxy {
                visible: !launcher.options.searchBottom
                target: searchBlock
                Layout.fillWidth: true
            }
            MenuContent { position: "categories" }
            StudioButton {
                visible: !!launcher.selectedCategory
                text: launcher.categoryLabel(launcher.selectedCategory) + "  ×"
                Accessible.name: "Clear category filter"
                onClicked: launcher.selectedCategory = ""
            }
            ListView {
                id: categoryList
                objectName: "launcherCategories"
                Layout.fillWidth: true
                Layout.fillHeight: true
                visible: launcher.showCategories
                clip: true
                spacing: 3
                BackgroundPicture { z: -1; picture: launcher.images.categories || "" }
                model: visible ? launcher.categories : []
                ScrollBar.vertical: ScrollBar {}
                Keys.onReturnPressed: currentItem?.click()
                delegate: StudioButton {
                    required property string modelData
                    width: categoryList.width - 10
                    checked: categoryList.activeFocus && ListView.isCurrentItem
                    leading: true
                    text: launcher.categoryLabel(modelData)
                    onClicked: launcher.selectCategory(modelData)
                }
                Label {
                    anchors.centerIn: parent
                    visible: !categoryList.count
                    text: "No application categories available"
                }
            }
            MenuContent { position: "favorites" }
            ListView {
                visible: !launcher.showCategories && !!launcher.options.favorites && !!launcher.favorites.length && !launcher.side && !launcher.home && !launcher.filtering
                Layout.fillWidth: true
                Layout.preferredHeight: 58
                id: favoriteStrip
                Keys.onReturnPressed: currentItem?.click()
                Keys.onEnterPressed: currentItem?.click()
                orientation: ListView.Horizontal
                clip: true
                spacing: 5
                BackgroundPicture { z: -1; picture: launcher.images.favorites || "" }
                model: launcher.favorites
                delegate: ToolButton {
                    required property var modelData
                    checked: favoriteStrip.activeFocus && ListView.isCurrentItem
                    width: launcher.options.favoriteWidth || 94
                    height: 56
                    text: modelData.name
                    icon.name: modelData.iconSource ? "" : modelData.iconName
                    icon.source: modelData.iconSource || ""
                    icon.color: "transparent"
                    display: AbstractButton.TextUnderIcon
                    onClicked: launcher.editing ? launcher.inspect("favorites") : launcher.choose(modelData)
                }
            }
            MenuContent { position: "grid" }
            RowLayout {
                visible: !launcher.showCategories && launcher.home && !launcher.filtering
                Layout.fillWidth: true
                Label {
                    text: launcher.pinnedPage ? "Pinned" : "All applications"
                    color: launcher.ink
                    font.bold: true
                    Layout.fillWidth: true
                }
                StudioButton {
                    objectName: "toggleLauncherPage"
                    text: launcher.pinnedPage ? "All apps  ›" : "‹  Pinned"
                    onClicked: {
                        launcher.browsing = !launcher.browsing;
                        list.positionViewAtBeginning();
                        list.currentIndex = 0;
                    }
                }
            }
            GridLayout {
                id: appArea
                visible: !launcher.showCategories
                Layout.fillWidth: true
                Layout.fillHeight: true
                columns: launcher.pinnedPage ? 1 : 2
                rowSpacing: 10
                columnSpacing: 10
                readonly property var otherApps: launcher.pinnedPage
                    ? launcher.applications.filter(app => !launcher.pins.includes(app.id)).slice(0, 6) : []
                readonly property bool showMore: otherApps.length > 0 &&
                    height >= 170 + Math.ceil(launcher.favorites.length / launcher.columns) * launcher.rowHeight
                GridView {
                    id: list
                    BackgroundPicture { z: -1; picture: launcher.images.grid || "" }
                    cacheBuffer: 0
                    objectName: "launcherEntries"
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    cellWidth: Math.max(1, Math.floor((width - 10) / launcher.columns))
                    cellHeight: launcher.rowHeight
                    model: launcher.results
                    onModelChanged: {
                        currentIndex = model.length ? 0 : -1;
                        positionViewAtBeginning();
                    }
                    keyNavigationEnabled: true
                    boundsBehavior: Flickable.StopAtBounds
                    Keys.onReturnPressed: launcher.choose(launcher.results[currentIndex])
                    Keys.onEnterPressed: launcher.choose(launcher.results[currentIndex])
                    Keys.onUpPressed: event => {
                        if (search.visible && currentIndex < launcher.columns)
                            search.forceActiveFocus();
                        else
                            event.accepted = false;
                    }
                    delegate: ItemDelegate {
                        id: entry
                        required property var modelData
                        required property int index
                        objectName: "applicationEntry"
                        width: list.cellWidth - 3
                        height: list.cellHeight - 3
                        padding: 0
                        clip: true
                        hoverEnabled: true
                        Accessible.name: modelData.name
                        readonly property bool focused: GridView.isCurrentItem &&
                            (list.activeFocus || (search.activeFocus && !!search.text.trim()))
                        Accessible.selected: focused
                        background: Rectangle {
                            radius: 6
                            border.color: entry.focused || entry.hovered || (entry.index === 0 && launcher.selection === "entry") ? launcher.accent : "transparent"
                            color: entry.down ? Qt.alpha(launcher.accent, .42) : entry.hovered || entry.focused ? Qt.alpha(launcher.accent, .24) : launcher.colors.secondary
                        }
                        contentItem: Item {
                            WidgetNode {
                                id: card
                                objectName: "applicationItem"
                                anchors.centerIn: parent
                                width: Math.max(1, parent.width - 18)
                                node: launcher.templateNode
                                selectedPath: launcher.selection === "entry" ? launcher.selectedPath : ""
                                itemData: entry.modelData.genericName ? entry.modelData : Object.assign({}, entry.modelData, {
                                    genericName: undefined
                                })
                                dataSource: launcher.provider
                                revision: launcher.revision
                                accent: launcher.accent
                                preview: true
                                enabled: false
                                simulated: launcher.simulated || (entry.down ? "pressed" : entry.hovered ? "hover" : entry.focused ? "focused" : "")
                                scale: Math.min(1, (entry.height - 4) / Math.max(1, implicitHeight))
                            }
                        }
                        function menu() {
                            if (launcher.editing) {
                                launcher.inspect("entry");
                                return;
                            }
                            const pos = mapToItem(launcher, 0, height);
                            launcher.context(modelData, pos.x, pos.y);
                        }
                        onClicked: if (!launcher.editing) launcher.choose(modelData)
                        TapHandler {
                            enabled: launcher.editing
                            onTapped: point => {
                                const p = card.mapFromItem(entry, point.position);
                                if (card.contains(p))
                                    launcher.inspectTemplate(card.pathAt(p));
                                else
                                    launcher.inspect("grid");
                            }
                        }
                        onPressAndHold: menu()
                        TapHandler {
                            acceptedButtons: Qt.RightButton
                            onTapped: entry.menu()
                        }
                    }
                    ScrollBar.vertical: ScrollBar {}
                }
                Rectangle {
                    id: rail
                    objectName: "launcherFavoritesRail"
                    visible: (launcher.side && !launcher.filtering) || appArea.showMore
                    readonly property bool tiled: launcher.placement === "tiles"
                    Layout.fillHeight: !launcher.pinnedPage
                    Layout.fillWidth: launcher.pinnedPage
                    Layout.preferredHeight: launcher.pinnedPage ? Math.min(182, appArea.height - launcher.rowHeight - 10) : -1
                    Layout.preferredWidth: launcher.pinnedPage ? -1 : Math.round(body.width * (tiled ? .48 : .36))
                    radius: 9
                    color: launcher.colors.tertiary
                    BackgroundPicture { picture: launcher.images.favorites || "" }
                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 10
                        spacing: 8
                        Label {
                            text: launcher.pinnedPage ? "More apps" : rail.tiled ? "Pinned tiles" : "Favorites"
                            color: launcher.ink
                            font.bold: true
                            TapHandler { enabled: launcher.editing; onTapped: launcher.inspect("favorites") }
                        }
                        GridView {
                            id: shortcuts
                            objectName: "launcherShortcuts"
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            clip: true
                            model: !rail.visible ? [] : launcher.pinnedPage ? appArea.otherApps : launcher.favorites
                            cellWidth: Math.max(1, Math.floor(width / (launcher.pinnedPage && width >= 380 ? 2 : rail.tiled ?
                                Math.max(1, Math.floor(width / (launcher.options.favoriteWidth || 94))) : 1)))
                            cellHeight: rail.tiled ? 90 : 44
                            boundsBehavior: Flickable.StopAtBounds
                            Keys.onReturnPressed: launcher.choose(model[currentIndex])
                            Keys.onEnterPressed: launcher.choose(model[currentIndex])
                            ScrollBar.vertical: ScrollBar {}
                            delegate: ItemDelegate {
                                id: shortcut
                                required property var modelData
                                required property int index
                                width: Math.max(1, shortcuts.cellWidth - 4)
                                height: shortcuts.cellHeight - 4
                                clip: true
                                padding: 0
                                hoverEnabled: true
                                Accessible.name: modelData.name
                                readonly property bool lit: hovered || (shortcuts.activeFocus && GridView.isCurrentItem)
                                background: Rectangle {
                                    radius: rail.tiled ? 5 : 7
                                    color: shortcut.lit ? Qt.alpha(launcher.accent, .4)
                                        : rail.tiled ? Qt.alpha(launcher.accent, .18 + (shortcut.index % 3) * .07) : "transparent"
                                    border.color: shortcut.lit ? launcher.accent : "transparent"
                                }
                                contentItem: Item {
                                    WidgetNode {
                                        anchors.centerIn: parent
                                        width: Math.max(1, parent.width - 14)
                                        node: Presentation.applicationItem({columns: rail.tiled ? 2 : 1,
                                            descriptions: false, background: launcher.color.toString()})
                                        itemData: shortcut.modelData
                                        dataSource: launcher.provider
                                        revision: launcher.revision
                                        accent: launcher.accent
                                        preview: true
                                        enabled: false
                                    }
                                }
                                onClicked: launcher.editing ? launcher.inspect("favorites") : launcher.choose(modelData)
                                TapHandler {
                                    acceptedButtons: Qt.RightButton
                                    onTapped: {
                                        const pos = shortcut.mapToItem(launcher, 0, shortcut.height);
                                        if (launcher.editing) launcher.inspect("favorites");
                                        else launcher.context(shortcut.modelData, pos.x, pos.y);
                                    }
                                }
                            }
                            Label {
                                anchors.fill: parent
                                visible: !launcher.favorites.length
                                text: "Pin apps on the taskbar to show them here."
                                wrapMode: Text.Wrap
                                color: launcher.ink
                            }
                        }
                    }
                }
            }
            LayoutItemProxy {
                visible: !!launcher.options.searchBottom
                target: searchBlock
                Layout.fillWidth: true
            }
            MenuContent { position: "footer" }
            RowLayout {
                visible: launcher.options.categories !== false || (!!launcher.options.powerMenu && !!launcher.options.sessionActions?.length)
                Layout.fillWidth: true
                StudioButton {
                    id: more
                    objectName: "launcherMore"
                    visible: launcher.options.categories !== false
                    text: launcher.showCategories ? "‹  Back" : "More options  ›"
                    hint: "Browse applications by category"
                    onClicked: {
                        launcher.showCategories = !launcher.showCategories;
                        if (launcher.showCategories) categoryList.forceActiveFocus();
                        else list.forceActiveFocus();
                    }
                }
                Item { Layout.fillWidth: true }
                StudioButton {
                    id: power
                    objectName: "launcherPower"
                    visible: !!launcher.options.powerMenu && !!launcher.options.sessionActions?.length
                    text: "⏻  Power"
                    onClicked: {
                        launcher.powerOpen = true;
                        // Wait for navigation before selecting a session action.
                        powerChoices.forceActiveFocus(Qt.OtherFocusReason);
                    }
                }
            }
            SessionActions {
                colors: launcher.colors
                Layout.fillWidth: true
                visible: !launcher.options.powerMenu && actions.length > 0
                actions: launcher.options.sessionActions || []
                backend: launcher.actionHost?.sessionBackend ?? null
                onDismiss: launcher.dismiss()
            }
            Label {
                Layout.fillWidth: true
                elide: Text.ElideRight
                visible: !!text
                text: launcher.failure || (!launcher.showCategories && !list.count ? "No matching applications" : "")
                color: launcher.ink
            }
        }
    }
    Repeater {
        model: (launcher.options.content?.children || []).map((n, i) => ({n, i})).filter(e => e.n.placement && e.n.placement !== "flow")
        delegate: WidgetNode {
            required property var modelData
            node: modelData.n
            nodePath: String(modelData.i)
            objectName: "menuContent:" + nodePath
            placementParent: body
            x: body.x + layerX
            y: body.y + layerY
            z: node.zIndex ?? 1
            designing: launcher.editing
            enabled: designing || node.hitTest !== false
            preview: designing || !launcher.actionHost
            popupHost: launcher.actionHost
            menuHost: nestedMenus
            dataSource: launcher.provider
            revision: launcher.revision
            accent: launcher.accent
            selectedPath: launcher.selection === "content" ? launcher.selectedPath : ""
            onPicked: path => launcher.inspectContent(path)
            onMoved: (path, px, py) => launcher.placeNode(path, px, py)
        }
    }
    // Keep the launcher and its search results mounted underneath the choices.
    Item {
        id: powerLayer
        objectName: "powerPopover"
        anchors.fill: parent
        visible: launcher.powerOpen && power.visible
        z: 103
        MouseArea {
            anchors.fill: parent
            acceptedButtons: Qt.AllButtons
            onPressed: launcher.closePower()
            onWheel: wheel => wheel.accepted = true
        }
        Rectangle {
            objectName: "powerCard"
            readonly property real bottomEdge: body.y + body.height - power.height - 20 -
                (launcher.floating && launcher.header.pictureY === 10000 && portrait.z >= 0 ? launcher.reach : 0)
            x: body.x + body.width - width - 12
            y: bottomEdge - height
            width: Math.min(218, body.width - 24)
            height: Math.min(bottomEdge - body.y - 8, powerChoices.implicitHeight + 14)
            radius: 11
            color: launcher.colors.secondary
            border.color: launcher.colors.border
            MouseArea { anchors.fill: parent; acceptedButtons: Qt.AllButtons }
            Flickable {
                anchors.fill: parent
                anchors.margins: 7
                clip: true
                contentHeight: powerChoices.implicitHeight
                boundsBehavior: Flickable.StopAtBounds
                ScrollBar.vertical: ScrollBar {}
                SessionActions {
                    id: powerChoices
                    width: parent.width
                    vertical: true
                    compact: true
                    colors: launcher.colors
                    actions: launcher.options.sessionActions || []
                    backend: launcher.actionHost?.sessionBackend ?? null
                    onDismiss: launcher.dismiss()
                    Keys.onEscapePressed: launcher.closePower()
                    Keys.onDownPressed: launcher.cycleFocus(false)
                    Keys.onUpPressed: launcher.cycleFocus(true)
                }
            }
        }
    }
    MenuStack {
        store: launcher.store
        colors: launcher.colors
        id: nestedMenus
        anchors.fill: body
        z: 102
        provider: launcher.provider
        revision: launcher.revision
        accent: launcher.accent
        host: launcher.actionHost
        applications: launcher.applications
        onDismiss: {
            if (pages.length) launcher.dismiss();
            else if (opener?.visible && opener.enabled) opener.forceActiveFocus(Qt.TabFocusReason);
            else if (search.visible) search.forceActiveFocus();
            else launcher.cycleFocus(false);
        }
    }
}
