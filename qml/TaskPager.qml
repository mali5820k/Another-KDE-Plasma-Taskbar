// SPDX-License-Identifier: MIT
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import "Presentation.js" as Presentation

// Measure before creating delegates. Only the current row owns hover targets.
Item {
    id: pager
    required property var tasks
    required property var options
    required property bool vertical
    required property int thickness
    required property real available
    readonly property int spacing: Presentation.taskSpacing(options, thickness)
    // Reserve both outer edges even when no task is active. Focusing a
    // different window must never move the row or change the current page.
    readonly property int edgeSpace: tasks.length ? 2 * Presentation.taskHighlightOutset(spacing) : 0
    readonly property var rows: Presentation.taskRows(tasks, options, thickness, vertical, Math.max(1, available - edgeSpace))
    readonly property int pageCount: rows.starts.length - 1
    property int page: 0
    onPageCountChanged: if (page >= pageCount) page = Math.max(0, pageCount - 1)
    readonly property int first: rows.starts[page] ?? 0
    readonly property var entries: pageCount <= 1 ? tasks : tasks.slice(first, rows.starts[page + 1])
    // Individual icon overrides change the minimum width of labeled buttons.
    // Share only the remaining pixels, so a large icon cannot push the row over.
    readonly property real spare: {
        const minimum = rows.widths.slice(first, first + entries.length).reduce((sum, width) => sum + width, 0)
        return Math.max(0, rows.room - minimum - (entries.length - 1) * spacing) / Math.max(1, entries.length)
    }
    function labelBudget(index) {
        return (rows.widths[first + index] || 0) + spare
    }
    signal navigating()
    visible: pageCount > 1
    width: vertical ? thickness - 4 : rows.control
    height: vertical ? rows.control : thickness - 4
    z: 3
    Repeater {
        model: pager.visible ? 2 : 0
        delegate: ToolButton {
            id: arrow
            required property int index
            readonly property int step: index === 0 ? -1 : 1
            objectName: index === 0 ? "previousTaskRow" : "nextTaskRow"
            padding: 0
            width: pager.vertical ? pager.width / 2 : pager.width
            height: pager.vertical ? pager.height : pager.height / 2
            x: pager.vertical ? index * width : 0
            y: pager.vertical ? 0 : index * height
            enabled: pager.page + step >= 0 && pager.page + step < pager.pageCount
            Accessible.name: (index === 0 ? "Previous" : "Next") + (pager.vertical ? " column" : " row")
                             + " of apps, " + (pager.page + 1) + " of " + pager.pageCount
            background: Rectangle {
                radius: 4
                color: arrow.down ? "#44ffffff" : arrow.hovered ? "#24ffffff" : "transparent"
            }
            contentItem: Item {
                Repeater {
                    model: 2
                    Rectangle {
                        required property int index
                        width: 7
                        height: 2
                        radius: 1
                        color: arrow.enabled ? "#edf2f4" : "#55edf2f4"
                        anchors.centerIn: parent
                        anchors.horizontalCenterOffset: pager.vertical ? 0 : index ? 2 : -2
                        anchors.verticalCenterOffset: pager.vertical ? (index ? 2 : -2) : 0
                        rotation: (index ? -1 : 1) * arrow.step * 45 + (pager.vertical ? -90 : 0)
                    }
                }
            }
            onClicked: {
                pager.navigating()
                pager.page += step
            }
        }
    }
}
