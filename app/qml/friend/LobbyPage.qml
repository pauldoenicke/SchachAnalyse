// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Layouts

// Begins a game against a friend: creates a room or takes an invitation.
ScrollPage {
    id: root

    required property Commands commands

    title: qsTr("Mit einem Freund spielen")

    Connections {
        target: FriendGame
        enabled: root.visible

        // The button that was pressed may be far below.
        function onChanged() {
            if (FriendGame.problem)
                root.showTop();
        }
    }
    MessageBox {
        Layout.fillWidth: true
        visible: text
        text: FriendGame.problem
        onDismissed: FriendGame.dismissProblem()
    }
    NameField {
        id: name

        Layout.fillWidth: true
    }

    SectionHeading {
        text: qsTr("Du hast eine Einladung?")
        font.pixelSize: Theme.px(17)
    }
    FriendText {
        Layout.fillWidth: true
        label: qsTr("Nachricht mit der Einladung hier einfügen")
        primary: false
    }

    SectionHeading {
        text: qsTr("Selbst einladen")
        font.pixelSize: Theme.px(17)
    }
    RoomTerms {
        id: terms

        Layout.fillWidth: true
    }
    AppButton {
        Layout.fillWidth: true
        Layout.topMargin: 4
        primary: true
        enabled: terms.valid
        text: qsTr("Raum erstellen")
        onClicked: {
            if (name.check())
                FriendGame.createRoom(terms.seconds, terms.increment, terms.color, terms.fairPlayChecks);
        }
    }
    AppButton {
        Layout.fillWidth: true
        action: root.commands.connection
    }
}
