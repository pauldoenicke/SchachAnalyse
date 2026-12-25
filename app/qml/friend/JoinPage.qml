// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Layouts

// Tells the guest what kind of room it is, before he joins.
ScrollPage {
    id: root

    signal leaveRequested

    title: qsTr("Raum gefunden")

    AppText {
        Layout.fillWidth: true
        text: qsTr("Ihr seid verbunden. So will dein Freund spielen:")
    }
    SectionHeading { text: qsTr("Bedenkzeit") }
    AppText {
        Layout.fillWidth: true
        text: FriendGame.timeControl
    }
    SectionHeading { text: qsTr("Fair-Play-Prüfungen") }
    HintText { text: FriendGame.fairPlayChecks ? texts.checks : texts.noChecks }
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
    HintText { text: qsTr("Die Partie beginnt sofort. Bis zu ihrem Ende sind Analyse, Coach und andere Partien in allen Fenstern gesperrt.") }
    AppButton {
        Layout.fillWidth: true
        text: qsTr("Nicht beitreten")
        onClicked: root.leaveRequested()
    }

    CheckTexts { id: texts }
}
