// SPDX-License-Identifier: MIT
import QtQuick
import QtTest
import "../qml"
import "../qml/Presentation.js" as Presentation

Rectangle {
    width: 160
    height: 90
    color: "#283544"
    TaskFace {
        id: face
        x: 20
        y: 20
        modelData: ({title: "Test", newInstance: true, iconSource: "data:image/svg+xml," + encodeURIComponent('<svg xmlns="http://www.w3.org/2000/svg" width="32" height="32"><circle cx="16" cy="16" r="11" fill="#205080"/></svg>')})
        options: ({hoverEffect: "brighten", hoverOpacity: 32})
        index: 0
        vertical: false
        cursor: -1
        crossSpace: 40
        extent: 40
        accent: "green"
        templateNode: ({})
        provider: null
        revision: 0
    }
    StatusStrip {
        id: tray
        x: 69
        y: 20
        options: face.options
        entries: [{key: "sample", iconSource: face.modelData.iconSource}]
        templateNode: ({})
        provider: ({widgetInfo: () => ({})})
        thickness: 40
        available: 60
        vertical: false
        revision: 0
        accent: "green"
    }
    TaskPager {
        id: pager
        x: 115
        options: ({iconSpacing: 4})
        vertical: true
        thickness: 44
        available: 110
        tasks: []
    }
    TrayOverflow {
        id: overflow
        property string received: ""
        panel: QtObject {
            readonly property var panelModel: ({edge:"bottom", style:{}})
            readonly property var overflowMenu: overflow
            readonly property var openFlyout: null
            readonly property var contentItem: tray.parent
            readonly property color accent: "green"
            readonly property var trayColors: Presentation.popupColors({}, {}, accent)
            function colorsFor(options) { return trayColors }
            function displayFlyout(surface, point, w, h) {
                surface.width = w
                surface.height = h
                surface.show()
            }
            function statusAction(entry, gesture) { overflow.received = entry.key + "/" + gesture }
        }
    }
    SignalSpy { id: trayActions; target: tray; signalName: "action" }
    TestCase {
        name: "IconLight"
        when: windowShown
        function test_taskNavigation() {
            pager.tasks = Array.from({length: 5}, (_, i) => ({appId: String(i)}))
            compare(pager.pageCount, 3)
            const next = findChild(pager, "nextTaskRow")
            const previous = findChild(pager, "previousTaskRow")
            verify(!previous.enabled && next.enabled)
            mouseClick(next)
            mouseClick(next)
            compare(pager.entries[0].appId, "4")
            verify(!next.enabled && previous.enabled)
            pager.tasks = pager.tasks.slice(0, 4)
            compare(pager.page, 1)
            compare(pager.entries[0].appId, "2")
            pager.available = 216
            verify(!pager.visible)
            compare(pager.page, 0)
            compare(pager.entries.length, 4)
            pager.tasks = []
            pager.available = 110
        }
        function test_taskRows() {
            const pins = Array.from({length: 25}, (_, i) => ({appId: String(i)}))
            const exact = Presentation.taskRows(pins, {iconSpacing: 14}, 48, false, 1336)
            compare(exact.starts, [0, 25])
            compare(exact.control, 0)
            const full = Presentation.taskRows(pins, {iconSpacing: 14}, 48, false, 1335)
            compare(full.starts, [0, 24, 25])
            compare(full.control, 24)
            const mixed = Presentation.taskRows(pins.slice(0, 5),
                {iconSizes: {"0": 16, "1": 24}, iconSpacing: 4}, 48, false, 125)
            compare(mixed.starts, [0, 2, 4, 5])
            const named = Presentation.taskRows(pins.slice(0, 5),
                {displayMode: "names only", iconSpacing: 4}, 48, false, 156)
            compare(named.starts, [0, 2, 4, 5])
            const vertical = Presentation.taskRows(pins.slice(0, 4),
                {displayMode: "icons and names", iconSpacing: 4}, 48, true, 144)
            compare(vertical.starts, [0, 2, 4])
        }
        function test_trayClearance() {
            const center = {id: "center", alignment: "center", start: 2000, end: 7400}
            const sides = [
                {modelData: {id: "left", end: 2000}, placedStart: 0, usedExtent: 48},
                {modelData: {id: "right", start: 7400}, placedStart: 2019, usedExtent: 477}
            ]
            const regions = {count: 2, revision: 2, itemAt: i => sides[i]}
            const tasks = {type: "launchers", regionId: "center", options: {}}
            const bounds = Presentation.regionBounds(center, 2496, 0, 5, [tasks], regions, 48)
            const origin = bounds.start + 5
            const outset = Presentation.taskHighlightOutset(Presentation.taskSpacing(tasks.options, 48))
            const available = bounds.end - bounds.start
            function row(count) {
                const pins = Array.from({length: count}, () => ({}))
                const layout = Presentation.taskRows(pins, tasks.options, 48, false, available - 2 * outset)
                compare(layout.control, 0)
                const span = layout.natural + 2 * outset
                const start = origin + Presentation.regionOffset(center, available, span, origin, 2560) + outset
                verify(start - outset >= origin)
                verify(start + layout.natural + outset <= origin + available)
                return {first: start + 20, last: start + layout.natural - 20}
            }
            compare(row(28), {first: 548, last: 1952})
            compare(row(29), {first: 496, last: 1952})
            compare(row(30), {first: 444, last: 1952})
            compare(row(3), {first: 1228, last: 1332})
            tasks.options = {iconSpacing: 16, iconSize: 24}
            const custom = Presentation.regionBounds(center, 2496, 0, 5, [tasks], regions, 48)
            compare(sides[1].placedStart - custom.end + Presentation.taskHighlightOutset(16), 48)
        }
        function test_centerStrip() {
            const region = {id: "center", alignment: "center"}
            const origin = 5 + 2496 * .2
            const available = 2496 * .54
            const offset = Presentation.regionOffset(region, available, 472, origin, 2560)
            fuzzyCompare(origin + offset + 236, 1280, .01)
            compare(Presentation.regionOffset(region, 500, 450, 100, 1080), 50)
            compare(Presentation.regionOffset(region, 500, 600, 100, 1080), 0)
            compare(Presentation.regionOffset(region, 500, 200, 500, 1080), 0)
            compare(Presentation.regionOffset({id: "left", alignment: "center"}, 400, 80, 0, 1080), 160)
            compare(Presentation.regionOffset({id: "center", alignment: "end"}, 400, 80, 0, 1080), 320)
        }

        function test_menuPalette() {
            const panel = {background:"#ed1a1d24", secondary:"#303635"}
            for (const starter of Presentation.menuStarters) {
                verify(!starter.layout.background)
                const old = Object.assign({}, starter.layout, {background:starter.legacyBackground})
                const options = Presentation.menuOptions(old)
                const palette = Presentation.popupColors(panel, options, Qt.color("green"))
                compare(palette.background.toString(), panel.background)
                compare(palette.secondary.toString(), panel.secondary)
                compare(old.background, starter.legacyBackground)
                old.background = "#341a35"
                compare(Presentation.menuOptions(old).background, old.background)
            }
        }
        function test_avatarEncoding() {
            compare(Presentation.avatarSource("file:///tmp/A B/é.png"),
                    "image://akpt-avatar/ZmlsZSUzQSUyRiUyRiUyRnRtcCUyRkElMjBCJTJGJUMzJUE5LnBuZw==")
        }
        function test_active_data() { return test_hover_data() }
        function test_active(data) {
            face.templateNode = data.node
            mouseMove(face, 20, 60)
            wait(180)
            const normal = grabImage(face)
            const original = face.modelData
            face.modelData = Object.assign({}, original, {active:true, running:true})
            wait(180)
            const active = grabImage(face)
            compare(normal.blue(20, 20), 128)
            verify(active.red(20, 20) > normal.red(20, 20))
            verify(active.red(8, 8) > normal.red(8, 8))
            const saved = face.options
            face.options = {highlightActive:false}
            wait(180)
            compare(grabImage(face).pixel(8, 8), normal.pixel(8, 8))
            face.options = saved
            face.modelData = original
        }
        function test_activeUnderline() {
            const original = face.modelData
            const saved = face.options
            const line = findChild(face, "taskUnderline")
            verify(!line.visible)
            face.modelData = Object.assign({}, original, {running:true, active:true})
            verify(line.visible)
            compare(line.color.toString(), "#3daee9")
            face.options = {highlightActive:false, activeUnderlineColor:"#ffcc33"}
            compare(line.color.toString(), "#ffcc33")
            face.modelData = Object.assign({}, original, {running:true, active:false})
            compare(line.color.toString(), "#97ffffff")
            face.modelData = original
            face.options = saved
        }
        function test_notifications() {
            const tasks = [{taskKey:"app:one", desktopId:"org.example.One.desktop", name:"Example"},
                           {taskKey:"app:two", appId:"org.example.Two", name:"Sample"}]
            const counts = Presentation.notificationCounts(tasks, [
                {desktopId:"org.example.one", app:"Sample"},
                {app:"example"}, {app:"ORG.EXAMPLE.TWO"}, {app:"unrelated"}])
            compare(counts["app:one"], 2)
            compare(counts["app:two"], 1)
            compare(Presentation.notificationCounts(tasks, [{app:"Example", desktopId:"unknown"}])["app:one"], 1)
            const history = [{app:"Example"}]
            compare(Presentation.notificationCounts(tasks, history, {"org.example.one.desktop":4})["app:one"], 4)
            compare(Presentation.notificationCounts(tasks, history, {"org.example.one.desktop":0})["app:one"], 0)
            tasks[1].name = "Example"
            compare(Object.keys(Presentation.notificationCounts(tasks, [{app:"Example"}])).length, 0)
            const saved = face.options
            const badge = findChild(face, "taskNotificationBadge")
            face.notificationCount = 2
            verify(badge.visible)
            face.options = {showNotificationBadge:false}
            verify(!badge.visible)
            face.notificationCount = 0
            face.options = saved
            verify(!badge.visible)
        }
        function test_speaker() {
            const original = face.modelData
            const saved = face.options
            face.options = {showWindowCount:true}
            face.audioTasks = {"pid:99":2, "app:org.example":1}
            face.modelData = Object.assign({}, original, {running:true, desktopId:"Org.Example.desktop",
                windows:[{pid:12}, {pid:99}]})
            compare(face.audioState, 2)
            const speaker = findChild(face, "taskSpeaker")
            verify(speaker)
            const count = findChild(face, "windowCountBadge")
            verify(count.visible && count.x + count.width <= speaker.parent.x)
            wait(80)
            const playing = grabImage(face)
            face.audioTasks = {"app:org.example":1}
            compare(face.audioState, 1)
            wait(80)
            verify(!playing.equals(grabImage(face)))
            face.options = {showAudioBadge:false}
            tryVerify(() => !findChild(face, "taskSpeaker"))
            face.options = saved
            face.modelData = original
            face.audioTasks = ({})
        }
        function test_launchRing() {
            const original = face.modelData
            const width = face.width
            face.templateNode = ({})
            face.modelData = Object.assign({}, original, {launching:true})
            const ring = findChild(face, "launchRing")
            verify(ring)
            tryVerify(() => ring.sweep > .2)
            compare(face.width, width)
            face.modelData = original
            tryVerify(() => !findChild(face, "launchRing"))
            face.templateNode = ({reducedMotion:true})
            face.modelData = Object.assign({}, original, {launching:true})
            wait(120)
            compare(findChild(face, "launchRing").rotation, 0)
            face.modelData = original
            face.templateNode = ({})
        }
        function test_taskEffects() {
            const original = face.modelData
            const saved = face.options
            face.templateNode = ({reducedMotion: true})
            face.options = ({})
            const tab = findChild(face, "taskHoverTab")
            mouseMove(face, 20, 20)
            tryCompare(face, "pointerOver", true)
            compare(face.effect, "glow")
            verify(!tab.visible)
            face.modelData = Object.assign({}, original, {window:true, minimized:true})
            compare(face.effect, "tab")
            verify(tab.visible)
            for (const edge of ["bottom", "top", "left", "right"]) {
                face.edge = edge
                face.vertical = edge === "left" || edge === "right"
                compare(tab.topLeftRadius, edge === "top" || edge === "left" ? 8 : 0)
                compare(tab.bottomRightRadius, edge === "bottom" || edge === "right" ? 8 : 0)
                face.highlightSpan = Presentation.highlightSpan(44)
                compare(tab.x, 0)
                compare(tab.y, 0)
                const normal = findChild(face, "taskHighlight")
                face.highlightSpan = Presentation.highlightSpan(50)
                face.itemSpacing = Presentation.taskSpacing({}, 50)
                compare(normal.width, face.vertical ? 46 : 50)
                compare(normal.height, face.vertical ? 50 : 46)
                compare(normal.x + normal.width / 2, face.width / 2)
                compare(normal.y + normal.height / 2, face.height / 2)
                compare(tab.height, normal.height)
                compare(tab.width, normal.width)
                face.itemSpacing = 6
                compare(face.vertical ? normal.height : normal.width, 44)
                face.itemSpacing = 0
                compare(face.vertical ? normal.height : normal.width, 40)
                compare(face.width, 40)
                compare(face.height, 40)
            }
            face.highlightSpan = face.crossSpace
            face.edge = "bottom"
            face.vertical = false
            face.options = ({hoverEffect:"brighten"})
            compare(face.effect, "brighten")
            face.options = ({openHover:"none", closedHover:"tab"})
            verify(!tab.visible)
            face.modelData = original
            verify(tab.visible)
            mouseMove(face, 20, 60)
            tryCompare(tab, "visible", false)
            face.options = saved
            face.templateNode = ({})
        }
        function test_visibility() {
            tray.excluded = ["sample"]
            verify(!tray.shown.some(item => item.key === "sample"))
            verify(!tray.hidden.some(item => item.key === "sample"))
            tray.folded = true
            verify(!tray.hidden.some(item => item.key === "sample"))
            tray.folded = false
            tray.excluded = []
            tray.status = {bluetoothAvailable:true, bluetooth:false}
            const bluetooth = tray.candidates.find(item => item.key === "bluetooth")
            verify(bluetooth)
            const off = tray.iconFor(bluetooth)
            tray.status = {bluetoothAvailable:true, bluetooth:true}
            verify(off !== tray.iconFor(bluetooth))
            tray.status = ({})
        }
        function test_trayOverflowClicks() {
            tray.folded = true
            overflow.display(tray)
            tryVerify(() => !!findChild(overflow.contentItem, "trayGrid").itemAtIndex(0))
            const tile = findChild(overflow.contentItem, "trayGrid").itemAtIndex(0)
            compare(tile.objectName, "overflow:sample")
            waitForRendering(tile)
            verify(tile.visible)
            mouseDoubleClickSequence(tile)
            tryCompare(overflow, "received", "sample/showWindow", 800)
            tryCompare(overflow, "visible", false)
            tray.folded = false
        }
        function test_trayClicks() {
            const button = findChild(tray, "status:sample")
            verify(button)
            tray.transfer = overflow
            trayActions.clear()
            mouseDoubleClickSequence(button)
            tryCompare(trayActions, "count", 1)
            compare(trayActions.signalArguments[0][1], "showWindow")
            wait(Qt.styleHints.mouseDoubleClickInterval + 60)
            compare(trayActions.count, 1)
            mouseClick(button)
            tryCompare(trayActions, "count", 2)
            compare(trayActions.signalArguments[1][1], "activate")
            mouseClick(button, 5, 5, Qt.RightButton)
            compare(trayActions.signalArguments[2][1], "context")
            tray.transfer = null
        }
        function test_tray() {
            const button = findChild(tray, "status:sample")
            verify(button)
            mouseMove(face, 20, 60)
            wait(160)
            const center = button.mapToItem(tray.parent, Math.floor(button.width / 2), 20)
            const before = grabImage(tray.parent)
            mouseMove(button, button.width / 2, 20)
            tryCompare(button, "hovered", true)
            wait(160)
            const after = grabImage(tray.parent)
            verify(after.red(center.x, center.y) > before.red(center.x, center.y) + 20)
            compare(after.pixel(center.x, center.y - 12), before.pixel(center.x, center.y - 12))
        }
        function test_sizing() {
            const legacy = {type: "icon", provider: "item", size: 24, fill: "transparent"}
            const slot = Presentation.taskExtent({}, {}, 50)
            compare(Presentation.taskArtwork(legacy, {}, slot).size, 32)
            compare(legacy.size, 24)
            const manual = {iconSize: 20, iconSizes: {"sample.desktop": 28}}
            const perApp = Presentation.taskExtent(manual, {desktopId: "sample.desktop"}, 50)
            compare(Presentation.taskArtwork(legacy, manual, perApp).size, 28)
            const row = {type: "row", children: [legacy]}
            compare(Presentation.taskArtwork(row, {}, slot).children[0].size, 24)
        }
        function test_hover_data() {
            return [{tag: "normal", node: {}},
                    {tag: "template", node: {type: "icon", provider: "item", size: 32}},
                    {tag: "styled", node: {type: "icon", provider: "item", size: 24, fill: "transparent"}}]
        }
        function test_hover(data) {
            face.templateNode = data.node
            mouseMove(face, 20, 60)
            wait(180)
            const before = grabImage(face)
            // The test artwork has an 11 px radius at 32 px and only 8 px at 24 px.
            compare(before.pixel(29, 20), before.pixel(20, 20))
            mouseMove(face, 20, 20)
            tryCompare(face, "pointerOver", true)
            wait(180)
            const after = grabImage(face)
            verify(after.red(20, 20) > before.red(20, 20) + 20)
            verify(after.blue(20, 20) > before.blue(20, 20))
            compare(after.pixel(8, 8), before.pixel(8, 8))
            mouseMove(face, 20, 60)
            wait(180)
            compare(grabImage(face).pixel(20, 20), before.pixel(20, 20))
        }
    }
}
