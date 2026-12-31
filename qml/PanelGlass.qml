// SPDX-License-Identifier: MIT
pragma ComponentBehavior: Bound
import QtQuick

// Keep the theme hue and treat its alpha as the maximum opacity.
Gradient {
    id: glass
    required property color base
    required property bool verticalPanel
    orientation: verticalPanel ? Gradient.Horizontal : Gradient.Vertical
    GradientStop { position: 0; color: Qt.alpha(Qt.tint(glass.base, "#24ffffff"), glass.base.a * .84) }
    GradientStop { position: .45; color: Qt.alpha(glass.base, glass.base.a * .69) }
    GradientStop { position: 1; color: Qt.alpha(Qt.darker(glass.base, 1.16), glass.base.a * .89) }
}
