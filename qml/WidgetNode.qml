// SPDX-License-Identifier: MIT
pragma ComponentBehavior: Bound
import QtQuick
import "Presentation.js" as Presentation
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: root
    SystemPalette { id: systemPalette }
    property var node: ({})
    property real iconLight: 0
    property var itemData: ({})
    property string simulated: ""
    property string selectedPath: ""
    property string nodePath: ""
    property bool designing: false
    property Item placementParent: null
    signal moved(string path, int px, int py)
    signal picked(string path)
    readonly property bool floating: !!placementParent && ["free", "anchored"].includes(node.placement)
    readonly property real px: handle.moving ? handle.pending.x : node.positionX ?? 5000
    readonly property real py: handle.moving ? handle.pending.y : node.positionY ?? 5000
    // Positions use basis points. Anchors align the outer edges at 0 and
    // 10000, while free positioning tracks the centre and permits overhang.
    function coordinate(size, extent, location) {
        return node.placement === "anchored" ? (size - extent) * location / 10000 : size * location / 10000 - extent / 2;
    }
    readonly property real layerX: floating ? coordinate(placementParent.width, width, px) : 0
    readonly property real layerY: floating ? coordinate(placementParent.height, height, py) : 0
    LayerHandle {
        id: handle
        z: 101
        reference: root.placementParent || root
        enabled: root.designing && root.floating && root.node.placement === "free" && !root.node.locked
        snapping: root.node.snap !== false
        onPlaced: (px, py) => root.moved(root.nodePath, px, py)
        onClicked: root.picked(root.nodePath)
    }
    // Repeated application cards delegate input to the outer button.
    function pathAt(point) {
        if (content.isGroup && content.item) {
            for (const slot of (content.item as Item).children) {
                if (!slot.item || !slot.visible)
                    continue;
                const p = slot.item.mapFromItem(root, point);
                if (slot.item.contains(p))
                    return slot.item.pathAt(p);
            }
        }
        return nodePath;
    }
    readonly property bool needsAttention: !!itemData.attention || itemData.status === "NeedsAttention"
    readonly property string visualState: {
        if (simulated) return simulated;
        if (press.pressed) return "pressed";
        if (hover.hovered) return "hover";
        if (activeFocus) return "focused";
        if (needsAttention) return "attention";
        return itemData.active ? "active" : itemData.running ? "running" : "normal";
    }
    // Later states override only the fields they define. A hovered active
    // task keeps its running and active styling for all other properties.
    readonly property var style: Object.assign({},
        itemData.running ? node.states?.running : null,
        itemData.active ? node.states?.active : null,
        needsAttention ? node.states?.attention : null,
        node.states?.[visualState])
    readonly property int motion: node.reducedMotion ? 0 : node.duration ?? 140
    readonly property int curve: node.easing === "soft" ? Easing.InOutQuad : node.easing === "out" ? Easing.OutCubic : Easing.Linear
    transform: [
        Translate {
            x: root.style.offsetX || 0
            y: root.style.offsetY || 0
            Behavior on x {
                NumberAnimation {
                    duration: root.motion
                    easing.type: root.curve
                }
            }
            Behavior on y {
                NumberAnimation {
                    duration: root.motion
                    easing.type: root.curve
                }
            }
        },
        Scale {
            origin.x: root.width / 2
            origin.y: root.height / 2
            xScale: (root.style.scalePercent ?? 100) / 100
            yScale: xScale
            Behavior on xScale {
                NumberAnimation {
                    duration: root.motion
                    easing.type: root.curve
                }
            }
        }
    ]
    Rectangle {
        anchors.fill: parent
        anchors.margins: -1
        z: 10
        color: "transparent"
        border.width: 1
        border.color: "#9cde90"
        visible: root.preview && !!root.nodePath && root.selectedPath === root.nodePath
    }
    property var popupHost: null
    property var menuHost: null
    property var dataSource
    property int revision: 0
    property color accent: systemPalette.highlight

    width: implicitWidth
    height: implicitHeight
    property bool preview: false
    readonly property string kind: node.type || "text"
    readonly property var snapshot: {
        const tick = revision;
        return node.provider === "item" ? itemData : dataSource && node.provider ? dataSource.widgetInfo(node.provider) : ({});
    }
    visible: !node.hidden && (!node.hideUnavailable || !node.provider || snapshot[node.field || "text"] !== undefined)
    opacity: (style.opacityPercent ?? node.opacityPercent ?? 100) / 100
    Behavior on opacity {
        NumberAnimation {
            duration: root.motion
            easing.type: root.curve
        }
    }
    readonly property string rawValue: String(node.provider && (kind !== "button" || node.field) ? (snapshot[node.field || "text"] ?? node.fallback ?? (node.provider.startsWith("ext.") ? "Unavailable" : "—")) : (node.text || ""))
    readonly property string value: {
        const tick = revision;
        if (node.provider === "clock" && node.format)
            return Qt.formatDateTime(new Date(), node.format);
        return node.format ? node.format.split("{value}").join(rawValue) : rawValue;
    }
    clip: node.clipChildren ?? (node.widthMode === "fixed" || node.heightMode === "fixed")
    implicitWidth: node.widthMode === "fixed" && node.width ? node.width : Math.max(1, Number(node.width || 0), content.implicitWidth + padding * 2)
    implicitHeight: node.heightMode === "fixed" && node.height ? node.height : Math.max(1, Number(node.height || 0), content.implicitHeight + padding * 2)
    property int padding: Math.max(0, Math.min(32, Number(node.padding || 0)))
    Rectangle {
        anchors.fill: parent
        z: -102
        border.width: root.style.borderWidth ?? root.node.borderWidth ?? 0
        border.color: root.style.borderColor || root.node.borderColor || root.accent
        radius: Math.max(0, Math.min(32, Number(root.style.radius ?? root.node.radius ?? 0)))
        Behavior on radius {
            NumberAnimation {
                duration: root.motion
                easing.type: root.curve
            }
        }
        color: root.kind === "avatar" ? "transparent" : root.style.fill || (press.pressed && root.node.pressedFill ? root.node.pressedFill : hover.hovered && root.node.hoverFill ? root.node.hoverFill : root.node.fill === "accent" ? root.accent : root.node.fill || "transparent")
        Behavior on color {
            ColorAnimation {
                duration: root.motion
                easing.type: root.curve
            }
        }
    }
    Loader {
        anchors.fill: parent
        z: -101
        active: !!root.node.backgroundImage
        sourceComponent: BackgroundPicture {
            paused: !!root.node.reducedMotion
            picture: root.node.backgroundImage || ""
            alignment: root.node.backgroundAnchor ?? 4
            fit: root.node.backgroundFit || "cover"
            opacity: (root.node.backgroundOpacity ?? 100) / 100
        }
    }
    HoverHandler {
        id: hover
    }
    function dispatch() {
        if (preview || kind !== "button" || !dataSource)
            return;
        if (node.action === "sequence" && popupHost)
            popupHost.reviewSequence(root, node.sequence);
        if (node.action === "launch")
            dataSource.launchApplication(node.target || "");
        if (node.action === "provider")
            dataSource.invokeProvider(node.actionProvider || node.provider || "", node.target || "", node.argument || "");
    }
    activeFocusOnTab: !preview && kind === "button"
    Keys.onPressed: event => {
        if (!activeFocusOnTab || event.isAutoRepeat || ![Qt.Key_Return, Qt.Key_Enter, Qt.Key_Space].includes(event.key))
            return;
        if (!node.trigger || ["click", "keyboard"].includes(node.trigger)) {
            event.accepted = true;
            dispatch();
        }
    }
    TapHandler {
        id: press
        enabled: root.preview || root.kind === "button" || !!root.node.states?.pressed
        acceptedButtons: !root.preview && root.node.trigger === "secondary" ? Qt.RightButton : Qt.LeftButton
        gesturePolicy: TapHandler.ReleaseWithinBounds
        onTapped: {
            if (root.preview)
                root.picked(root.nodePath);
            else if (!["double", "keyboard"].includes(root.node.trigger))
                root.dispatch();
        }
        onDoubleTapped: if (root.node.trigger === "double")
            root.dispatch()
    }
    onPopupHostChanged: if (popupHost && hover.hovered && node.hint)
        popupHost.widgetHint(root, node.hint)
    Connections {
        target: hover
        function onHoveredChanged() {
            if (root.popupHost && root.node.hint)
                root.popupHost.widgetHint(root, hover.hovered ? root.node.hint : "");
        }
    }
    ToolTip.visible: !popupHost && hover.hovered && !!node.hint
    ToolTip.text: node.hint || ""
    Loader {
        id: content
        z: 0
        readonly property bool isGroup: ["row", "column", "grid"].includes(root.kind)
        width: isGroup || root.node.widthMode === "fill" ? Math.max(0, root.width - root.padding * 2) : implicitWidth
        height: isGroup ? Math.max(0, root.height - root.padding * 2) : implicitHeight
        x: root.node.alignment === "start" ? root.padding : root.node.alignment === "end" ? root.width - width - root.padding : (root.width - width) / 2
        anchors.verticalCenter: parent.verticalCenter
        sourceComponent: {
            if (isGroup) return group;
            switch (root.kind) {
            case "popup": return popupPart;
            case "icon": return iconPart;
            case "avatar": return avatarPart;
            case "image": return imagePart;
            case "progress": return progressPart;
            case "separator":
            case "spacer": return spacePart;
            default: return textPart;
            }
        }
    }
    // This sibling layer never participates in the grid's implicit size.
    Repeater {
        model: content.isGroup ? (root.node.children || []).map((n, i) => ({n, i})).filter(e => e.n.placement && e.n.placement !== "flow") : []
        delegate: Loader {
            required property var modelData
            z: modelData.n.zIndex ?? 1
            enabled: root.designing || modelData.n.hitTest !== false
            readonly property var layerNode: item
            x: layerNode?.layerX || 0
            y: layerNode?.layerY || 0
            source: "WidgetNode.qml"
            onLoaded: {
                root.bindChild(item, () => modelData.n, () => modelData.i);
                layerNode.placementParent = root;
            }
        }
    }
    function bindChild(child, definition, slot) {
        child.node = Qt.binding(definition);
        child.menuHost = Qt.binding(() => root.menuHost);
        child.popupHost = Qt.binding(() => root.popupHost);
        child.dataSource = Qt.binding(() => root.dataSource);
        child.revision = Qt.binding(() => root.revision);
        child.iconLight = Qt.binding(() => root.iconLight);
        child.itemData = Qt.binding(() => root.itemData);
        child.simulated = Qt.binding(() => root.simulated);
        child.nodePath = Qt.binding(() => (root.nodePath ? root.nodePath + "/" : "") + slot());
        child.selectedPath = Qt.binding(() => root.selectedPath);
        child.picked.connect(path => root.picked(path));
        child.moved.connect((path, px, py) => root.moved(path, px, py));
        child.designing = Qt.binding(() => root.designing);
        child.preview = Qt.binding(() => root.preview);
        child.accent = Qt.binding(() => root.accent);
    }
    Component {
        id: group
        GridLayout {
            columns: root.kind === "column" ? 1 : root.kind === "row" ? Math.max(1, (root.node.children || []).length) : Math.max(1, Math.min(12, Number(root.node.columns || 2)))
            readonly property bool cells: root.kind === "grid"
            rowSpacing: Number((cells ? root.node.rowSpacing : undefined) ?? root.node.spacing ?? 4)
            columnSpacing: Number((cells ? root.node.columnSpacing : undefined) ?? root.node.spacing ?? 4)
            Repeater {
                model: root.node.children || []
                delegate: Loader {
                    required property var modelData
                    required property int index
                    z: modelData.zIndex ?? 0
                    source: "WidgetNode.qml"
                    active: !modelData.placement || modelData.placement === "flow"
                    enabled: root.designing || modelData.hitTest !== false
                    onLoaded: root.bindChild(item, () => modelData, () => index)
                    readonly property int cellW: root.kind === "grid" ? root.node.cellWidth || 0 : 0
                    readonly property int cellH: root.kind === "grid" ? root.node.cellHeight || 0 : 0
                    readonly property var childNode: item
                    visible: active && !modelData.hidden && (!item || !modelData.hideUnavailable || !modelData.provider || childNode.snapshot[modelData.field || "text"] !== undefined)
                    clip: cellW > 0 || cellH > 0
                    Loader {
                        active: root.kind === "grid"
                        anchors.fill: parent
                        z: -1
                        sourceComponent: Rectangle {
                            color: root.node.cellFill || "transparent"
                            border.color: root.node.cellBorderColor || "#627184"
                            border.width: root.node.cellBorderWidth || 0
                            radius: root.node.cellRadius || 0
                        }
                    }
                    Layout.alignment: Qt.AlignVCenter | (modelData.alignment === "start" ? Qt.AlignLeft : modelData.alignment === "end" ? Qt.AlignRight : Qt.AlignHCenter)
                    Layout.margins: modelData.margin || 0
                    Layout.fillWidth: !cellW && modelData.widthMode === "fill"
                    Layout.fillHeight: !cellH && modelData.heightMode === "fill"
                    Layout.horizontalStretchFactor: Layout.fillWidth ? modelData.weight || 1 : -1
                    Layout.verticalStretchFactor: Layout.fillHeight ? modelData.weight || 1 : -1
                    Layout.minimumWidth: cellW || (modelData.widthMode === "fill" ? 0 : implicitWidth)
                    Layout.preferredWidth: cellW || (item ? (item as Item).implicitWidth : 0)
                    Layout.preferredHeight: cellH || (item ? (item as Item).implicitHeight : 0)
                }
            }
        }
    }
    Component {
        id: textPart
        Label {
            text: root.value
            elide: root.node.widthMode === "fill" ? Text.ElideRight : Text.ElideNone
            horizontalAlignment: root.node.alignment === "center" ? Text.AlignHCenter : root.node.alignment === "end" ? Text.AlignRight : Text.AlignLeft
            readonly property color ink: root.style.color || root.node.color || "#f3f5f7"
            color: root.iconLight ? Qt.tint(ink, Qt.alpha("white", root.iconLight)) : ink
            Behavior on color {
                ColorAnimation {
                    duration: root.motion
                    easing.type: root.curve
                }
            }
            font.family: root.node.fontFamily || Application.font.family
            font.bold: !!root.node.bold
            font.pixelSize: Math.max(8, Math.min(96, Number(root.node.fontSize || 14)))
            textFormat: Text.PlainText
        }
    }
    Component {
        id: iconPart
        ToolButton {
            enabled: false
            background: null
            padding: 0
            id: artwork
            IconLight {
                artworkButton: artwork
                amount: root.iconLight
                duration: root.motion
            }
            icon.color: root.itemData.symbolic ? "#eeeeee" : "transparent"
            implicitWidth: Number(root.node.size || 22)
            implicitHeight: implicitWidth
            display: AbstractButton.IconOnly
            icon.source: !root.node.icon && root.node.provider === "item" ? root.itemData.iconSource || "" : ""
            readonly property bool appGrid: root.node.icon === "akpt-apps"
            Grid {
                id: launcherGrid
                visible: artwork.appGrid
                columns: 3
                spacing: Math.max(1, Math.round(parent.width / 9))
                anchors.centerIn: parent
                Repeater {
                    model: artwork.appGrid ? 9 : 0
                    Rectangle {
                        required property int index
                        width: Math.max(1, Math.floor((artwork.width - launcherGrid.spacing * 2) / 3))
                        height: width
                        radius: width * .3
                        color: index === 2 ? "#89dfbc" : root.node.color || "#ecf2ff"
                        rotation: index === 2 ? 16 : 0
                    }
                }
            }
            icon.name: appGrid ? "" : root.node.icon || (root.node.provider === "item" && root.itemData.iconSource ? "" : root.snapshot.iconName || "applications-system")
            icon.width: Number(root.node.size || 22)
            icon.height: Number(root.node.size || 22)
        }
    }
    Component {
        id: avatarPart
        Rectangle {
            implicitWidth: root.node.size || 36
            implicitHeight: implicitWidth
            radius: width / 2
            color: root.style.fill || (root.node.fill === "accent" ? root.accent : root.node.fill || "#384a62")
            Image {
                id: accountPhoto
                anchors.fill: parent
                readonly property string url: root.node.accountPicture ? root.dataSource?.widgetInfo("account").avatar || "" : ""
                source: url ? Presentation.avatarSource(url) : ""
                asynchronous: true
            }
            Label {
                visible: accountPhoto.status !== Image.Ready
                anchors.centerIn: parent
                text: root.dataSource?.widgetInfo("account").initials || "?"
                font.pixelSize: Math.round(parent.width * .39)
                color: root.node.color || "white"
                textFormat: Text.PlainText
            }
        }
    }
    Component {
        id: imagePart
        AnimatedImage {
            sourceSize: Qt.size(width, height)
            source: /^file:\/\//.test(root.node.source || "") ? root.node.source : ""
            width: Number(root.node.size || 24)
            height: width
            fillMode: Image.PreserveAspectFit
            playing: root.node.animate === true
        }
    }
    Component {
        id: progressPart
        ProgressBar {
            from: 0
            to: 100
            value: Math.max(0, Math.min(100, Number(root.snapshot[root.node.field || "percent"] || 0)))
            implicitWidth: Number(root.node.width || 90)
        }
    }
    Component {
        id: spacePart
        Rectangle {
            implicitWidth: Number(root.node.width || (root.kind === "separator" ? 1 : 12))
            implicitHeight: Number(root.node.height || 20)
            color: root.kind === "separator" ? root.style.color || root.node.color || "#808080" : "transparent"
        }
    }
    Component {
        id: popupPart
        Button {
            id: popupButton
            text: root.node.text || "Open"
            objectName: "widgetPopoverButton"
            palette.button: "#343e4a"
            palette.buttonText: "#f3f6f9"
            background: Rectangle { radius: 6; color: popupButton.hovered ? "#435162" : "#343e4a" }
            onClicked: {
                if (root.menuHost)
                    root.menuHost.open(root.node);
                else if (!root.preview && root.popupHost)
                    root.popupHost.showWidgetPopup(root, root.node);
            }
        }
    }
}
