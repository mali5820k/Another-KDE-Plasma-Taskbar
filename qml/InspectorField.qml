// SPDX-License-Identifier: MIT
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

RowLayout {
    property string caption
    Layout.fillWidth: true
    spacing: 6
    Label {
        text: parent.caption
        Layout.fillWidth: true
        wrapMode: Text.Wrap
        Layout.minimumWidth: 68
    }
}
