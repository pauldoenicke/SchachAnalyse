// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Controls.Basic

ProgressBar {
    id: control

    implicitHeight: 8

    background: Rectangle {
        radius: height / 2
        color: Theme.raised
        border.color: Theme.dim
    }
    contentItem: Item {
        Rectangle {
            width: Math.max(height, control.visualPosition * parent.width)
            height: parent.height
            radius: height / 2
            color: Theme.accentLine
        }
    }
}
