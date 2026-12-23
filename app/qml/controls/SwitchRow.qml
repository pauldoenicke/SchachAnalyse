// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Controls.Basic

// Setting that is on or off, with its name on the left.
Switch {
    id: control

    implicitHeight: Math.max(Theme.touchSize, label.implicitHeight)
    padding: 0
    font.pixelSize: Theme.px(15)
    font.weight: Font.DemiBold

    contentItem: AppText {
        id: label

        text: control.text
        font: control.font
        rightPadding: control.indicator.width + 12
        verticalAlignment: Text.AlignVCenter
    }
    indicator: Rectangle {
        x: control.width - width
        y: (control.height - height) / 2
        width: 48
        height: 28
        radius: 14
        color: control.checked ? Theme.accent : Theme.raised
        border.color: control.checked ? Theme.accentLine : Theme.dim

        Rectangle {
            x: control.checked ? parent.width - width - 4 : 4
            anchors.verticalCenter: parent.verticalCenter
            width: 20
            height: 20
            radius: 10
            color: control.checked ? Theme.accentInk : Theme.dim
        }
        FocusRing { target: control }
    }
}
