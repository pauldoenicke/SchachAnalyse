// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick

// Can be switched on and off. A check mark shows that it is on.
AppButton {
    id: control

    property bool chosen: false

    primary: chosen
    Accessible.role: Accessible.CheckBox
    Accessible.checked: chosen

    contentItem: Item {
        implicitWidth: label.implicitWidth + (mark.visible ? mark.width + 6 : 0)
        implicitHeight: label.implicitHeight

        Icon {
            id: mark

            visible: control.chosen
            size: 18
            anchors.verticalCenter: parent.verticalCenter
            icon: "qrc:/icons/controls/check.svg"
            color: control.ink
        }
        AppText {
            id: label

            anchors { right: parent.right; verticalCenter: parent.verticalCenter }
            width: parent.width - (mark.visible ? mark.width + 6 : 0)
            text: control.text
            font: control.font
            color: control.ink
        }
    }
}
