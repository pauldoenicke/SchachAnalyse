// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick

// Message that stays until the user closes it.
Rectangle {
    id: root

    property alias text: message.text
    // Of a button that does something about it. Empty for none
    property alias action: action.text

    signal dismissed
    signal acted

    implicitHeight: Math.max(message.implicitHeight + 20, close.implicitHeight) + (action.visible ? action.height + 10 : 0)
    radius: Theme.radius
    color: Theme.raised
    border.color: Theme.warning

    // Scrolls if there is less space than the message needs.
    Flickable {
        readonly property real space: root.height - (action.visible ? action.height + 10 : 0)

        anchors { left: parent.left; right: close.left; leftMargin: 12 }
        y: (space - height) / 2
        height: Math.min(message.implicitHeight, space - 12)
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
    AppButton {
        id: action

        anchors { left: parent.left; right: parent.right; bottom: parent.bottom; margins: 10 }
        visible: text
        outlined: true
        onClicked: root.acted()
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
