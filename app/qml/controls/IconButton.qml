// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Controls.Basic

// Button without visible text. The text is its tooltip and its name for screen readers.
AppButton {
    id: control

    implicitWidth: Theme.touchSize
    padding: 0
    horizontalPadding: 0
    ToolTip.visible: hovered
    ToolTip.delay: 600
    ToolTip.text: text

    contentItem: Item {
        Icon {
            anchors.centerIn: parent
            icon: control.icon.source
            color: control.ink
        }
    }
}
