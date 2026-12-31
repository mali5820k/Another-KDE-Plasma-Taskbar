// SPDX-License-Identifier: MIT
// Render the panel's own controls without contacting any desktop services.
import QtQuick
import "../qml"
import "../qml/Presentation.js" as Presentation

Window {
    id: window
    visible: true
    width: 440
    height: 526
    color: view.colors.background
    QtObject {
        id: fixture
        signal passwordRequested(string path, string name, string security)
        function wifiCounters(path) { return []; }
        readonly property var state: ({
            wifi: true, wifiAvailable: true, bluetoothAvailable: true, hotspotAvailable: true,
            accessPoints: [
                {name: "Studio", strength: 94, path: "/studio", active: true, locked: true, security: "WPA2"},
                {name: "Guest", strength: 77, path: "/guest", active: false, locked: false, security: ""},
                {name: "Workshop", strength: 45, path: "/work", active: false, locked: true, security: "WPA2"},
                {name: "Garden", strength: 24, path: "/garden", active: false, locked: true, security: "WPA2"}
            ],
            defaultSink: "headset",
            sinks: [
                {index: 1, title: "Headphones", name: "headset", kind: "sinks", volume: 48},
                {index: 2, title: "Desktop speakers", name: "speakers", kind: "sinks", volume: 32},
                {index: 3, title: "Display audio", name: "display", kind: "sinks", volume: 60}
            ],
            profiles: ["power-saver", "balanced", "performance"], profile: "balanced"
        })
    }
    Rectangle { anchors.fill: parent; color: view.colors.background }
    StatusView {
        id: view
        anchors.fill: parent
        colors: Presentation.popupColors({background:"#1a1d24"}, {}, Qt.color("#67d5f4"))
        section: "network"
        title: ({"network":"Wi-Fi & Bluetooth", "sound":"Audio Volume", "power":"Power management"})[section]
        backend: fixture
        battery: ({})
        accent: colors.primary
    }
    Timer {
        id: timer
        running: true
        interval: 270
        onTriggered: window.contentItem.grabToImage(image => {
            if (!image.saveToFile(view.section + ".png")) Qt.exit(1);
            if (view.section === "power") { Qt.quit(); return; }
            view.section = view.section === "network" ? "sound" : "power";
            window.height = view.section === "sound" ? 464 : 195;
            timer.restart();
        })
    }
}
