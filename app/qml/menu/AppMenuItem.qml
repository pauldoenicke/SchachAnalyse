// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick

// Name and shortcut of a command
MenuLine {
    id: item

    required property Command command

    action: command
    visible: command.available
    height: visible ? implicitHeight : 0
    name: checked ? qsTr("%1 beenden").arg(KeyNames.withoutMark(text)) : KeyNames.withoutMark(text)
    hint: KeyNames.text(command.keys)
}
