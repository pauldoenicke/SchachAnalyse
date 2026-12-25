// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Layouts

// Opens a room in which the finished game on the board is presented to a friend. Nobody plays there.
ScrollPage {
    id: root

    title: qsTr("Partie präsentieren")

    Connections {
        target: FriendGame
        enabled: root.visible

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
    AppText {
        Layout.fillWidth: true
        text: qsTr("Dein Freund bekommt eine Einladung. Danach sieht er in seiner App dein Brett und dieselbe Analyse, und ihr könnt die Steuerung tauschen.")
    }
    SectionHeading { text: qsTr("Partie") }
    AppText {
        Layout.fillWidth: true
        text: FriendGame.presentProblem ? "" : qsTr("%1 – %2").arg(GameSession.white.name || qsTr("Unbekannt")).arg(GameSession.black.name || qsTr("Unbekannt"))
        visible: text
        font.weight: Font.Bold
    }
    HintText {
        warns: true
        text: FriendGame.presentProblem
    }
    NameField {
        id: name

        Layout.fillWidth: true
    }
    AppButton {
        Layout.fillWidth: true
        Layout.topMargin: 4
        primary: true
        enabled: !FriendGame.presentProblem
        text: qsTr("Einladung erstellen")
        onClicked: {
            if (name.check())
                FriendGame.present();
        }
    }
    AppButton {
        Layout.fillWidth: true
        text: qsTr("Abbrechen")
        onClicked: root.back()
    }
}
