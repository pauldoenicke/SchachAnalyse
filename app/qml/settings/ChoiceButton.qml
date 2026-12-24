// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick

// One of several options that need no preview.
AppButton {
    id: control

    property bool chosen: false
    // Long words in large text need the rest of the width.
    readonly property int markSize: Math.min(Theme.px(14), 20)

    // Wraps its text instead of reaching beyond a narrow page
    implicitWidth: Math.max(Theme.touchSize, implicitContentWidth + leftPadding + rightPadding)
    width: parent ? Math.min(implicitWidth, parent.width) : implicitWidth
    // Space for the symbol on both sides, also without it, so that nothing moves when the choice changes
    horizontalPadding: markSize + 8
    primary: chosen
    Accessible.role: Accessible.RadioButton
    Accessible.checkable: true
    Accessible.checked: chosen

    // Not only the color shows the choice.
    Icon {
        anchors { right: parent.right; rightMargin: 4; verticalCenter: parent.verticalCenter }
        visible: control.chosen
        icon: "qrc:/icons/controls/check.svg"
        size: control.markSize
        color: control.ink
    }
}
