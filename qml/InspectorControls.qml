// SPDX-License-Identifier: MIT
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs

// Shared fields own their visual layout. Pages supply values and handle edits.
QtObject {
    component Adjustment: ColumnLayout {
        id: adjustment
        required property string caption
        required property int amount
        property int low: 0
        property int high: 36
        property string unit: " px"
        signal edited(int amount)
        Layout.fillWidth: true
        spacing: 0
        RowLayout {
            Label {
                text: adjustment.caption
                Layout.fillWidth: true
                elide: Text.ElideMiddle
                textFormat: Text.PlainText
            }
            Note {
                Layout.fillWidth: false
                text: Math.round(bar.value) + adjustment.unit
            }
        }
        LevelSlider {
            id: bar
            Layout.fillWidth: true
            Accessible.name: adjustment.caption
            from: adjustment.low
            to: adjustment.high
            value: adjustment.amount
            stepSize: 1
            snapMode: Slider.SnapAlways
            onPressedChanged: if (!pressed && value !== adjustment.amount)
                adjustment.edited(Math.round(value))
            onMoved: if (!pressed)
                adjustment.edited(Math.round(value))
        }
    }
    component Note: Label {
        Layout.fillWidth: true
        wrapMode: Text.Wrap
        color: "#b4bbc2"
        font.pixelSize: 13
        textFormat: Text.PlainText
    }
    component Section: StudioButton {
        property string caption
        property bool open: true
        Layout.fillWidth: true
        leading: true
        subtle: true
        text: (open ? "⌄    " : "›    ") + caption
        font.bold: true
        horizontalPadding: 0
        onClicked: open = !open
    }
    component NumberField: InspectorField {
        id: num
        property int low: 0
        property int high: 4096
        property int amount: 0
        property string unit: " px"
        signal edited(int v)
        StudioSpin {
            Layout.preferredWidth: 155
            from: num.low
            to: num.high
            value: num.amount
            editable: true
            textFromValue: v => String(v) + num.unit
            valueFromText: t => parseInt(t)
            onValueModified: num.edited(value)
        }
    }
    component Pick: InspectorField {
        id: pick
        property var choices: []
        property var names: choices.map(x => x ? x[0].toUpperCase() + x.slice(1) : "")
        property string choice: ""
        signal edited(string v)
        StudioCombo {
            Layout.preferredWidth: 178
            model: pick.names
            currentIndex: pick.choices.indexOf(pick.choice)
            onActivated: i => pick.edited(pick.choices[i])
        }
    }
    component Input: InspectorField {
        id: input
        property string value: ""
        signal edited(string v)
        StudioField {
            Layout.preferredWidth: 190
            selectByMouse: true
            text: input.value
            onEditingFinished: if (text !== input.value)
                input.edited(text)
        }
    }
    component Tint: InspectorField {
        id: tint
        required property color accent
        property string value: "transparent"
        signal edited(string v)
        StudioButton {
            Layout.preferredWidth: 163
            text: "      " + tint.value
            onClicked: {
                colorDialog.selectedColor = tint.value === "accent" ? tint.accent : tint.value;
                colorDialog.open();
            }
            Rectangle {
                x: 8
                y: 7
                width: 19
                height: 19
                radius: 4
                border.color: "#b4bbc2"
                color: tint.value === "accent" ? tint.accent : tint.value
            }
        }
        ColorDialog {
            id: colorDialog
            options: ColorDialog.ShowAlphaChannel
            onAccepted: tint.edited(selectedColor.toString())
        }
    }
    component Full: StudioButton {
        Layout.fillWidth: true
    }
}
