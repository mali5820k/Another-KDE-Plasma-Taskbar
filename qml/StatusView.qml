// SPDX-License-Identifier: MIT
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Pane {
    id: view
    required property var colors
    required property string section
    property var header: ({})
    readonly property real extraHeight: Math.max(0, heading.implicitHeight - 32)
    required property string title
    required property var backend
    required property var battery
    required property color accent
    readonly property var info: backend.state
    property string audioKind: "sinks"
    property bool confirmHotspot: false
    readonly property var connected: (info.accessPoints || []).filter(ap => ap.active)
    FontMetrics {
        id: networkFont
        font.pixelSize: 14
    }
    readonly property int actionWidth: Math.ceil(Math.max(networkFont.advanceWidth("Connect"),
                                                         networkFont.advanceWidth("Disconnect"))) + 28
    property var joining: null
    // Sample only the visible network menu. Keep rates separate from the scan model.
    property var speeds: ({})
    Timer {
        interval: 1000
        running: view.visible && !!view.Window.window?.visible && view.section === "network" && view.connected.length > 0
        triggeredOnStart: true
        repeat: true
        property var previous: ({})
        onRunningChanged: if (!running) {
            previous = {};
            view.speeds = {};
        }
        function rate(bytes, elapsed) {
            const perSecond = Math.max(0, bytes * 1000 / elapsed);
            if (perSecond < 1024) return Math.round(perSecond) + " B/s";
            if (perSecond < 1048576) return (perSecond / 1024).toFixed(1) + " KiB/s";
            return (perSecond / 1048576).toFixed(1) + " MiB/s";
        }
        onTriggered: {
            const now = Date.now(), next = {}, speeds = {};
            for (const ap of view.connected) {
                const counters = view.backend.wifiCounters(ap.path);
                if (counters.length !== 2) continue;
                const old = previous[ap.path];
                next[ap.path] = {time:now, rx:counters[0], tx:counters[1]};
                if (old && now > old.time)
                    speeds[ap.path] = "↓ " + rate(counters[0] - old.rx, now - old.time) +
                                      "   ↑ " + rate(counters[1] - old.tx, now - old.time);
            }
            previous = next;
            view.speeds = speeds;
        }
    }
    readonly property var selectedAp: joining && (info.accessPoints || []).find(ap =>
        ap.path === joining.path && ap.name === joining.name && ap.security === joining.security)
    function cancelJoin() {
        password.clear();
        joining = null;
    }
    function submitPassword() {
        if (!selectedAp || !password.length || info.pending) return;
        backend.joinPersonal(joining.path, joining.name, joining.security, password.text);
        cancelJoin();
    }
    Connections {
        target: view.backend
        function onPasswordRequested(path, name, security) {
            if (view.section !== "network" || !view.visible) return;
            password.clear();
            view.joining = {path, name, security};
            password.forceActiveFocus();
        }
    }
    onSectionChanged: if (section !== "network" && joining) cancelJoin()
    signal settings
    padding: 16
    background: Rectangle {
        color: "transparent"
        radius: 14
        border.color: "transparent"
    }
    palette.window: view.colors.background
    palette.windowText: view.colors.text
    palette.text: view.colors.text
    palette.button: view.colors.tertiary
    palette.buttonText: view.colors.buttonText
    palette.highlight: accent
    palette.highlightedText: view.colors.selectedText
    palette.base: view.colors.secondary
    palette.placeholderText: Qt.alpha(view.colors.cardText, .68)
    component RadioTile: Switch {
        id: tile
        required property bool powered
        required property bool available
        property bool busy: false
        Layout.fillWidth: true
        Layout.preferredWidth: 120
        implicitHeight: 66
        enabled: available && !busy
        checked: powered && available
        checkable: false
        padding: 10
        background: Rectangle {
            radius: 10
            color: tile.hovered ? view.colors.tertiary : view.colors.secondary
            border.color: tile.visualFocus ? view.colors.primary : view.colors.border
        }
        contentItem: Column {
            spacing: 7
            Label {
                text: tile.text
                font.weight: Font.Medium
                color: tile.hovered ? view.colors.buttonText : view.colors.cardText
            }
            Label {
                text: !tile.available ? "Unavailable" : tile.busy ? "…" : tile.powered ? "On" : "Off"
                font.pixelSize: 12
                color: Qt.alpha(view.colors.cardText, .76)
            }
        }
        indicator: Rectangle {
            x: tile.width - width - 10
            y: tile.height - height - 11
            visible: tile.available
            width: 32
            height: 18
            radius: 9
            color: tile.powered ? view.colors.primary : Qt.alpha(view.colors.cardText, .32)
            Rectangle {
                x: tile.powered ? 16 : 2
                Behavior on x {
                    NumberAnimation {
                        duration: 110
                    }
                }
                y: 2
                width: 14
                height: 14
                radius: 7
                color: tile.powered ? view.colors.selectedText : view.colors.cardText
            }
        }
    }
    component Line: Label {
        Layout.fillWidth: true
        wrapMode: Text.Wrap
        textFormat: Text.PlainText
    }
    contentItem: ColumnLayout {
        spacing: 10
        RowLayout {
            PopoverHeader {
                id: heading
                title: view.title
                ink: view.colors.text
                settings: view.header
            }
            StudioButton {
                text: "Settings"
                subtle: true
                onClicked: view.settings()
            }
        }
        RowLayout {
            visible: view.section === "sound"
            Repeater {
                model: ["sinks", "sources", "sink-inputs"]
                StudioButton {
                    required property string modelData
                    required property int index
                    Layout.fillWidth: true
                    text: ["Outputs", "Inputs", "Applications"][index]
                    subtle: true
                    checked: view.audioKind === modelData
                    Rectangle {
                        anchors.bottom: parent.bottom
                        width: parent.width
                        height: 2
                        visible: parent.checked
                        color: view.accent
                    }
                    onClicked: view.audioKind = modelData
                }
            }
        }
        ListView {
            visible: view.section === "sound"
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            spacing: 12
            model: view.info[view.audioKind] || []
            Label {
                anchors.centerIn: parent
                visible: !parent.count
                text: "No active audio devices or streams"
            }
            delegate: ColumnLayout {
                id: audioRow
                required property var modelData
                readonly property bool current: !!modelData.name && modelData.name ===
                    (modelData.kind === "sinks" ? view.info.defaultSink : view.info.defaultSource)
                width: ListView.view.width - 12
                RowLayout {
                    Line {
                        text: audioRow.modelData.title
                        elide: Text.ElideRight
                        maximumLineCount: 2
                    }
                    StudioButton {
                        visible: audioRow.modelData.kind !== "sink-inputs"
                        objectName: "audioDefault-" + audioRow.modelData.index
                        text: audioRow.current ? "✓  Default" : "Set default"
                        Accessible.name: text + " · " + audioRow.modelData.title
                        checked: audioRow.current
                        subtle: true
                        onClicked: if (!audioRow.current) view.backend.audio(audioRow.modelData.kind, audioRow.modelData.index, "default")
                    }
                }
                RowLayout {
                    StudioButton {
                        Layout.preferredWidth: 82
                        subtle: true
                        text: audioRow.modelData.muted ? "Unmute" : "Mute"
                        onClicked: view.backend.audio(audioRow.modelData.kind, audioRow.modelData.index, "mute")
                    }
                    LevelSlider {
                        id: level
                        Layout.fillWidth: true
                        from: 0
                        to: 100
                        stepSize: 1
                        value: audioRow.modelData.volume
                        onPressedChanged: if (!pressed)
                            view.backend.audio(audioRow.modelData.kind, audioRow.modelData.index, "volume", value)
                        onMoved: if (!pressed)
                            view.backend.audio(audioRow.modelData.kind, audioRow.modelData.index, "volume", value)
                    }
                    Label {
                        text: Math.round(level.value) + "%"
                        Layout.preferredWidth: 45
                    }
                }
            }
            ScrollBar.vertical: ScrollBar {}
        }
        Line {
            visible: view.section === "sound" && !!text
            text: view.info.audioError || ""
        }
        RowLayout {
            visible: view.section === "network" || view.section === "bluetooth"
            spacing: 6
            RadioTile {
                visible: view.section === "network"
                text: "Wi-Fi"
                available: !!view.info.wifiAvailable
                powered: !!view.info.wifi
                onClicked: view.backend.wireless(!powered)
            }
            RadioTile {
                text: "Bluetooth"
                available: !!view.info.bluetoothAvailable
                busy: !!view.info.btBusy
                powered: !!view.info.bluetooth
                onClicked: view.backend.radio("bluetooth")
            }
            RadioTile {
                visible: view.section === "network"
                text: "Hotspot"
                available: !!view.info.wifi && !!view.info.hotspotAvailable
                busy: !!view.info.hotspotBusy
                powered: !!view.info.hotspot
                onClicked: if (powered)
                    view.backend.radio("stopHotspot")
                else
                    view.confirmHotspot = !view.confirmHotspot
            }
        }
        RowLayout {
            visible: view.section === "network" && view.confirmHotspot
            Line {
                text: "Creating a hotspot can disconnect Wi-Fi. Manage it in Network Settings."
            }
            StudioButton {
                text: "Create"
                onClicked: {
                    view.confirmHotspot = false;
                    view.backend.radio("startHotspot");
                }
            }
        }
        Line {
            visible: view.section === "network" && !!text
            text: view.info.pending ? "Connecting…" : view.info.networkError || (!view.info.wifi ? "Wi-Fi is off or unavailable" : "")
        }
        RowLayout {
            visible: view.section === "network" && !view.joining
            StudioField {
                id: search
                searchField: true
                Layout.fillWidth: true
                color: view.colors.cardText
                placeholderText: "Search available networks"
            }
            StudioButton {
                text: "Scan"
                subtle: true
                enabled: !!view.info.wifi
                onClicked: view.backend.rescan()
            }
        }
        // Keep the editor outside the scan model so updates cannot replace the focused field.
        ColumnLayout {
            visible: view.section === "network" && !!view.joining
            Line {
                font.weight: Font.DemiBold
                text: (view.joining?.name || "") + (view.selectedAp ? "" : " · Out of range")
                maximumLineCount: 2
                elide: Text.ElideRight
            }
            StudioField {
                id: password
                objectName: "wifiPassword"
                Layout.fillWidth: true
                color: view.colors.cardText
                placeholderText: "Wi-Fi password"
                Accessible.name: "Password for " + (view.joining?.name || "")
                echoMode: TextInput.Password
                passwordCharacter: "●"
                passwordMaskDelay: 0
                inputMethodHints: Qt.ImhHiddenText | Qt.ImhSensitiveData | Qt.ImhNoPredictiveText
                onAccepted: view.submitPassword()
            }
            RowLayout {
                Item { Layout.fillWidth: true }
                StudioButton { text: "Cancel"; onClicked: view.cancelJoin() }
                StudioButton {
                    text: "Connect"
                    primary: true
                    enabled: !!view.selectedAp && password.length > 0 && !view.info.pending
                    onClicked: view.submitPassword()
                }
            }
        }
        ListView {
            visible: view.section === "network"
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            spacing: 10
            model: view.connected.concat((view.info.accessPoints || []).filter(ap =>
                !ap.active && ap.path !== view.joining?.path && ap.name.toLowerCase().includes(search.text.toLowerCase())))
            delegate: ColumnLayout {
                id: networkEntry
                required property int index
                required property var modelData
                width: ListView.view.width - 12
                Label {
                    visible: networkEntry.index === 0 || networkEntry.index === view.connected.length
                    text: networkEntry.modelData.active ? "Connected" : "Available"
                    font.weight: Font.DemiBold
                    color: view.colors.muted
                    topPadding: 5
                }
                Rectangle {
                    objectName: "wifiCard-" + networkEntry.index
                    Layout.fillWidth: true
                    implicitHeight: networkRow.implicitHeight + 20
                    radius: 10
                    color: view.colors.secondary
                    RowLayout {
                        id: networkRow
                        x: 14
                        y: 10
                        width: parent.width - 28
                        spacing: 10
                        Item {
                            Layout.preferredWidth: 40
                            Layout.preferredHeight: 26
                            Canvas {
                                objectName: "wifiSignal"
                                width: 26
                                height: 26
                                readonly property int waves: Math.ceil(networkEntry.modelData.strength / 25)
                                property color ink: view.colors.cardText
                                onWavesChanged: requestPaint()
                                onInkChanged: requestPaint()
                                onPaint: {
                                    const c = getContext("2d");
                                    c.reset();
                                    c.fillStyle = ink;
                                    c.beginPath();
                                    c.arc(13, 22, 1.6, 0, Math.PI * 2);
                                    c.fill();
                                    c.lineWidth = 2;
                                    c.lineCap = "round";
                                    for (let i = 0; i < 4; ++i) {
                                        c.beginPath();
                                        c.strokeStyle = Qt.alpha(ink, i < waves ? 1 : .2);
                                        c.arc(13, 22, 5 + i * 4, Math.PI * 1.26, Math.PI * 1.74);
                                        c.stroke();
                                    }
                                }
                            }
                            Rectangle {
                                objectName: "wifiLock"
                                visible: !!networkEntry.modelData.locked
                                anchors.right: parent.right
                                y: 12
                                width: 10
                                height: 8
                                radius: 2
                                color: view.colors.cardText
                                Rectangle {
                                    anchors.horizontalCenter: parent.horizontalCenter
                                    y: -5
                                    width: 7
                                    height: 7
                                    radius: 3
                                    color: "transparent"
                                    border.width: 1.5
                                    border.color: view.colors.cardText
                                }
                            }
                        }
                        ColumnLayout {
                            Layout.fillWidth: true
                            Layout.minimumWidth: 0
                            spacing: 2
                            Line {
                                text: networkEntry.modelData.name
                                color: view.colors.cardText
                                font.weight: Font.Medium
                                maximumLineCount: 1
                                elide: Text.ElideRight
                            }
                            Line {
                                text: networkEntry.modelData.strength + "%  ·  " + (networkEntry.modelData.security || "Open")
                                color: Qt.alpha(view.colors.cardText, .78)
                                font.pixelSize: 12
                            }
                            Line {
                                visible: !!networkEntry.modelData.active && !!text
                                text: view.speeds[networkEntry.modelData.path] || ""
                                color: Qt.alpha(view.colors.cardText, .78)
                                font.pixelSize: 12
                            }
                        }
                        StudioButton {
                            id: networkAction
                            objectName: networkEntry.modelData.active ? "disconnectWifi" : "connectWifi"
                            text: networkEntry.modelData.active ? "Disconnect" : "Connect"
                            Layout.minimumWidth: view.actionWidth
                            Layout.maximumWidth: view.actionWidth
                            palette.text: view.colors.buttonText
                            background: Rectangle {
                                radius: 7
                                color: Qt.tint(view.colors.tertiary, Qt.alpha(view.colors.buttonText,
                                    networkAction.down ? .19 : networkAction.hovered ? .12 : .045))
                                border.width: networkAction.visualFocus ? 2 : 1
                                border.color: networkAction.visualFocus ? view.accent : Qt.alpha(view.colors.buttonText, .22)
                            }
                            Accessible.name: text + " · " + networkEntry.modelData.name
                            enabled: !view.info.pending && !view.joining
                            onClicked: networkEntry.modelData.active ? view.backend.disconnectWifi(networkEntry.modelData.path) :
                                                         view.backend.connectNetwork(networkEntry.modelData.path)
                        }
                    }
                }
            }
            Label {
                anchors.centerIn: parent
                visible: !parent.count && !view.joining && !!view.info.wifi
                text: "No networks found"
                color: view.colors.muted
            }
            ScrollBar.vertical: ScrollBar {}
        }
        Line {
            visible: ["bluetooth", "network"].includes(view.section) && !!view.info.bluetoothError
            text: view.info.bluetoothError || ""
        }
        Line {
            visible: view.section === "power"
            text: view.battery.percent !== undefined ? view.battery.toolTip : "Power profile"
            font.weight: Font.DemiBold
        }
        RowLayout {
            visible: view.section === "power"
            Repeater {
                model: view.info.profiles || []
                StudioButton {
                    required property string modelData
                    Layout.fillWidth: true
                    horizontalPadding: 6
                    text: ({"power-saver":"Power saver", balanced:"Balanced", performance:"Performance"})[modelData] || modelData
                    checked: view.info.profile === modelData
                    Accessible.checked: checked
                    enabled: !view.info.profileBusy
                    onClicked: if (!checked) view.backend.setPowerProfile(modelData)
                }
            }
        }
        Line {
            visible: view.section === "power" && !!text
            text: view.info.profileError || (!view.info.profiles?.length ? "Power profiles unavailable" : "")
        }
        Line {
            visible: view.section === "brightness"
            text: view.info.brightnessMax ? "Brightness · " + Math.round(light.value) + "%" : "Brightness control unavailable"
        }
        LevelSlider {
            id: light
            Layout.fillWidth: true
            visible: view.section === "brightness" && !!view.info.brightnessMax
            from: 1
            to: 100
            value: 100 * (view.info.brightness || 0) / (view.info.brightnessMax || 1)
            onMoved: view.backend.brightness(value)
        }
        Item {
            visible: ["power", "brightness", "bluetooth"].includes(view.section)
            Layout.fillHeight: true
        }
    }
}
