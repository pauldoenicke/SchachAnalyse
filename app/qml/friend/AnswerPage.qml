// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Layouts

// The guest passes on the answer to an invitation, for the first game and to come back to a running one.
ScrollPage {
    id: root

    // A game is running, so there is a way back only with another invitation from the same room.
    property bool returns: false
    readonly property bool hasAnswer: FriendGame.outgoing || !returns

    signal leaveRequested

    title: returns ? qsTr("Zurück zur Partie") : qsTr("Einladung angenommen")

    HintText {
        visible: root.returns
        text: FriendGame.state === FriendGame.Returning
            ? qsTr("Deine Partie gegen %1 läuft noch, deshalb sind Analyse, Coach und andere Partien gesperrt. Dein Platz bleibt höchstens %2 frei.")
                .arg(FriendGame.friendName).arg(FriendGame.waitsFor)
            : qsTr("Oft findet die App von selbst zurück. Wenn nicht, braucht ihr eine neue Einladung und eine neue Antwort.")
        Accessible.role: Accessible.StaticText
    }
    HintText {
        warns: true
        text: FriendGame.problem
    }

    StepRow {
        visible: !root.hasAnswer
        number: 1
        text: qsTr("Dein Freund findet in seinem Raum eine neue Einladung. Bitte ihn, sie dir zu schicken.")
    }
    StepRow {
        visible: !root.hasAnswer
        number: 2
        text: qsTr("Füge sie hier ein.")

        FriendText {
            Layout.fillWidth: true
            label: qsTr("Nachricht mit der neuen Einladung hier einfügen")
        }
    }
    StepRow {
        visible: !root.hasAnswer
        number: 3
        text: qsTr("Schicke ihm die Antwort, die du dann siehst.")
    }

    StepRow {
        visible: root.hasAnswer
        number: 1
        text: qsTr("Kopiere deine Antwort und schicke sie deinem Freund zurück.")

        PassOnText {
            Layout.fillWidth: true
            label: qsTr("Antwort")
            action: qsTr("Antwort kopieren")
        }
    }
    StepRow {
        visible: root.hasAnswer
        number: 2
        text: qsTr("Dein Freund fügt sie in seinem Raum ein. Dann verbinden sich eure Apps von selbst.")
    }
    StepRow {
        visible: root.hasAnswer && !root.returns
        number: 3
        text: qsTr("Hier siehst du dann, was für ein Raum es ist, und kannst beitreten.")
    }
    HintText { text: qsTr("Einladung und Antwort enthalten die Internetadressen eurer Geräte. Schicke sie nur deinem Freund.") }

    SectionHeading {
        visible: root.hasAnswer
        text: qsTr("Du hast eine neuere Einladung?")
    }
    FriendText {
        Layout.fillWidth: true
        visible: root.hasAnswer
        label: qsTr("Nachricht mit der Einladung hier einfügen")
        primary: false
    }
    AppButton {
        Layout.fillWidth: true
        text: root.returns ? qsTr("Partie verlassen …") : qsTr("Abbrechen")
        onClicked: root.leaveRequested()
    }
}
