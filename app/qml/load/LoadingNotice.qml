// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Layouts

// Tells that a game is being fetched from Chess.com or read from a file, whatever view is open, and stops that.
Rectangle {
    id: root

    implicitHeight: row.implicitHeight + 12
    radius: Theme.radius
    color: Theme.raised
    border.color: Theme.line

    GridLayout {
        id: row

        anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter; leftMargin: 12; rightMargin: row.columns === 1 ? 12 : 6 }
        columns: root.width < Theme.px(260) ? 1 : 2
        columnSpacing: 8
        rowSpacing: 2

        AppText {
            Layout.fillWidth: true
            text: GameLoader.waitText || GameLoader.busyText
            font.pixelSize: Theme.px(14)
            Accessible.role: Accessible.AlertMessage
            Accessible.name: text
        }
        AppButton {
            Layout.fillWidth: row.columns === 1
            text: qsTr("Abbrechen")
            onClicked: GameLoader.cancel()
        }
    }
}
