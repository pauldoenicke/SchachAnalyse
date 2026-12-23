// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Controls.Basic

// Field for a short text
TextField {
    id: control

    implicitHeight: Math.max(Theme.touchSize, contentHeight + 16)
    leftPadding: 12
    rightPadding: 12
    color: Theme.ink
    selectionColor: Theme.accent
    selectedTextColor: Theme.accentInk
    placeholderTextColor: Theme.dim
    font.pixelSize: Theme.px(15)
    verticalAlignment: TextInput.AlignVCenter
    inputMethodHints: Qt.ImhNoPredictiveText | Qt.ImhNoAutoUppercase

    background: Rectangle {
        radius: Theme.radius
        color: Theme.window
        border.color: control.activeFocus ? Theme.focus : Theme.dim
        border.width: control.activeFocus ? 2 : 1
    }
}
