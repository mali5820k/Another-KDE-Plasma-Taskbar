// SPDX-License-Identifier: MIT
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    id: calendar
    required property var colors
    objectName: "calendarView"
    color: "transparent"
    border.color: "transparent"
    radius: 14
    property var header: ({})
    readonly property real extraHeight: (header.title ? customHeading.implicitHeight + 8 : Math.max(0, heading.implicitHeight - 32))
    readonly property string period: month.toLocaleDateString(Qt.locale(), "MMMM yyyy")
    property date today: new Date()
    property date month: today
    readonly property int firstDay: Qt.locale().firstDayOfWeek % 7
    readonly property int offset: (new Date(month.getFullYear(), month.getMonth(), 1).getDay() - firstDay + 7) % 7
    readonly property int days: new Date(month.getFullYear(), month.getMonth() + 1, 0).getDate()
    function reset() {
        today = new Date();
        month = today;
    }
    function shift(by) {
        const target = new Date(month.getFullYear(), month.getMonth() + by, 1, 12);
        if (target.getFullYear() >= 100 && target.getFullYear() <= 9999) month = target;
    }
    palette.text: calendar.colors.text
    palette.windowText: calendar.colors.text
    palette.highlight: calendar.colors.primary
    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 16
        spacing: 8
        PopoverHeader {
            visible: showTitle && !!calendar.header.title
            ink: calendar.colors.text
            settings: calendar.header
            defaultAlign: "center"
            title: calendar.period
            id: customHeading
        }
        component StepButton: StudioButton {
            required property int months
            Layout.preferredWidth: 30
            horizontalPadding: 0
            font.pixelSize: 21
            subtle: true
            enabled: calendar.month.getFullYear() * 12 + calendar.month.getMonth() + months >= 1200 &&
                     calendar.month.getFullYear() * 12 + calendar.month.getMonth() + months < 120000
            onClicked: calendar.shift(months)
        }
        RowLayout {
            spacing: 2
            StepButton { objectName: "previousYear"; text: "«"; hint: "Previous year"; months: -12 }
            StepButton { objectName: "previousMonth"; text: "‹"; hint: "Previous month"; months: -1 }
            PopoverHeader {
                id: heading
                ink: calendar.colors.text
                settings: calendar.header.title || calendar.header.showTitle === false ? {} : calendar.header
                defaultAlign: "center"
                title: calendar.period
                titleSize: 16
            }
            StepButton { objectName: "nextMonth"; text: "›"; hint: "Next month"; months: 1 }
            StepButton { objectName: "nextYear"; text: "»"; hint: "Next year"; months: 12 }
        }
        GridLayout {
            columns: 7
            uniformCellWidths: true
            Layout.fillWidth: true
            Layout.fillHeight: true
            columnSpacing: 2
            rowSpacing: 2
            Repeater {
                model: 7
                Label {
                    required property int index
                    Layout.fillWidth: true
                    horizontalAlignment: Text.AlignHCenter
                    color: calendar.colors.muted
                    text: Qt.locale().standaloneDayName((calendar.firstDay + index) % 7, Locale.ShortFormat)
                }
            }
            Repeater {
                model: calendar.days + calendar.offset > 35 ? 42 : 35
                Rectangle {
                    required property int index
                    readonly property date day: new Date(calendar.month.getFullYear(), calendar.month.getMonth(), index - calendar.offset + 1, 12)
                    readonly property bool current: day.getMonth() === calendar.month.getMonth()
                    readonly property bool selected: current && day.toDateString() === calendar.today.toDateString()
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    radius: 10
                    color: selected ? calendar.colors.primary : "transparent"
                    Label {
                        anchors.centerIn: parent
                        text: parent.day.getDate()
                        font.pixelSize: 15
                        font.bold: parent.selected
                        color: parent.selected ? calendar.colors.selectedText : parent.current ? calendar.colors.text : calendar.colors.muted
                    }
                }
            }
        }
        StudioButton {
            Layout.alignment: Qt.AlignHCenter
            objectName: "calendarToday"
            text: "Today  ·  " + calendar.today.toLocaleDateString(Qt.locale(), Locale.LongFormat)
            subtle: true
            onClicked: calendar.reset()
        }
    }
}
