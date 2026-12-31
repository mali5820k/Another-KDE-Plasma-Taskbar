// SPDX-License-Identifier: MIT
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "Presentation.js" as Presentation

Rectangle {
    id: canvas
    objectName: "studioCanvas"
    readonly property alias previewItem: componentPreview
    required property var s
    color: s.floorColor
    property int resolution: 0
    property string requestedDisplay: ""
    readonly property var displays: manager.displays
    readonly property var primary: displays.find(d => d.primary) || displays[0]
    function trayPosition() {
        for (let i = 0; i < regions.count; ++i) {
            const strip = regions.itemAt(i)?.placedItems
            if (!strip) continue
            for (const tile of strip.children) {
                if (tile.modelData?.id !== canvas.s.elementId) continue
                // Hidden bells open through overflow. Use the tray in that case.
                const target = tile.trayStrip?.notificationAnchor() || tile
                const point = target.mapToItem(screen, target.width / 2, target.height / 2)
                return Presentation.bannerPosition(point.x, point.y, screen.width, screen.height)
            }
        }
        return ""
    }
    function includesDisplay(panel, name) {
        if (!panel) return false;
        const main = displays.find(d => d.name === panel.display) || primary;
        return main?.name === name || (panel.mirrorDisplays && !panel.excludedDisplays.includes(name));
    }
    readonly property var output: displays.find(d => d.name === requestedDisplay && includesDisplay(p, d.name))
        || displays.find(d => d.name === p?.display) || primary
    function previewDisplay(display, panel) {
        if (!panel) {
            s.select();
            s.desktop = true;
            return;
        }
        if (p?.id !== panel.id) s.choosePanel(panel.id);
        requestedDisplay = display.name;
        resolution = 0;
        density = 1;
        displayZoom = 1;
    }
    // Display scaling changes the simulated logical resolution. Canvas zoom
    // is independent and must never change the panel's saved dimensions.
    property real density: 1
    property real zoom: height < 660 ? 2 : 2.75
    property real displayZoom: 1
    readonly property var p: s.panel
    readonly property bool v: s.vertical
    readonly property real logicalWidth: resolution ? resolution / density : (output?.width || 1280)
    readonly property real logicalHeight: resolution ? logicalWidth * 9 / 16 : (output?.height || 720)
    readonly property real aspect: logicalWidth / logicalHeight
    readonly property string observedPanel: !s.previewCount && p && manager.runtimePanelIds.includes(p.id)
        && p.elements.some(e => e.type === "launchers") ? p.id : ""
    onObservedPanelChanged: manager.observeTaskCounts(observedPanel)
    Component.onCompleted: manager.observeTaskCounts(observedPanel)
    readonly property var samples: {
        const pins = p?.launchers || [];
        const entries = pins.map(id => installedApps.find(app => app.id === id) || Object.assign({
                name: id,
                iconName: "application-x-executable"
            }, applicationCatalog.taskMetadata(id)));
        if (!s.previewCount && !entries.length)
            return examples;
        const count = s.previewCount || entries.length;
        return Array.from({
            length: count
        }, (_, i) => {
            const app = entries[i] || installedApps[(i - entries.length) % installedApps.length] || examples[i % examples.length];
            const windows = s.previewCount ? (i === 1 ? 3 : i % 3 === 2 ? 0 : 1)
                : (manager.taskCounts[app.id] ?? manager.taskCounts[pins[i]] ?? 0);
            return Object.assign({}, app, {
                title: app.name,
                running: s.previewCount || observedPanel ? windows > 0 : i % 3 !== 2,
                active: i === 0 && (!observedPanel || windows > 0),
                audioState: s.previewCount && i === 1 ? 2 : 0,
                grouped: windows > 1,
                count: windows,
                newInstance: true
            });
        });
    }
    property var examples: [
        {
            iconName: "system-file-manager",
            name: "Files",
            title: "Documents",
            running: true,
            active: true,
            grouped: false,
            count: 1
        },
        {
            iconName: "internet-web-browser",
            name: "Browser",
            title: "Web",
            running: true,
            grouped: false,
            count: 1
        },
        {
            iconName: "utilities-terminal",
            name: "Terminal",
            title: "Shell",
            running: true,
            count: 1
        },
        {
            iconName: "accessories-text-editor",
            name: "Text",
            title: "Draft",
            count: 0
        }
    ]
    property var tray: [
        {
            iconName: "audio-volume-high",
            title: "Volume",
            symbolic: true
        },
        {
            iconName: "network-wireless",
            title: "Network",
            symbolic: true
        }
    ]
    function sample(e, i) {
        return e?.type === "tray" ? tray[i] : e?.type === "launchers" ? samples[i] : ({});
    }
    function stretch(n) {
        return Math.max(.25, Math.min(6, n));
    }
    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 14
        spacing: 12
        ListView {
            id: monitors
            visible: canvas.displays.length > 1 && !canvas.s.isolated
            Layout.fillWidth: true
            Layout.preferredHeight: 80
            clip: true
            orientation: ListView.Horizontal
            spacing: 8
            model: canvas.displays
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.horizontal: ScrollBar {}
            currentIndex: canvas.displays.findIndex(d => d.name === canvas.output?.name)
            onCurrentIndexChanged: if (currentIndex >= 0) positionViewAtIndex(currentIndex, ListView.Contain)
            delegate: Rectangle {
                id: monitor
                required property var modelData
                required property int index
                readonly property var panels: canvas.s.panels.filter(p => canvas.includesDisplay(p, modelData.name))
                readonly property bool affected: canvas.includesDisplay(canvas.p, modelData.name)
                readonly property bool selected: affected && canvas.output?.name === modelData.name
                readonly property var target: affected ? canvas.p : panels[0]
                width: Math.max(192, (monitors.width - (monitors.count - 1) * monitors.spacing) / Math.max(1, monitors.count))
                height: 72
                radius: 8
                color: selected ? Qt.alpha(canvas.s.green, .12) : canvas.s.pane
                border.color: selected ? canvas.s.green : canvas.s.line
                Rectangle {
                    id: mini
                    anchors.verticalCenter: parent.verticalCenter
                    readonly property real ratio: monitor.modelData.width / monitor.modelData.height
                    width: Math.min(64, 48 * ratio)
                    height: width / ratio
                    x: (82 - width) / 2
                    color: "#263d39"
                    radius: 3
                    border.color: "#76908a"
                    Repeater {
                        model: monitor.panels
                        Rectangle {
                            required property var modelData
                            readonly property bool vertical: ["left", "right"].includes(modelData.edge)
                            readonly property real length: (vertical ? mini.height : mini.width) - 4
                            readonly property real span: Math.max(3, length * (modelData.lengthMode === "percent"
                                ? modelData.lengthValue / 10000 : modelData.lengthMode === "fixed"
                                ? Math.min(1, modelData.lengthValue / (vertical ? monitor.modelData.height : monitor.modelData.width))
                                : modelData.lengthMode === "fit" ? .55 : 1))
                            readonly property real start: 2 + (length - span) * (modelData.alignment === "start" ? 0 : modelData.alignment === "end" ? 1 : .5)
                            width: vertical ? 3 : span
                            height: vertical ? span : 3
                            x: vertical ? (modelData.edge === "left" ? 2 : mini.width - 5) : start
                            y: vertical ? start : (modelData.edge === "top" ? 2 : mini.height - 5)
                            color: canvas.p?.id === modelData.id ? canvas.s.green : "#b3c4d7"
                            radius: 1
                        }
                    }
                }
                StudioButton {
                    objectName: "monitor:" + monitor.modelData.name
                    anchors.fill: parent
                    subtle: true
                    Accessible.name: monitor.modelData.name + " · " + (monitor.target?.name || "No taskbar")
                    hint: monitor.panels.length ? monitor.panels.map(p => p.name + " · " + p.edge).join("\n") : "Manage displays"
                    onClicked: canvas.previewDisplay(monitor.modelData, monitor.target)
                    contentItem: Item {}
                }
                Column {
                    x: 82
                    y: 6
                    width: parent.width - x - 8
                    Label {
                        text: monitor.modelData.name
                        font.bold: true
                        width: parent.width
                        elide: Text.ElideRight
                    }
                    Label {
                        text: monitor.modelData.width + " × " + monitor.modelData.height
                        font.pixelSize: 11
                        color: canvas.s.muted
                    }
                    Label {
                        visible: monitor.panels.length <= 1
                        text: monitor.target?.name || "No taskbar"
                        textFormat: Text.PlainText
                        color: monitor.affected ? canvas.s.green : canvas.s.muted
                        width: parent.width
                        elide: Text.ElideRight
                    }
                    StudioCombo {
                        visible: monitor.panels.length > 1
                        width: parent.width
                        height: 26
                        Accessible.name: "Taskbar on " + monitor.modelData.name
                        textElide: Text.ElideMiddle
                        model: monitor.panels.map(p => canvas.s.titleCase(p.edge) + " · " + p.name)
                        currentIndex: Math.max(0, monitor.panels.findIndex(p => p.id === canvas.p?.id))
                        onActivated: i => canvas.previewDisplay(monitor.modelData, monitor.panels[i])
                    }
                }
            }
        }
        Flickable {
            id: view
            Layout.fillWidth: true
            Layout.fillHeight: true
            visible: !canvas.s.isolated
            clip: true
            contentWidth: Math.max(width, screen.width)
            contentHeight: Math.max(height, screen.height)
            boundsBehavior: Flickable.StopAtBounds
            Item {
                id: screen
                width: Math.min(view.width, view.height * canvas.aspect) * canvas.displayZoom
                height: width / canvas.aspect
                x: Math.max(0, (view.width - width) / 2)
                y: Math.max(0, (view.height - height) / 2)
                clip: true
                Canvas {
                    anchors.fill: parent
                    onPaint: {
                        const c = getContext("2d");
                        c.reset();
                        c.scale(width / 1000, height / 600);
                        let sky = c.createRadialGradient(630, 380, 20, 630, 380, 740);
                        sky.addColorStop(0, "#b8cfa8");
                        sky.addColorStop(.52, "#597464");
                        sky.addColorStop(1, "#233932");
                        c.fillStyle = sky;
                        c.fillRect(0, 0, 1000, 600);
                        function dune(y, curves, light, shadow, from, to) {
                            const g = c.createLinearGradient(0, from, 130, to);
                            g.addColorStop(0, light);
                            g.addColorStop(1, shadow);
                            c.fillStyle = g;
                            c.beginPath();
                            c.moveTo(0, y);
                            for (let pts of curves)
                                c.bezierCurveTo(...pts);
                            c.lineTo(1000, 600);
                            c.lineTo(0, 600);
                            c.closePath();
                            c.fill();
                        }
                        dune(267, [[200, 340, 230, 222, 405, 272], [700, 350, 790, 280, 1000, 210]], "#566e59", "#152822", 240, 460);
                        dune(218, [[122, 220, 178, 305, 345, 322], [552, 353, 630, 440, 1000, 380]], "#33473b", "#13251f", 210, 420);
                        dune(477, [[200, 451, 278, 448, 439, 386], [666, 314, 745, 304, 877, 226], [935, 192, 977, 174, 1000, 171]], "#789378", "#12251f", 295, 580);
                        dune(524, [[430, 536, 696, 354, 1000, 317]], "#4d6652", "#0c1c19", 443, 730);
                        dune(474, [[212, 394, 340, 495, 695, 524], [820, 545, 934, 537, 1000, 523]], "#385044", "#101b1a", 444, 558);
                    }
                }
                MouseArea {
                    anchors.fill: parent
                    onClicked: {
                        canvas.s.select();
                        canvas.s.desktop = true;
                    }
                }
                Rectangle {
                    visible: canvas.s.guides && canvas.p?.visibility === "always"
                    color: "#3556c9eb"
                    width: canvas.v ? bar.margin + bar.thickness : screen.width
                    height: canvas.v ? screen.height : bar.margin + bar.thickness
                    x: canvas.p?.edge === "right" ? screen.width - width : 0
                    y: canvas.p?.edge === "bottom" ? screen.height - height : 0
                }
                Rectangle {
                    id: bar
                    Rectangle {
                        anchors.fill: parent
                        z: 4
                        visible: canvas.s.guides && !canvas.s.element
                        color: "transparent"
                        border.color: "#78d2ff"
                    }
                    visible: !!canvas.p
                    property real factor: screen.width / canvas.logicalWidth
                    property real margin: Math.max(6, (canvas.p?.floatingMargin || 0) * factor)
                    property real available: Math.max(1, (canvas.v ? screen.height : screen.width) - 2 * margin)
                    property bool hasDesktop: !!canvas.p?.elements.some(e => e.type === "tray" && e.options.desktop !== false)
                    property real extent: Math.max(1, total - (hasDesktop ? Presentation.desktopExtent(thickness) : 0))
                    property real total: {
                        if (canvas.p?.lengthMode === "percent")
                            return available * canvas.p.lengthValue / 10000;
                        if (canvas.p?.lengthMode === "fixed")
                            return Math.min(available, canvas.p.lengthValue * factor);
                        if (canvas.p?.lengthMode === "fit") {
                            let needed = 50;
                            for (let i = 0; i < regions.count; i++) {
                                const cell = regions.itemAt(i);
                                if (cell)
                                    needed = Math.max(needed, (cell.used + 2 * cell.inset) * 10000 / (cell.modelData.end - cell.modelData.start));
                            }
                            return Math.min(available, needed + (hasDesktop ? Presentation.desktopExtent(thickness) : 0));
                        }
                        return available;
                    }
                    property real offset: margin + (available - total) * (canvas.p?.alignment === "start" ? 0 : canvas.p?.alignment === "end" ? 1 : .5)
                    property real thickness: Math.max(24, (canvas.p?.height || 44) * Math.max(.8, factor))
                    width: canvas.v ? thickness : total
                    height: canvas.v ? total : thickness
                    Rectangle {
                        visible: bar.hasDesktop
                        width: Presentation.desktopDiameter(bar.thickness)
                        height: width
                        radius: width / 2
                        color: "transparent"
                        border.color: "#edf2f4"
                        border.width: Math.max(2, Math.round(width / 8))
                        x: (canvas.v ? bar.width / 2 : bar.width - Presentation.desktopExtent(bar.thickness) / 2) - radius
                        y: (canvas.v ? bar.height - Presentation.desktopExtent(bar.thickness) / 2 : bar.height / 2) - radius
                        TapHandler {
                            onTapped: {
                                const tray = canvas.p.elements.find(e => e.type === "tray" && e.options.desktop !== false);
                                canvas.s.select(tray.regionId, tray.id);
                            }
                        }
                    }
                    x: !canvas.v ? offset : canvas.p?.edge === "left" ? margin : screen.width - width - margin
                    y: canvas.v ? offset : canvas.p?.edge === "top" ? margin : screen.height - height - margin
                    readonly property bool distributed: !!canvas.p?.style.distributed
                    PanelArtwork { visible: !bar.distributed; style: canvas.p?.style }
                    color: distributed ? "transparent" : canvas.p?.style.background || "#202225"
                    PanelGlass { id: glass; base: bar.color; verticalPanel: canvas.v }
                    gradient: !distributed && canvas.p?.style.glass ? glass : null
                    radius: canvas.p?.style.radius >= 0 ? canvas.p.style.radius : canvas.p?.floatingMargin ? 8 : 2
                    border.color: canvas.p?.style.borderColor || "transparent"
                    border.width: distributed ? 0 : canvas.p?.style.borderWidth || 0
                    Rectangle {
                        anchors.fill: parent
                        radius: parent.radius
                        color: "transparent"
                        border.color: canvas.s.green
                        visible: canvas.s.guides && !canvas.s.region && !canvas.s.desktop
                    }
                    Repeater {
                        id: regions
                        property int revision: 0
                        onItemAdded: revision++
                        onItemRemoved: revision++
                        model: canvas.p?.regions || []
                        delegate: Item {
                            id: cell
                            required property var modelData
                            readonly property Item placedItems: strip
                            readonly property real used: (canvas.v ? strip.implicitHeight : strip.implicitWidth) + 8
                            readonly property real inset: bar.distributed ? 8 : 0
                            RegionSurface {
                                parent: bar
                                z: -1
                                panelStyle: canvas.p?.style || ({})
                                region: cell.modelData
                                vertical: canvas.v
                                start: vertical ? cell.y : cell.x
                                available: vertical ? cell.height : cell.width
                                strip: cell.placedItems
                                desktop: bar.hasDesktop
                            }
                            readonly property real usedExtent: (canvas.v ? strip.height : strip.width) * strip.scale
                            readonly property real placedStart: canvas.v ? y + strip.y : x + strip.x
                            readonly property var bounds: Presentation.regionBounds(modelData, bar.extent, inset, 4, canvas.p?.elements || [], regions, bar.thickness)
                            x: canvas.v ? 0 : bounds.start
                            y: canvas.v ? bounds.start : 0
                            width: canvas.v ? bar.thickness : Math.max(1, bounds.end - bounds.start)
                            height: canvas.v ? Math.max(1, bounds.end - bounds.start) : bar.thickness
                            z: modelData.id === "center" ? 1 : 0
                            clip: true
                            Rectangle {
                                anchors.fill: regionHit
                                color: area.containsDrag ? Qt.alpha(canvas.s.green, .3) : bar.distributed ? "transparent" : cell.modelData.background
                                border.color: canvas.s.green
                                border.width: canvas.s.region?.id === cell.modelData.id && !canvas.s.element ? 2 : 0
                            }
                            MouseArea {
                                id: regionHit
                                x: canvas.v ? 0 : bar.extent * cell.modelData.start / 10000 + cell.inset - cell.x
                                y: canvas.v ? bar.extent * cell.modelData.start / 10000 + cell.inset - cell.y : 0
                                width: canvas.v ? cell.width : bar.extent * (cell.modelData.end - cell.modelData.start) / 10000 - 2 * cell.inset
                                height: canvas.v ? bar.extent * (cell.modelData.end - cell.modelData.start) / 10000 - 2 * cell.inset : cell.height
                                onClicked: canvas.s.select(cell.modelData.id)
                                onDoubleClicked: canvas.s.select()
                            }
                            DropArea {
                                id: area
                                anchors.fill: regionHit
                                onDropped: drop => canvas.s.insert(drop.source.entry, cell.modelData.id)
                            }
                            Grid {
                                id: strip
                                spacing: {
                                    if (cell.modelData.alignment !== "stretch" || canvas.p?.lengthMode === "fit" || tiles.count < 2)
                                        return 2;
                                    let total = 0;
                                    for (let i = 0; i < tiles.count; i++) {
                                        let item = tiles.itemAt(i);
                                        if (item)
                                            total += canvas.v ? item.height : item.width;
                                    }
                                    return Math.max(2, ((canvas.v ? cell.height : cell.width) - total) / (tiles.count - 1));
                                }
                                columns: canvas.v ? 1 : Math.max(1, tiles.count)
                                x: canvas.v ? (parent.width - width * scale) / 2 : Presentation.regionOffset(cell.modelData, cell.width, width * scale, cell.x, bar.total)
                                y: canvas.v ? Presentation.regionOffset(cell.modelData, cell.height, height * scale, cell.y, bar.total) : (parent.height - height * scale) / 2
                                scale: Math.min(1, canvas.v ? parent.height / Math.max(1, height) : parent.width / Math.max(1, width))
                                transformOrigin: Item.TopLeft
                                Repeater {
                                    id: tiles
                                    model: canvas.p?.elements.filter(e => e.regionId === cell.modelData.id) || []
                                    delegate: Rectangle {
                                        id: tile
                                        readonly property var trayStrip: trayPreview.item
                                        required property int index
                                        objectName: "tile:" + modelData.id
                                        required property var modelData
                                        property bool repeated: ["launchers", "tray"].includes(modelData.type)
                                        property var templateNode: canvas.s.templateFor(modelData)
                                        color: pointer.containsMouse ? "#30ffffff" : "transparent"
                                        border.width: canvas.s.elementId === modelData.id && canvas.s.guides ? 2 : 0
                                        border.color: canvas.s.green
                                        radius: 4
                                        readonly property bool tasks: modelData.type === "launchers"
                                        width: canvas.v ? bar.thickness : pager.visible ? pager.available : modelData.type === "tray" ? trayPreview.implicitWidth : icons.implicitWidth + (tile.tasks ? pager.edgeSpace : 10)
                                        height: canvas.v ? (pager.visible ? pager.available : modelData.type === "tray" ? trayPreview.implicitHeight : icons.implicitHeight + (tile.tasks ? pager.edgeSpace : 8)) : bar.thickness
                                        Loader {
                                            id: trayPreview
                                            active: tile.modelData.type === "tray"
                                            anchors.centerIn: parent
                                            sourceComponent: StatusStrip {
                                                options: tile.modelData.options
                                                entries: tile.modelData.presentation?.type ? canvas.tray : []
                                                thickness: Math.min(42, Math.max(22, bar.thickness - 10))
                                                highlightSpan: Presentation.highlightSpan(bar.thickness)
                                                templateNode: tile.modelData.presentation
                                                vertical: canvas.v
                                                available: Math.max(0, (canvas.v ? cell.height : cell.width) - 64)
                                                provider: previewProvider
                                                revision: previewProvider.revision
                                                editing: true
                                                accent: canvas.s.panelAccent
                                            }
                                        }
                                        TaskPager {
                                            id: pager
                                            tasks: tile.tasks ? canvas.samples : []
                                            options: tile.modelData.options
                                            thickness: Math.round(bar.thickness)
                                            vertical: canvas.v
                                            available: Math.max(1, (vertical ? cell.height : cell.width) / Math.max(1, tiles.count))
                                            x: vertical ? (tile.width - width) / 2 : tile.width - width
                                            y: vertical ? tile.height - height : (tile.height - height) / 2
                                        }
                                        Grid {
                                            id: icons
                                            readonly property var offsets: {
                                                if (!canvasPointer.hovered || !tile.modelData.options.magnification || tile.modelData.options.displace === false)
                                                    return [];
                                                const start = canvas.v ? strip.y : strip.x;
                                                const end = (canvas.v ? cell.height - strip.height : cell.width - strip.width) - start;
                                                return Presentation.dockOffsets(previewTasks, tile.index === 0 ? start : strip.spacing, tile.index === tiles.count - 1 ? end : strip.spacing);
                                            }
                                            HoverHandler {
                                                id: canvasPointer
                                            }
                                            anchors.centerIn: parent
                                            anchors.horizontalCenterOffset: !canvas.v && pager.visible ? -pager.width / 2 : 0
                                            anchors.verticalCenterOffset: canvas.v && pager.visible ? -pager.height / 2 : 0
                                            columns: canvas.v ? 1 : Math.max(1, previewTasks.count)
                                            verticalItemAlignment: Grid.AlignVCenter
                                            horizontalItemAlignment: Grid.AlignHCenter
                                            spacing: Presentation.taskSpacing(tile.modelData.options, bar.thickness)
                                            scale: Math.min(1, (bar.thickness - 4) / Math.max(1, canvas.v ? width : height))
                                            Repeater {
                                                id: previewTasks
                                                model: pager.entries
                                                TaskFace {
                                                    itemSpacing: icons.spacing
                                                    offsets: icons.offsets
                                                    labelBudget: pager.labelBudget(index)
                                                    flat: tile.modelData.options.style !== "boxed"
                                                    options: tile.modelData.options
                                                    vertical: canvas.v
                                                    cursor: canvasPointer.hovered ? (vertical ? canvasPointer.point.position.y : canvasPointer.point.position.x) : -1
                                                    edge: canvas.p.edge
                                                    previewHover: canvas.s.simulated === "hover" && canvas.s.element?.id === tile.modelData.id &&
                                                        index + pager.first === (canvas.s.hoverExample === null ? 0 :
                                                            canvas.samples.findIndex(app => app.running === canvas.s.hoverExample))
                                                    crossSpace: bar.thickness - 4
                                                    highlightSpan: Presentation.highlightSpan(bar.thickness)
                                                    extent: Presentation.taskExtent(options, modelData, bar.thickness)
                                                    accent: canvas.s.panelAccent
                                                    templateNode: tile.modelData.presentation
                                                    provider: previewProvider
                                                    revision: previewProvider.revision
                                                }
                                            }
                                            Repeater {
                                                model: tile.repeated ? 0 : 1
                                                WidgetNode {
                                                    required property int index
                                                    opacity: tile.modelData.type === "separator" && tile.modelData.options.hidden ? 0 : 1
                                                    node: tile.templateNode
                                                    preview: true
                                                    enabled: false
                                                    dataSource: previewProvider
                                                    revision: previewProvider.revision
                                                    accent: canvas.s.panelAccent
                                                    itemData: canvas.sample(tile.modelData, index)
                                                }
                                            }
                                        }
                                        MouseArea {
                                            id: pointer
                                            anchors.fill: parent
                                            hoverEnabled: true
                                            onClicked: canvas.s.select(cell.modelData.id, tile.modelData.id)
                                            onDoubleClicked: {
                                                canvas.s.select(cell.modelData.id, tile.modelData.id);
                                                canvas.s.isolated = true;
                                            }
                                        }
                                        DragHandler {
                                            target: null
                                            onActiveChanged: canvas.s.drag(active, {
                                                existing: tile.modelData.id,
                                                name: canvas.s.label(tile.modelData)
                                            }, tile, centroid.position)
                                            onCentroidChanged: if (active)
                                                canvas.s.drag(true, {
                                                    existing: tile.modelData.id,
                                                    name: canvas.s.label(tile.modelData)
                                                }, tile, centroid.position)
                                        }
                                        DropArea {
                                            anchors.fill: parent
                                            onDropped: drop => canvas.s.insert(drop.source.entry, cell.modelData.id, tile.modelData.id)
                                            Rectangle {
                                                width: canvas.v ? parent.width : 3
                                                height: canvas.v ? 3 : parent.height
                                                visible: parent.containsDrag
                                                color: canvas.s.green
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                    Repeater {
                        model: canvas.s.guides && canvas.p ? canvas.p.regions.length + 1 : 0
                        delegate: Item {
                            id: guide
                            required property int index
                            property var r: canvas.p?.regions[index - 1]
                            property var next: canvas.p?.regions[index]
                            property bool movable: !!r && !!next && r.end === next.start
                            property real position: dragArea.pressed ? pending : r?.end || next?.start || 0
                            property int pending: 0
                            property real at: position * bar.extent / 10000
                            x: canvas.v ? (canvas.p?.edge === "left" ? bar.width : -46) : at
                            y: canvas.v ? at : (canvas.p?.edge === "top" ? bar.height : -43)
                            width: canvas.v ? 46 : 1
                            height: canvas.v ? 1 : 43
                            Repeater {
                                model: 7
                                Rectangle {
                                    required property int index
                                    width: canvas.v ? 4 : 1
                                    height: canvas.v ? 1 : 4
                                    x: canvas.v ? index * 7 : 0
                                    y: canvas.v ? 0 : index * 6
                                    color: "#a6dfa0"
                                }
                            }
                            Rectangle {
                                width: tag.width + 9
                                height: 20
                                radius: 4
                                color: "#df16241c"
                                border.color: "#80b982"
                                x: canvas.v ? 4 : Math.min(bar.width - guide.at - width, Math.max(-guide.at, -width / 2))
                                y: canvas.v ? Math.min(bar.height - guide.at - height, Math.max(-guide.at, -10)) : canvas.p?.edge === "top" ? 27 : -6
                                Label {
                                    id: tag
                                    anchors.centerIn: parent
                                    text: Math.round(guide.position / 100) + "%"
                                    color: "#b1eeac"
                                    font.bold: true
                                    font.pixelSize: 12
                                }
                                MouseArea {
                                    id: dragArea
                                    preventStealing: true
                                    objectName: "boundary:" + guide.index
                                    anchors.fill: parent
                                    anchors.margins: -4
                                    enabled: guide.movable
                                    cursorShape: canvas.v ? Qt.SizeVerCursor : Qt.SizeHorCursor
                                    onPressed: guide.pending = guide.r.end
                                    onPositionChanged: mouse => {
                                        if (!pressed)
                                            return;
                                        const p = mapToItem(bar, mouse.x, mouse.y);
                                        guide.pending = Math.max(guide.r.start + 100, Math.min(guide.next.end - 100, Math.round((canvas.v ? p.y : p.x) * 100 / bar.extent) * 100));
                                    }
                                    onReleased: manager.updateRegion(canvas.p.id, guide.index - 1, guide.pending, guide.r.alignment)
                                }
                            }
                        }
                    }
                }
            }
        }
        Item {
            id: menuArea
            visible: canvas.s.menuScope
            Layout.fillWidth: true
            Layout.fillHeight: true
            Loader {
                active: menuArea.visible
                anchors.centerIn: parent
                sourceComponent: LauncherView {
                    store: widgetStore
                    objectName: "menuPreview"
                    colors: Presentation.popupColors(canvas.p?.style, options, canvas.s.panelAccent)
                    sampleAccount: Qt.application.arguments.includes("--smoke-test")
                        ? {name: "Alex Morgan", initials: "AM", avatar: ""} : null
                    selection: canvas.s.menuSection
                    selectedPath: canvas.s.path
                    applications: menuArea.visible ? installedApps : []
                    categories: installedCategories
                    pins: canvas.p?.launchers || []
                    provider: previewProvider
                    revision: previewProvider.revision
                    editing: true
                    simulated: canvas.s.simulated
                    options: canvas.s.options
                    accent: colors.primary
                    scale: Math.min(1, menuArea.width / implicitWidth, menuArea.height / implicitHeight)
                    onPlaceNode: (path, px, py) => {
                        canvas.s.menuSection = "content";
                        canvas.s.path = path;
                        canvas.s.patch({positionX: px, positionY: py});
                    }
                    onPlaceAvatar: (px, py) => {
                        canvas.s.changeOptions({header: Object.assign({}, options.header, {pictureX: px, pictureY: py})});
                        canvas.s.menuSection = "header";
                        canvas.s.path = "";
                    }
                    onInspectTemplate: path => {
                        canvas.s.menuSection = "entry";
                        canvas.s.path = path;
                    }
                    onInspectContent: path => {
                        canvas.s.menuSection = "content";
                        canvas.s.path = path;
                    }
                    onInspect: part => {
                        canvas.s.menuSection = part;
                        canvas.s.path = "";
                    }
                    onDismiss: {
                        canvas.s.menuEditing = false;
                        canvas.s.path = "";
                    }
                }
            }
        }
        Flickable {
            id: detail
            Layout.fillWidth: true
            Layout.fillHeight: canvas.s.isolated
            Layout.preferredHeight: Math.max(110, canvas.height * .235)
            visible: !!canvas.s.element && !canvas.s.menuScope
            clip: true
            contentWidth: Math.max(width, focusBox.width + 48)
            contentHeight: Math.max(height, focusBox.height + 48)
            boundsBehavior: Flickable.StopAtBounds
            Rectangle {
                width: detail.contentWidth
                height: detail.contentHeight
                color: "#1f2227"
                radius: 5
                border.color: "#52575c"
            }
            Rectangle {
                id: focusBox
                width: Math.max(24, componentPreview.implicitWidth * canvas.zoom + 32)
                height: Math.max(24, componentPreview.implicitHeight * canvas.zoom + 20)
                x: (detail.contentWidth - width) / 2
                y: (detail.contentHeight - height) / 2
                color: "#0e99dd90"
                border.color: canvas.s.green
                border.width: canvas.s.guides ? 2 : 0
                Loader {
                    anchors.centerIn: parent
                    scale: canvas.zoom
                    enabled: false
                    active: canvas.s.element?.type === "launchers" && !canvas.s.path &&
                            (componentPreview.simulated === "hover" || componentPreview.simulated === "active" || detailHover.hovered)
                    sourceComponent: TaskFace {
                        decorationOnly: true
                        previewHover: componentPreview.simulated === "hover" || detailHover.hovered
                        options: canvas.s.options
                        modelData: componentPreview.itemData
                        vertical: canvas.v
                        edge: canvas.p?.edge || "bottom"
                        extent: Presentation.taskExtent(options, modelData, canvas.p?.height || 44)
                        crossSpace: Math.min(extent + 4, (canvas.p?.height || 44) - 4)
                        labelBudget: extent
                        index: 0
                        cursor: -1
                        accent: canvas.s.panelAccent
                        templateNode: ({reducedMotion: true})
                        provider: previewProvider
                        revision: 0
                    }
                }
                WidgetNode {
                    id: componentPreview
                    objectName: "isolatedPreview"
                    designing: true
                    onMoved: (path, px, py) => {
                        canvas.s.path = path;
                        canvas.s.patch({positionX: px, positionY: py});
                    }
                    anchors.centerIn: parent
                    preview: true
                    node: canvas.s.element?.type === "launchers"
                          ? Presentation.taskArtwork(canvas.s.rootNode, canvas.s.options,
                                Presentation.taskExtent(canvas.s.options, itemData || {}, canvas.p.height))
                          : canvas.s.rootNode
                    scale: canvas.zoom
                    itemData: {
                        const sample = canvas.sample(canvas.s.element, 0);
                        if (canvas.s.element?.type !== "launchers") return sample;
                        if (canvas.s.simulated === "active") return Object.assign({}, sample, {active:true, running:true});
                        if (canvas.s.hoverExample === null) return sample;
                        return Object.assign({}, sample, {running: canvas.s.hoverExample, active: false,
                            grouped: false, count: canvas.s.hoverExample ? 1 : 0});
                    }
                    iconLight: Presentation.taskHover(canvas.s.options, !!itemData?.running) === "brighten" && (simulated === "hover" || detailHover.hovered)
                               ? Presentation.taskHoverIntensity(canvas.s.options) / 100 : 0
                    HoverHandler { id: detailHover }
                    accent: canvas.s.panelAccent
                    dataSource: previewProvider
                    revision: previewProvider.revision
                    simulated: canvas.s.simulated
                    selectedPath: canvas.s.path
                    onPicked: p => canvas.s.path = p
                }
                Repeater {
                    model: canvas.s.guides ? 8 : 0
                    Rectangle {
                        required property int index
                        width: 7
                        height: 7
                        radius: 1
                        color: "#c3f5bd"
                        x: [0, .5, 1, 1, 1, .5, 0, 0][index] * parent.width - 3
                        y: [0, 0, 0, .5, 1, 1, 1, .5][index] * parent.height - 3
                        MouseArea {
                            anchors.fill: parent
                            anchors.margins: -4
                            objectName: "sizeHandle:" + parent.index
                            preventStealing: true
                            cursorShape: Qt.SizeAllCursor
                            onReleased: mouse => {
                                const pos = mapToItem(focusBox, mouse.x, mouse.y);
                                let size = {};
                                if (![1, 5].includes(parent.index))
                                    size.width = Math.max(1, Math.min(4096, Math.round((2 * Math.abs(pos.x - focusBox.width / 2) - 32) / canvas.zoom)));
                                if (![3, 7].includes(parent.index))
                                    size.height = Math.max(1, Math.min(4096, Math.round((2 * Math.abs(pos.y - focusBox.height / 2) - 20) / canvas.zoom)));
                                canvas.s.mutate(() => widgetStore.setNode("", size), "");
                            }
                        }
                    }
                }
                DropArea {
                    anchors.fill: parent
                    onDropped: drop => {
                        if (drop.source.entry.primitive)
                            canvas.s.append(drop.source.entry.type);
                    }
                }
            }
            Label {
                x: 10
                y: 8
                color: "#c3cbd0"
                font.pixelSize: 11
                text: Math.round(componentPreview.implicitWidth) + " × " + Math.round(componentPreview.implicitHeight) + " px"
            }
        }
        RowLayout {
            visible: !!canvas.s.path || (canvas.s.menuScope && canvas.s.menuSection === "entry")
            Layout.alignment: Qt.AlignHCenter
            Label { text: "Align" }
            Repeater {
                model: ["start", "center", "end"]
                StudioButton {
                    required property string modelData
                    text: ({start: "Left", center: "Center", end: "Right"})[modelData]
                    primary: (canvas.s.node.alignment || "center") === modelData
                    onClicked: canvas.s.patch({alignment: modelData})
                }
            }
            StudioButton {
                visible: canvas.s.node.type === "grid"
                text: "− Column"
                enabled: (canvas.s.node.columns || 2) > 1
                onClicked: canvas.s.patch({columns: (canvas.s.node.columns || 2) - 1})
            }
            StudioButton {
                visible: canvas.s.node.type === "grid"
                text: "+ Column"
                enabled: (canvas.s.node.columns || 2) < 12
                onClicked: canvas.s.patch({columns: (canvas.s.node.columns || 2) + 1})
            }
        }
        Label {
            visible: canvas.s.guides && !!canvas.p && !canvas.s.element
            text: "Blue outline · Panel input    " + (canvas.p?.visibility === "always" ? "Shading · Reserved edge" : "No space reserved")
            color: canvas.s.muted
            Layout.fillWidth: true
            wrapMode: Text.Wrap
        }
        RowLayout {
            visible: canvas.s.element?.type === "launchers" && !canvas.s.menuScope
            Label {
                text: "Preview only · Sample apps"
                Layout.fillWidth: true
                wrapMode: Text.Wrap
            }
            StudioSpin {
                Accessible.name: "Preview sample application count"
                from: 0
                to: 64
                Layout.preferredWidth: 100
                value: canvas.s.previewCount
                onValueModified: canvas.s.previewCount = value
            }
            StudioButton {
                text: "Use pins"
                enabled: canvas.s.previewCount > 0
                onClicked: canvas.s.previewCount = 0
            }
        }
        RowLayout {
            id: tools
            visible: !canvas.s.menuScope
            property bool detailMode: !!canvas.s.element
            function setZoom(n) {
                if (detailMode)
                    canvas.zoom = canvas.stretch(n);
                else
                    canvas.displayZoom = canvas.stretch(n);
            }
            readonly property real level: detailMode ? canvas.zoom : canvas.displayZoom
            StudioButton {
                text: "Fit"
                onClicked: tools.setZoom(tools.detailMode ? Math.min((detail.width - 65) / componentPreview.implicitWidth, (detail.height - 54) / componentPreview.implicitHeight) : 1)
            }
            StudioButton {
                text: "1:1"
                hint: "Actual size"
                onClicked: tools.setZoom(tools.detailMode ? 1 : canvas.logicalWidth / Math.min(view.width, view.height * canvas.aspect))
            }
            StudioButton {
                text: "−"
                hint: "Zoom out"
                onClicked: tools.setZoom(tools.level / 1.25)
            }
            Label {
                text: Math.round(tools.level * 100) + "%"
                Layout.preferredWidth: 46
                horizontalAlignment: Text.AlignHCenter
            }
            StudioButton {
                text: "+"
                hint: "Zoom in"
                onClicked: tools.setZoom(tools.level * 1.25)
            }
            Item {
                Layout.fillWidth: true
            }
            StudioButton {
                text: "Guides"
                checked: canvas.s.guides
                onClicked: canvas.s.guides = !canvas.s.guides
            }
            StudioButton {
                text: "Display…"
                visible: !canvas.s.isolated && canvas.width > 445
                onClicked: options.open()
            }
        }
    }
    Popup {
        id: options
        anchors.centerIn: parent
        contentItem: ColumnLayout {
            Label {
                text: "Preview display"
                font.bold: true
            }
            StudioCombo {
                model: ["Connected display", "1280 × 720", "1920 × 1080", "2560 × 1440", "3840 × 2160"]
                currentIndex: [0, 1280, 1920, 2560, 3840].indexOf(canvas.resolution)
                onActivated: i => canvas.resolution = [0, 1280, 1920, 2560, 3840][i]
            }
            StudioCombo {
                enabled: !!canvas.resolution
                currentIndex: (canvas.density - 1) * 4
                model: ["100%", "125%", "150%", "175%", "200%"]
                onActivated: i => canvas.density = 1 + i * .25
            }
        }
    }
}
