// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick

// Message that stays until the user closes it.
Rectangle {
    id: root

    property alias text: message.text

    signal dismissed

    implicitHeight: Math.max(message.implicitHeight + 20, close.implicitHeight)
    radius: Theme.radius
    color: Theme.raised
    border.color: Theme.warning

    // Scrolls if there is less space than the message needs.
    Flickable {
        anchors { left: parent.left; right: close.left; verticalCenter: parent.verticalCenter; leftMargin: 12 }
        height: Math.min(message.implicitHeight, parent.height - 12)
        contentHeight: message.implicitHeight
        boundsBehavior: Flickable.StopAtBounds
        clip: true

        AppText {
            id: message

            width: parent.width
            font.pixelSize: Theme.px(14)
            Accessible.role: Accessible.AlertMessage
            Accessible.name: text
        }
    }
    IconButton {
        id: close

        anchors { right: parent.right; top: parent.top }
        text: qsTr("Meldung schließen")
        icon.source: "qrc:/icons/controls/close.svg"
        background: null
        onClicked: root.dismissed()
    }
}
