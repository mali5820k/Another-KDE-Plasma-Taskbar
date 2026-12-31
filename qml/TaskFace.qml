// SPDX-License-Identifier: MIT
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import "Presentation.js" as Presentation

Item {
    id: taskDelegate
    objectName: "taskButton"
    required property var modelData
    property var options: ({})
    required property int index
    required property bool vertical
    property var offsets: []
    property real itemSpacing: 0
    readonly property bool temporaryLaunch: !!modelData.launching && !modelData.pinned
    readonly property real shift: offsets[index] ?? 0
    property bool dragging: false
    property real displacement: shift
    transform: displacement === 0 ? [] : [slide]
    property Translate slide: Translate {
        x: taskDelegate.vertical ? 0 : taskDelegate.displacement
        y: taskDelegate.vertical ? taskDelegate.displacement : 0
    }
    component TransitionTime: NumberAnimation {
        duration: taskDelegate.templateNode?.duration ?? 120
        easing.type: taskDelegate.templateNode?.easing === "linear" ? Easing.Linear : taskDelegate.templateNode?.easing === "soft" ? Easing.InOutQuad : Easing.OutCubic
    }
    Behavior on displacement {
        enabled: !taskDelegate.dragging && !taskDelegate.templateNode?.reducedMotion
        TransitionTime {}
    }
    required property real cursor
    required property real crossSpace
    property real highlightSpan: crossSpace
    readonly property real distance: cursor < 0 ? Infinity : Math.abs(cursor - (vertical ? y : x) - extent / 2) / Math.max(1, extent + itemSpacing)
    readonly property real strength: Math.max(0, 1 - distance / ((options.influence ?? 2) + .5))
    readonly property real zoom: {
        if (named || templateNode?.reducedMotion || !options.magnification || !strength)
            return 1;
        // Preserve separation even when a crowded region limits displacement.
        const limit = Math.max(1, Math.min(crossSpace, extent + itemSpacing - 1) / Math.max(1, extent - 8));
        return Math.min(limit, 1 + (options.magnification / 100 - 1) * strength * strength);
    }
    property string edge: vertical ? "left" : "bottom"
    property bool previewHover: false
    // The isolated editor supplies its own editable artwork above this layer.
    property bool decorationOnly: false
    readonly property bool pointerOver: previewHover || taskHover.hovered
    property bool flat: true
    required property int extent
    required property color accent
    required property var templateNode
    required property var provider
    required property int revision
    readonly property bool customized: !!templateNode?.type
    readonly property int count: modelData.windows?.length ?? modelData.count ?? 0
    readonly property bool running: modelData.window ?? modelData.running ?? false
    readonly property bool focusedTask: !!modelData.active && options.highlightActive !== false
    property int notificationCount: 0
    readonly property bool hasNotifications: notificationCount > 0 && options.showNotificationBadge !== false && !decorationOnly
    property var audioTasks: ({})
    readonly property int audioState: {
        if (!running || options.showAudioBadge === false)
            return 0;
        function byId(id) {
            return id ? audioTasks["app:" + id.toLowerCase().replace(/\.desktop$/, "")] || 0 : 0;
        }
        let state = Math.max(modelData.audioState || 0, byId(modelData.appId), byId(modelData.desktopId));
        for (const member of modelData.windows || [])
            state = Math.max(state, audioTasks["pid:" + member.pid] || 0);
        return state;
    }
    signal activate
    signal context
    signal newInstance
    property real labelBudget: 150
    readonly property string mode: options.displayMode || "icons"
    readonly property bool named: mode !== "icons"
    readonly property bool namesOnly: mode === "names only"
    readonly property string appName: modelData.name || modelData.title || modelData.appId || ""
    readonly property int span: vertical ? height : width
    readonly property string effect: Presentation.taskHover(options, running)
    readonly property real intensity: Presentation.taskHoverIntensity(options) / 100
    readonly property bool brighten: effect === "brighten" && !namesOnly
    readonly property real lightAmount: Math.max(focusedTask ? 0.12 : 0,
                                                 brighten && pointerOver ? intensity : 0)
    readonly property bool glow: effect === "glow"
    width: vertical ? extent : Presentation.taskSpan(options, false, extent, labelBudget)
    height: vertical ? Presentation.taskSpan(options, true, extent, labelBudget) : extent
    component TaskHighlight: Rectangle {
        // Paint into the gap without changing icon pitch, hit targets or paging.
        // Leave two pixels between adjacent highlights, even with custom spacing.
        readonly property int outset: Presentation.taskHighlightOutset(taskDelegate.itemSpacing)
        anchors.centerIn: parent
        width: taskDelegate.vertical ? taskDelegate.highlightSpan : parent.width + 2 * outset
        height: taskDelegate.vertical ? parent.height + 2 * outset : taskDelegate.highlightSpan
    }
    TaskHighlight {
        objectName: "taskHighlight"
        radius: taskDelegate.effect === "highlight" ? (taskDelegate.options.itemRadius ?? 8) : 6
        color: {
            if (taskDelegate.pointerOver && taskDelegate.effect === "highlight")
                return Qt.alpha("white", Math.max(taskDelegate.focusedTask ? .15 : 0, taskDelegate.intensity));
            if (taskDelegate.focusedTask)
                return taskDelegate.flat ? "#21ffffff" : Qt.tint(taskDelegate.accent, "#40ffffff");
            return taskDelegate.flat ? "transparent" : "#343a47";
        }
        border.color: taskDelegate.flat ? "#29ffffff" : taskDelegate.modelData.minimized ? "#606778" : taskDelegate.focusedTask ? "#8fbaff" : "#626b7d"
        border.width: taskDelegate.flat ? (taskDelegate.focusedTask ? 1 : 0) : taskDelegate.focusedTask ? 2 : 1
    }
    // The flat edge faces the workspace. Running marks paint over the feedback.
    TaskHighlight {
        id: tab
        objectName: "taskHoverTab"
        readonly property real corner: taskDelegate.options.itemRadius ?? 8
        readonly property string side: taskDelegate.edge
        topLeftRadius: side === "top" || side === "left" ? corner : 0
        topRightRadius: side === "top" || side === "right" ? corner : 0
        bottomLeftRadius: side === "bottom" || side === "left" ? corner : 0
        bottomRightRadius: side === "bottom" || side === "right" ? corner : 0
        color: Qt.alpha("white", taskDelegate.intensity)
        visible: taskDelegate.effect === "tab" && taskDelegate.pointerOver
        Rectangle {
            width: taskDelegate.vertical ? 1 : parent.width
            height: taskDelegate.vertical ? parent.height : 1
            x: tab.side === "left" ? parent.width - width : 0
            y: tab.side === "top" ? parent.height - height : 0
            color: tab.color
        }
    }
    Rectangle {
        anchors.verticalCenter: faceButton.verticalCenter
        anchors.horizontalCenter: taskDelegate.namesOnly ? parent.horizontalCenter : faceButton.horizontalCenter
        width: Math.min(parent.width, parent.height)
        height: width
        radius: width / 2
        opacity: taskDelegate.glow && taskDelegate.pointerOver ? 1 : 0
        visible: opacity > 0
        Behavior on opacity {
            enabled: !taskDelegate.templateNode?.reducedMotion
            TransitionTime {}
        }
        Repeater {
            model: parent.visible ? 10 : 0
            Rectangle {
                required property int index
                anchors.centerIn: parent
                width: (parent?.width ?? 0) * (1 - index * .085)
                height: width
                radius: width / 2
                color: Qt.alpha(taskDelegate.accent, taskDelegate.intensity * .4)
            }
        }
        color: "transparent"
    }
    ToolButton {
        id: faceButton
        anchors.fill: parent
        anchors.rightMargin: taskDelegate.named && !taskDelegate.vertical ? parent.width - taskDelegate.extent : 0
        anchors.bottomMargin: taskDelegate.vertical && taskDelegate.named ? parent.height - taskDelegate.extent : 0
        visible: !taskDelegate.namesOnly && !taskDelegate.decorationOnly
        // The translated hit target follows the icon without resizing the grid.
        property real factor: taskDelegate.zoom
        Behavior on factor {
            enabled: !taskDelegate.templateNode?.reducedMotion
            TransitionTime {}
        }
        Binding {
            target: faceButton.contentItem
            property: "scale"
            value: faceButton.factor
        }
        background: null
        palette.buttonText: "#f3f5f7"
        Loader {
            anchors.fill: parent
            active: taskDelegate.customized
            scale: faceButton.factor
            sourceComponent: WidgetNode {
                anchors.centerIn: parent
                node: Presentation.taskArtwork(taskDelegate.templateNode, taskDelegate.options, taskDelegate.extent)
                iconLight: taskDelegate.lightAmount
                itemData: Object.assign({}, taskDelegate.modelData, {
                    running: taskDelegate.running,
                    grouped: taskDelegate.count > 1,
                    count: taskDelegate.count
                })
                simulated: !faceButton.enabled ? "disabled" : faceButton.down ? "pressed" : faceButton.hovered ? "hover" : faceButton.visualFocus ? "focused" : ""
                enabled: false
                preview: true
                accent: taskDelegate.accent
                dataSource: taskDelegate.provider
                revision: taskDelegate.revision
                scale: Math.min(taskDelegate.options.iconSize ? (taskDelegate.extent - 8) / Math.max(implicitWidth, implicitHeight) : 1, parent.width / implicitWidth, parent.height / implicitHeight)
            }
        }
        IconLight {
            artworkButton: faceButton
            amount: taskDelegate.customized ? 0 : taskDelegate.lightAmount
            scale: faceButton.factor
            duration: taskDelegate.templateNode?.reducedMotion ? 0 : taskDelegate.templateNode?.duration ?? 120
        }
        icon.color: "transparent"
        padding: 3
        icon.width: taskDelegate.extent - 8
        icon.height: taskDelegate.extent - 8
        icon.name: taskDelegate.customized || taskDelegate.modelData.iconSource ? "" : taskDelegate.modelData.iconName || "application-x-executable"
        icon.source: taskDelegate.customized ? "" : taskDelegate.modelData.iconSource || ""
        text: ""
        display: AbstractButton.TextBesideIcon
        enabled: taskDelegate.running || !!taskDelegate.modelData.newInstance
        Accessible.name: taskDelegate.modelData.title || taskDelegate.appName
        Accessible.description: [
            taskDelegate.hasNotifications ? taskDelegate.notificationCount + (taskDelegate.notificationCount === 1 ? " notification" : " notifications") : "",
            taskDelegate.audioState === 2 ? "Playing audio" : taskDelegate.audioState === 1 ? "Audio muted" : ""
        ].filter(Boolean).join(", ")
        onClicked: taskDelegate.activate()
    }
    // The compositor signals window arrival, but supplies no percentage.
    Loader {
        anchors.centerIn: faceButton
        width: taskDelegate.extent - 2
        height: width
        active: !!taskDelegate.modelData.launching && !taskDelegate.namesOnly
        enabled: false
        z: 3
        sourceComponent: Canvas {
            id: ring
            objectName: "launchRing"
            readonly property bool still: !!taskDelegate.templateNode?.reducedMotion
            property real sweep: still ? .75 : .1
            NumberAnimation on sweep {
                running: !ring.still
                from: .1
                to: .9
                duration: 2200
                easing.type: Easing.OutCubic
            }
            RotationAnimation on rotation {
                running: !ring.still
                from: 0
                to: 360
                duration: 1500
                loops: Animation.Infinite
            }
            onSweepChanged: requestPaint()
            onPaint: {
                const ctx = getContext("2d");
                ctx.clearRect(0, 0, width, height);
                ctx.lineWidth = 2.5;
                ctx.lineCap = "round";
                ctx.strokeStyle = "#59cbff";
                ctx.beginPath();
                ctx.arc(width / 2, height / 2, Math.max(1, width / 2 - 2), -Math.PI / 2, Math.PI * (2 * sweep - .5));
                ctx.stroke();
            }
        }
    }
    ToolButton {
        id: nameButton
        visible: taskDelegate.named && !taskDelegate.decorationOnly
        anchors.fill: parent
        anchors.leftMargin: taskDelegate.namesOnly || taskDelegate.vertical ? 0 : taskDelegate.extent
        anchors.topMargin: taskDelegate.vertical && !taskDelegate.namesOnly ? taskDelegate.extent : 0
        padding: 0
        enabled: faceButton.enabled
        Accessible.name: taskDelegate.appName
        background: null
        contentItem: Item {}
        Column {
            anchors.centerIn: parent
            Label {
                width: Math.max(0, nameButton.width - 4)
                text: taskDelegate.appName
                textFormat: Text.PlainText
                elide: Text.ElideRight
                horizontalAlignment: Text.AlignHCenter
                font.pixelSize: 12
                color: "#f3f5f7"
            }
            Label {
                width: Math.max(0, nameButton.width - 4)
                visible: taskDelegate.mode === "details" && nameButton.height >= 30 && !!text && text !== taskDelegate.appName
                text: taskDelegate.modelData.genericName || taskDelegate.modelData.title || ""
                textFormat: Text.PlainText
                elide: Text.ElideRight
                horizontalAlignment: Text.AlignHCenter
                font.pixelSize: 11
                color: "#bac4d0"
            }
        }
        onClicked: taskDelegate.activate()
    }
    MouseArea {
        anchors.fill: parent
        acceptedButtons: Qt.MiddleButton | Qt.RightButton
        onClicked: mouse => mouse.button === Qt.MiddleButton ? taskDelegate.newInstance() : taskDelegate.context()
    }
    Rectangle {
        objectName: "taskUnderline"
        visible: taskDelegate.running
        width: taskDelegate.vertical ? 3 : parent.width * .5
        height: taskDelegate.vertical ? parent.height * .5 : 3
        x: taskDelegate.vertical ? (taskDelegate.edge === "left" ? 0 : parent.width - width) : (parent.width - width) / 2
        y: taskDelegate.vertical ? (parent.height - height) / 2 : (taskDelegate.edge === "top" ? 0 : parent.height - height)
        radius: 2
        color: taskDelegate.modelData.active ? Presentation.activeUnderline(taskDelegate.options) : "#97ffffff"
    }
    Loader {
        id: speaker
        active: taskDelegate.audioState > 0 && !taskDelegate.decorationOnly
        anchors.top: parent.top
        anchors.right: taskDelegate.namesOnly ? parent.right : faceButton.right
        width: Math.min(19, Math.round(taskDelegate.extent * .48))
        height: width
        z: 4
        enabled: false
        sourceComponent: Rectangle {
            objectName: "taskSpeaker"
            color: "#ed15191f"
            radius: width / 2
            Canvas {
                anchors.fill: parent
                readonly property bool muted: taskDelegate.audioState === 1
                onMutedChanged: requestPaint()
                onPaint: {
                    const ctx = getContext("2d");
                    ctx.reset();
                    ctx.scale(width / 20, height / 20);
                    ctx.fillStyle = "#ffffff";
                    ctx.strokeStyle = "#ffffff";
                    ctx.lineWidth = 1.5;
                    ctx.lineCap = "round";
                    ctx.beginPath();
                    ctx.moveTo(3, 8); ctx.lineTo(6, 8); ctx.lineTo(10, 4);
                    ctx.lineTo(10, 16); ctx.lineTo(6, 12); ctx.lineTo(3, 12);
                    ctx.fill();
                    ctx.beginPath();
                    if (muted) {
                        ctx.moveTo(12.5, 8); ctx.lineTo(16.5, 12);
                        ctx.moveTo(12.5, 12); ctx.lineTo(16.5, 8);
                    } else {
                        ctx.arc(9, 10, 4, -.73, .73);
                        ctx.moveTo(14.2, 5.3);
                        ctx.arc(9, 10, 7, -.73, .73);
                    }
                    ctx.stroke();
                }
            }
        }
    }
    Rectangle {
        objectName: "taskNotificationBadge"
        visible: taskDelegate.hasNotifications
        x: speaker.active ? 0 : parent.width - width
        height: Math.min(17, taskDelegate.crossSpace)
        width: Math.max(height, badgeText.implicitWidth + 5)
        radius: height / 2
        color: "#15212d"
        border.color: "#5bceff"
        z: 5
        Text {
            id: badgeText
            anchors.centerIn: parent
            text: taskDelegate.notificationCount > 99 ? "99+" : taskDelegate.notificationCount
            font.pixelSize: 10
            font.weight: Font.DemiBold
            color: "#a0e5ff"
        }
    }
    Rectangle {
        objectName: "windowCountBadge"
        visible: taskDelegate.options.showWindowCount === true && taskDelegate.count > 1
        x: speaker.active || taskDelegate.hasNotifications ? 0 : parent.width - width
        y: speaker.active && taskDelegate.hasNotifications ? parent.height - height - 3 : 0
        width: Math.max(height, number.implicitWidth + 5)
        height: 15
        radius: height / 2
        color: "#28303b"
        border.color: "#60ffffff"
        Text {
            id: number
            anchors.centerIn: parent
            text: taskDelegate.count
            font.pixelSize: 10
            font.weight: Font.DemiBold
            color: "#ffffff"
        }
    }
    HoverHandler {
        id: taskHover
    }
}
