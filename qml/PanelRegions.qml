// SPDX-License-Identifier: MIT
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import "Presentation.js" as Presentation

Item {
    id: contents
    required property var panel
    required property bool showDesktopButton
    z: 2
    anchors.fill: parent
    // Keep the full cross-axis hit area and running indicators inside the clip.
    readonly property int endPadding: Math.max(Presentation.endInset, Math.round(contents.panel.panelThickness * 0.10))
    anchors.leftMargin: contents.panel.vertical ? 2 : endPadding
    anchors.topMargin: contents.panel.vertical ? endPadding : 2
    anchors.rightMargin: anchors.leftMargin + (!contents.panel.vertical && contents.showDesktopButton ? contents.panel.desktopExtent : 0)
    anchors.bottomMargin: anchors.topMargin + (contents.panel.vertical && contents.showDesktopButton ? contents.panel.desktopExtent : 0)
    clip: true

    // Coalesce changes while rows are being measured or rebuilt. The
    // controller preserves the full edge strip while the panel is hidden.
    Timer {
        id: inputUpdate
        interval: 0
        onTriggered: contents.panel.panelController.updateInputRegion()
    }
    onShowDesktopButtonChanged: inputUpdate.restart()
    function regionElements(regionId) {
        return contents.panel.panelModel.elements.filter(element => element.regionId === regionId);
    }

    function remeasure() {
        measureTimer.restart();
    }

    Timer {
        id: measureTimer
        interval: 0
        onTriggered: {
            var extent = contents.endPadding * 2;
            for (let i = 0; i < regionRepeater.count; ++i) {
                const item = regionRepeater.itemAt(i) as Region;
                if (item && item.modelData.end > item.modelData.start)
                    extent = Math.max(extent, contents.endPadding * 2 + (item.preferredExtent + 2 * item.inset) * 10000 / (item.modelData.end - item.modelData.start));
            }
            contents.panel.panelController.updateContentExtent(Math.ceil(extent) + (contents.showDesktopButton ? contents.panel.desktopExtent : 0));
        }
    }

    Repeater {
        id: regionRepeater
        property int revision: 0
        onItemAdded: revision++
        onItemRemoved: revision++
        onCountChanged: inputUpdate.restart()
        model: contents.panel.panelModel.regions
        delegate: Region {}
        component Region: Flickable {
            id: regionItem
            Rectangle {
                x: contents.panel.vertical ? 0 : regionItem.baseStart - regionItem.x
                y: contents.panel.vertical ? regionItem.baseStart - regionItem.y : 0
                width: contents.panel.vertical ? regionItem.width : regionItem.baseEnd - regionItem.baseStart
                height: contents.panel.vertical ? regionItem.baseEnd - regionItem.baseStart : regionItem.height
                visible: !contents.panel.panelModel.style.distributed
                color: regionItem.modelData.background
            }
            RegionSurface {
                objectName: "regionSurface"
                onXChanged: inputUpdate.restart()
                onYChanged: inputUpdate.restart()
                onWidthChanged: inputUpdate.restart()
                onHeightChanged: inputUpdate.restart()
                onVisibleChanged: inputUpdate.restart()
                Component.onCompleted: inputUpdate.restart()
                parent: contents.panel.contentItem
                z: -1
                panelStyle: contents.panel.panelModel.style
                region: regionItem.modelData
                vertical: contents.panel.vertical
                start: vertical ? contents.y + regionItem.y : contents.x + regionItem.x
                available: vertical ? regionItem.height : regionItem.width
                strip: vertical ? verticalItems : horizontalItems
                scrollOffset: vertical ? regionItem.contentY : regionItem.contentX
                desktop: contents.showDesktopButton
            }
            contentWidth: contents.panel.vertical ? width : Math.max(width, usedExtent)
            contentHeight: contents.panel.vertical ? Math.max(height, usedExtent) : height
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.horizontal: ScrollBar {
                policy: regionItem.contentWidth > regionItem.width ? ScrollBar.AlwaysOn : ScrollBar.AlwaysOff
            }
            ScrollBar.vertical: ScrollBar {
                policy: regionItem.contentHeight > regionItem.height ? ScrollBar.AlwaysOn : ScrollBar.AlwaysOff
            }
            required property var modelData
            function flexibleSpace(repeater, available, tray) {
                if (tray && contents.panel.panelModel.lengthMode === "fit")
                    return 10000;
                let flexible = 0;
                for (let i = 0; i < repeater.count; ++i) {
                    const item = repeater.itemAt(i);
                    if (!item)
                        continue;
                    if (item.isTray || item.isTasks)
                        ++flexible;
                    else
                        available -= contents.panel.vertical ? item.implicitHeight : item.implicitWidth;
                }
                return Math.max(1, (available - contents.panel.itemGap * (repeater.count - 1)) / Math.max(1, flexible));
            }
            function gap(repeater, available) {
                if (modelData.alignment !== "stretch" || repeater.count < 2 || contents.panel.panelModel.lengthMode === "fit")
                    return contents.panel.itemGap;
                let sum = 0;
                for (let i = 0; i < repeater.count; ++i) {
                    const item = repeater.itemAt(i);
                    if (item)
                        sum += contents.panel.vertical ? item.implicitHeight : item.implicitWidth;
                }
                return Math.max(contents.panel.itemGap, (available - sum) / (repeater.count - 1));
            }
            readonly property real usedExtent: contents.panel.vertical ? verticalItems.implicitHeight : horizontalItems.implicitWidth
            readonly property real preferredExtent: {
                const items = contents.panel.vertical ? verticalRepeater : horizontalRepeater
                let total = usedExtent
                for (let i = 0; i < items.count; ++i)
                    total += (items.itemAt(i) as PanelElement)?.extraLength || 0
                return total
            }
            onPreferredExtentChanged: contents.remeasure()
            Component.onCompleted: contents.remeasure()
            readonly property real inset: contents.panel.panelModel.style.distributed ? 8 : 0
            readonly property real length: contents.panel.vertical ? contents.height : contents.width
            readonly property real baseStart: length * modelData.start / 10000 + inset
            readonly property real baseEnd: length * modelData.end / 10000 - inset
            readonly property real placedStart: baseStart + (contents.panel.vertical ? verticalItems.y : horizontalItems.x)
            readonly property var bounds: Presentation.regionBounds(modelData, length, inset, contents.panel.itemGap,
                                                                   contents.panel.panelModel.elements, regionRepeater, contents.panel.panelThickness)
            z: modelData.id === "center" ? 1 : 0
            x: contents.panel.vertical ? 0 : bounds.start
            y: contents.panel.vertical ? bounds.start : 0
            width: contents.panel.vertical ? contents.width : Math.max(1, bounds.end - bounds.start)
            height: contents.panel.vertical ? Math.max(1, bounds.end - bounds.start) : contents.height
            clip: true

            Row {
                id: horizontalItems
                visible: !contents.panel.vertical
                spacing: regionItem.gap(horizontalRepeater, regionItem.width)
                anchors.verticalCenter: parent.verticalCenter
                x: Presentation.regionOffset(regionItem.modelData, regionItem.width, width,
                                             contents.x + regionItem.x, contents.parent.width)
                Repeater {
                    id: horizontalRepeater
                    model: !contents.panel.vertical ? contents.regionElements(regionItem.modelData.id) : []
                    delegate: PanelElement {
                        panel: contents.panel
                        regionAlignment: regionItem.modelData.alignment
                        regionSpacing: horizontalItems.spacing
                        vertical: false
                        siblingCount: horizontalRepeater.count
                        regionLength: regionItem.width
                        budget: regionItem.flexibleSpace(horizontalRepeater, regionItem.width, isTray)
                    }
                }
            }

            Column {
                id: verticalItems
                visible: contents.panel.vertical
                spacing: regionItem.gap(verticalRepeater, regionItem.height)
                anchors.horizontalCenter: parent.horizontalCenter
                y: Presentation.regionOffset(regionItem.modelData, regionItem.height, height,
                                             contents.y + regionItem.y, contents.parent.height)
                Repeater {
                    id: verticalRepeater
                    model: contents.panel.vertical ? contents.regionElements(regionItem.modelData.id) : []
                    delegate: PanelElement {
                        panel: contents.panel
                        regionAlignment: regionItem.modelData.alignment
                        regionSpacing: verticalItems.spacing
                        vertical: true
                        siblingCount: verticalRepeater.count
                        regionLength: regionItem.height
                        budget: regionItem.flexibleSpace(verticalRepeater, regionItem.height, isTray)
                    }
                }
            }
        }
    }
}
