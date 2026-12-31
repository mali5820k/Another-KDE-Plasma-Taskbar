// SPDX-License-Identifier: MIT
import QtQuick
import QtQuick.Controls

Button {
    id: button
    property bool primary: false
    property string hint: ""
    property bool subtle: false
    property bool leading: false
    implicitHeight: 32
    horizontalPadding: 12
    font.pixelSize: 14
    opacity: enabled ? 1 : .58
    Accessible.name: text.length <= 1 && hint ? hint : text
    ToolTip.visible: (hovered || visualFocus) && !!hint
    ToolTip.text: hint
    ToolTip.delay: 400
    contentItem: Text {
        text: button.text
        textFormat: Text.PlainText
        font: button.font
        color: button.primary && button.enabled ? button.palette.highlightedText : button.palette.text
        horizontalAlignment: button.leading ? Text.AlignLeft : Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }
    background: Rectangle {
        radius: 8
        color: {
            const palette = button.palette;
            if (button.primary) {
                if (!button.enabled) return palette.button;
                if (button.down) return Qt.darker(palette.highlight, 1.15);
                if (button.hovered) return Qt.lighter(palette.highlight, 1.08);
                return palette.highlight;
            }
            if (button.checked || button.down) return Qt.alpha(palette.highlight, .28);
            if (button.hovered) return Qt.alpha(palette.highlight, .15);
            return button.subtle ? "transparent" : palette.button;
        }
        border.width: button.visualFocus ? 2 : button.primary || button.subtle ? 0 : 1
        border.color: button.visualFocus ? button.palette.highlight : Qt.alpha(button.palette.mid, .34)
    }
}
