// SPDX-License-Identifier: MIT
import QtQuick
import QtQuick.Controls
import "Presentation.js" as Presentation

Grid {
    id: strip
    required property var options
    required property var entries
    required property var templateNode
    required property int thickness
    property int highlightSpan: thickness
    required property bool vertical
    required property real available
    required property var provider
    required property int revision
    required property color accent
    property bool editing: false
    property string networkIcon: "network-wireless"
    property var collapsed: []
    property var excluded: []
    property var status: ({})
    property int noticeCount: 0
    property var passive: []
    property var itemOrder: []
    property var promoted: []
    property var transfer: null
    function notificationAnchor() {
        const index = statusRepeater.items.findIndex(item => item.key === "notifications")
        return index >= 0 ? statusRepeater.itemAt(index) : null
    }
    function identity(entry) {
        return entry.identity || entry.key;
    }
    function iconFor(entry) {
        if (entry.key === "bluetooth")
            return status.bluetooth ? "network-bluetooth-activated-symbolic" : "network-bluetooth-inactive-symbolic";
        return entry.key === "sound" ? soundIcon : entry.key === "network" ? connectionIcon : entry.iconName || "application-x-executable";
    }
    readonly property string soundIcon: status.muted || status.volume === 0 ? "audio-volume-muted" : status.volume > 65 ? "audio-volume-high" : status.volume > 30 ? "audio-volume-medium" : status.volume > 0 ? "audio-volume-low" : "audio-card"
    readonly property string connectionIcon: status.pending ? "network-wireless-acquiring" : status.strength >= 0 ? "network-wireless-connected-" + String(Math.round(status.strength / 25) * 25).padStart(2, "0") : networkIcon
    signal hint(Item owner, string text)
    readonly property int iconSize: Presentation.traySize(options, thickness)
    readonly property int slotSize: iconSize + Presentation.traySpacing(options)
    property bool folded: false
    readonly property bool canFold: !!options.collapser && available >= 2 * slotSize
    readonly property int leadingSlots: canFold ? 2 : 1
    readonly property int capacity: Math.max(0, Math.floor(available / slotSize) - leadingSlots)
    onCanFoldChanged: if (!canFold) folded = false
    readonly property var allControls: Presentation.systemItems(options, {}).filter(item =>
        (item.key !== "bluetooth" || editing || status.bluetoothAvailable || options.bluetooth === true) &&
        (item.key !== "clipboard" || editing || status.clipboardAvailable))
    readonly property var registered: entries.concat(passive)
    function visibilityKey(entry) {
        return entry.system ? "control:" + entry.key : entry.visibilityId || identity(entry);
    }
    readonly property var choices: registered.concat(allControls)
    readonly property var candidates: choices.filter(entry => !excluded.includes(visibilityKey(entry)))
    // Explicit placements win over the automatic limit, including passive apps.
    // If space runs out, keep the most recent choices on the strip.
    readonly property var shown: {
        const chosen = [];
        for (const id of promoted) {
            const entry = candidates.find(item => identity(item) === id);
            if (entry && !collapsed.includes(id) && chosen.length < capacity)
                chosen.push(entry);
        }
        const free = capacity - chosen.length;
        const automatic = item => !(item.key === "bluetooth" && options.bluetooth === undefined &&
            options.network !== false && !collapsed.includes("network")) && !collapsed.includes(identity(item)) && !chosen.some(v => v.key === item.key);
        const apps = entries.filter(entry => !excluded.includes(entry.visibilityId || identity(entry)) && automatic(entry));
        const limit = Math.max(0, (options.limit ?? 8) - chosen.filter(item => !item.system).length);
        const reserve = apps.length && limit && free ? 1 : 0;
        const controls = allControls.filter(item => !excluded.includes(visibilityKey(item)) && automatic(item)).slice(0, free - reserve);
        const visible = chosen.concat(apps.slice(0, Math.min(limit, free - controls.length)), controls);
        const result = candidates.filter(item => visible.some(v => v.key === item.key));
        const rank = entry => {
            const index = itemOrder.indexOf(identity(entry));
            return index < 0 ? itemOrder.length : index;
        };
        return result.sort((a, b) => rank(a) - rank(b));
    }
    // Folding changes which buttons are drawn, not how much room adjacent
    // task rows can borrow. Keep tracking real tray changes while folded.
    readonly property int expandedLength: (leadingSlots + shown.length) * slotSize
    readonly property var hidden: folded ? candidates : candidates.filter(entry => !shown.some(v => v.key === entry.key))
    readonly property var battery: {
        const tick = revision;
        return provider.widgetInfo("battery");
    }
    signal action(var entry, string gesture, point globalPoint, point localPoint, int delta)
    signal reorderRequested(var ids)
    signal expand
    columns: vertical ? 1 : statusRepeater.count + leadingSlots
    layoutDirection: Qt.LeftToRight
    component Slot: ToolButton {
        width: strip.vertical ? strip.thickness : strip.slotSize
        height: strip.vertical ? strip.slotSize : strip.thickness
        padding: 0
        hoverEnabled: true
        id: slot
        HoverHandler {
            enabled: !strip.editing
            onHoveredChanged: strip.hint(slot, hovered ? slot.Accessible.name : "")
        }
        background: TrayHighlight {
            tray: strip
            color: Presentation.statusHoverColor(strip.options, slot.hovered, slot.down, slot.visualFocus)
        }
        icon.width: strip.iconSize
        icon.height: strip.iconSize
    }
    Slot {
        id: collapser
        objectName: "trayCollapser"
        visible: strip.canFold
        Accessible.name: strip.folded ? "Expand system tray" : "Collapse system tray"
        contentItem: Text {
            text: strip.folded ? "|«" : "»|"
            color: "#e1e6ed"
            font.pixelSize: Math.min(16, strip.slotSize - 2)
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            rotation: strip.vertical ? 90 : 0
        }
        onClicked: strip.folded = !strip.folded
    }
    Slot {
        id: overflowButton
        objectName: "trayOverflow"
        IconLight {
            artworkButton: overflowButton
            amount: Presentation.statusBrightness(strip.options, overflowButton.hovered)
        }
        Accessible.name: "More status items"
        icon.name: strip.vertical ? "arrow-right" : "arrow-up"
        icon.color: "#f5f6f8"
        onClicked: if (!strip.editing)
            strip.expand()
    }
    Repeater {
        id: statusRepeater
        readonly property var items: strip.folded ? [] : strip.shown
        model: items.length
        delegate: TrayIcon {
            id: button
            required property int index
            strip: statusRepeater.parent
            modelData: statusRepeater.items[index] ?? ({})
            objectName: "status:" + modelData.key
            Accessible.description: "Use Control and arrow keys to reorder"
            Keys.onPressed: event => {
                if (strip.editing || !(event.modifiers & Qt.ControlModifier)) return;
                const delta = [Qt.Key_Left, Qt.Key_Up].includes(event.key) ? -1 :
                              [Qt.Key_Right, Qt.Key_Down].includes(event.key) ? 1 : 0;
                const ids = strip.shown.map(e => strip.identity(e));
                const next = index + delta;
                if (!delta || next < 0 || next >= ids.length) return;
                event.accepted = true;
                ids.splice(next, 0, ids.splice(index, 1)[0]);
                strip.reorderRequested(ids);
                statusRepeater.itemAt(next)?.forceActiveFocus();
            }
            width: strip.vertical ? strip.thickness : strip.slotSize
            height: strip.vertical ? strip.slotSize : strip.thickness
            HoverHandler {
                enabled: !button.strip.editing
                onHoveredChanged: button.strip.hint(button, hovered ? button.Accessible.name : "")
            }
            background: TrayHighlight {
                tray: button.strip
                color: Presentation.statusHoverColor(button.strip.options, button.hovered, button.down, button.visualFocus)
            }
            function send(gesture, delta = 0) {
                if (!strip.editing)
                    strip.action(modelData, gesture, mapToGlobal(0, 0), mapToItem(strip, 0, 0), delta);
            }
            onClicked: send("activate")
            onPrimaryAction: gesture => send(gesture)
            MouseArea {
                anchors.fill: parent
                acceptedButtons: Qt.LeftButton | Qt.RightButton | Qt.MiddleButton
                TrayDrag {
                    enabled: !strip.editing && !!strip.transfer
                    host: strip.transfer
                    stripItem: strip
                    entry: button.modelData
                    fromPanel: true
                }
                onDoubleClicked: mouse => button.doubleClick(mouse)
                onClicked: mouse => {
                    if (mouse.button === Qt.LeftButton)
                        button.primaryClick();
                    else if (mouse.button === Qt.MiddleButton)
                        button.send("secondary");
                    else
                        button.send(button.system || (mouse.modifiers & Qt.ShiftModifier) ? "collapse" : "context");
                }
                onWheel: wheel => button.send("scroll", wheel.angleDelta.y)
            }
        }
    }
}
