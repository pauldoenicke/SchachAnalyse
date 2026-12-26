// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Layouts

// Tells the guest what kind of room it is, before he joins.
ScrollPage {
    id: root

    signal leaveRequested

    readonly property bool presentation: FriendGame.presentationRoom

    title: presentation ? qsTr("Präsentation gefunden") : qsTr("Raum gefunden")

    AppText {
        Layout.fillWidth: true
        text: root.presentation ? qsTr("Ihr seid verbunden. Dein Freund möchte dir diese Partie präsentieren:")
                                : qsTr("Ihr seid verbunden. So will dein Freund spielen:")
    }
    AppText {
        Layout.fillWidth: true
        visible: root.presentation
        text: FriendGame.presentedPlayers
        font.pixelSize: Theme.px(17)
        font.weight: Font.Bold
    }
    AppText {
        Layout.fillWidth: true
        visible: root.presentation
        text: FriendGame.presentedDetails
    }
    SectionHeading {
        visible: !root.presentation
        text: qsTr("Bedenkzeit")
    }
    AppText {
        Layout.fillWidth: true
        visible: !root.presentation
        text: FriendGame.timeControl
    }
    SectionHeading {
        visible: !root.presentation
        text: qsTr("Fair-Play-Prüfungen")
    }
    HintText {
        visible: !root.presentation
        text: FriendGame.fairPlayChecks ? texts.checks : texts.noChecks
    }
    NameField {
        id: name

        Layout.fillWidth: true
    }
    AppButton {
        Layout.fillWidth: true
        Layout.topMargin: 4
        primary: true
        text: qsTr("Beitreten")
        onClicked: {
            if (name.check())
                FriendGame.join();
        }
    }
    HintText {
        warns: true
        text: FriendGame.problem
    }
    HintText {
        text: root.presentation ? qsTr("Die Partie kommt danach auf dein Brett, mit der Analyse deines Freundes. Niemand spielt, und nichts wird gesperrt.")
                                : qsTr("Die Partie beginnt sofort. Bis zu ihrem Ende sind Analyse, Coach und andere Partien in allen Fenstern gesperrt.")
    }
    AppButton {
        Layout.fillWidth: true
        text: qsTr("Nicht beitreten")
        onClicked: root.leaveRequested()
    }

    CheckTexts { id: texts }
}
