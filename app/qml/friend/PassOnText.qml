// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Layouts

// The invitation or the answer for the friend, to copy it.
ColumnLayout {
    id: root

    property string action
    property string label

    spacing: 8

    Rectangle {
        Layout.fillWidth: true
        implicitHeight: Math.min(message.implicitHeight, Theme.px(96)) + 20
        radius: Theme.radius
        color: Theme.window
        border.color: Theme.line

        AppText {
            id: message

            anchors { fill: parent; margins: 10 }
            text: FriendGame.outgoing || qsTr("Einen Moment …")
            color: Theme.dim
            font.pixelSize: Theme.px(14)
            elide: Text.ElideRight
            Accessible.role: Accessible.StaticText
            Accessible.name: root.label
            Accessible.description: text
        }
    }
    AppButton {
        Layout.fillWidth: true
        primary: true
        enabled: FriendGame.outgoing
        text: copied.running ? qsTr("Kopiert") : root.action
        onClicked: {
            FriendGame.copyOutgoing();
            copied.restart();
        }

        Timer {
            id: copied

            interval: 2000
        }
    }
    HintText {
        visible: FriendGame.outgoing && FriendGame.validFor
        text: qsTr("Noch %1 gültig").arg(FriendGame.validFor)
        Accessible.role: Accessible.StaticText
    }
    HintText { text: FriendGame.notice }
}
