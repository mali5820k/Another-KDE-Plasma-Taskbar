// SPDX-License-Identifier: MIT
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import "Presentation.js" as Presentation

// The strip and overflow share artwork, including custom item templates.
ToolButton {
    id: button
    required property var strip
    required property var modelData
    hoverEnabled: true
    padding: 0
    display: AbstractButton.IconOnly
    icon.width: strip.iconSize
    icon.height: strip.iconSize
    readonly property bool system: !!modelData.system
    readonly property real lightAmount: Presentation.statusBrightness(strip.options, hovered)
    IconLight {
        artworkButton: button
        amount: button.custom ? 0 : button.lightAmount
        duration: button.strip.templateNode?.reducedMotion ? 0 : 100
    }
    readonly property bool custom: !system && !!button.strip.templateNode.type
    readonly property var info: modelData.key === "power" ? Presentation.systemItems(button.strip.options, button.strip.battery).find(e => e.key === "power") || modelData : modelData
    Accessible.name: {
        const status = button.strip.status;
        if (info.key === "bluetooth") {
            if (!status.bluetoothAvailable) return "Bluetooth · Unavailable";
            return "Bluetooth · " + (status.bluetooth ? "On" : "Off");
        }
        if (info.key === "sound") {
            if (status.muted) return "Sound · Muted";
            return "Sound · " + (status.volume >= 0 ? status.volume + "%" : "Unavailable");
        }
        if (info.key === "network" && status.wifiName)
            return "Wi-Fi & Bluetooth · " + status.wifiName + " · " + status.strength + "%";
        return info.title || info.identity || info.key;
    }
    Rectangle {
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.topMargin: 4
        width: 8
        height: 8
        radius: 4
        color: "#50b6ff"
        visible: button.info.key === "notifications" && button.strip.noticeCount > 0
    }
    icon.color: system ? "#f5f6f8" : "transparent"
    readonly property bool bolt: info.key === "power" && button.strip.battery?.percent === undefined && !custom
    Loader {
        active: button.bolt
        anchors.centerIn: parent
        sourceComponent: Canvas {
            width: button.strip.iconSize
            height: width
            onPaint: {
                const c = getContext("2d");
                c.reset();
                c.scale(width / 20, height / 20);
                c.beginPath();
                c.moveTo(12, 1); c.lineTo(4, 12); c.lineTo(10, 12);
                c.lineTo(8, 19); c.lineTo(16, 8); c.lineTo(10, 8);
                c.closePath();
                c.strokeStyle = "#f5f6f8";
                c.lineWidth = 1.45;
                c.lineJoin = "round";
                c.stroke();
            }
        }
    }
    icon.name: custom || bolt || info.iconSource ? "" : button.strip.iconFor(info)
    icon.source: custom ? "" : info.iconSource || ""
    Loader {
        anchors.centerIn: parent
        active: button.custom
        sourceComponent: WidgetNode {
            node: button.strip.templateNode
            iconLight: button.lightAmount
            itemData: button.modelData
            dataSource: button.strip.provider
            revision: button.strip.revision
            accent: button.strip.accent
            simulated: button.down ? "pressed" : button.hovered ? "hover" : button.visualFocus ? "focused" : ""
            preview: true
            enabled: false
            scale: Math.min(1, button.strip.iconSize / Math.max(implicitWidth, implicitHeight))
        }
    }
}
