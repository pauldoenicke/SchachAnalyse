// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// Name and shortcut of a command
MenuItem {
    id: item

    required property Command command

    action: command
    visible: command.available
    height: visible ? implicitHeight : 0
    implicitHeight: Math.max(32, label.implicitHeight + 8)
    implicitWidth: label.implicitWidth + shortcut.implicitWidth + 24 + leftPadding + rightPadding
    leftPadding: 10
    rightPadding: 10
    opacity: enabled ? 1 : 0.45
    indicator: null

    contentItem: RowLayout {
        spacing: 24

        AppText {
            id: label

            Layout.fillWidth: true
            text: item.checked ? qsTr("%1 beenden").arg(item.text) : item.text
            font.pixelSize: Theme.px(14)
            wrapMode: Text.NoWrap
        }
        AppText {
            id: shortcut

            text: KeyNames.text(item.command.keys)
            color: Theme.dim
            font.pixelSize: Theme.px(14)
            wrapMode: Text.NoWrap
        }
    }
    background: Rectangle {
        radius: 5
        color: item.highlighted ? Theme.raised : "transparent"
    }
}
