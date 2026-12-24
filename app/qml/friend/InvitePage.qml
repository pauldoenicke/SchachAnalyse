// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Layouts

// The host passes on the invitation and takes the answer, for the first game and after an interruption.
ScrollPage {
    id: root

    // The room has a game, so the friend only has to come back.
    property bool returns: false
    readonly property bool connecting: FriendGame.state === FriendGame.Connecting
                                       || (returns && !FriendGame.outgoing && !FriendGame.problem)

    signal leaveRequested

    title: returns ? qsTr("Neu verbinden") : qsTr("Dein Raum ist offen")

    HintText {
        visible: root.returns
        text: qsTr("Oft findet %1 von selbst zurück. Wenn nicht, braucht ihr eine neue Einladung und eine neue Antwort.").arg(FriendGame.friendName)
    }
    HintText {
        warns: true
        text: FriendGame.problem
    }
    AppText {
        Layout.fillWidth: true
        visible: root.connecting
        text: qsTr("Die Apps suchen einen Weg zueinander. Das dauert höchstens eine Minute.")
        Accessible.role: Accessible.AlertMessage
        Accessible.name: text
    }

    StepRow {
        visible: !root.connecting && !FriendGame.problem
        number: 1
        text: qsTr("Kopiere die Einladung und schicke sie deinem Freund, zum Beispiel mit einem Messenger.")

        PassOnText {
            Layout.fillWidth: true
            label: qsTr("Einladung")
            action: qsTr("Einladung kopieren")
        }
    }
    StepRow {
        visible: !root.connecting && !FriendGame.problem
        number: 2
        text: qsTr("Dein Freund öffnet in SchachAnalyse „Mit Freund“, fügt sie ein und schickt dir seine Antwort.")
    }
    StepRow {
        visible: !root.connecting && !FriendGame.problem
        number: 3
        text: qsTr("Füge seine Antwort hier ein. Dann verbinden sich eure Apps von selbst.")

        FriendText {
            Layout.fillWidth: true
            label: qsTr("Nachricht mit der Antwort hier einfügen")
            primary: false
        }
    }

    HintText {
        visible: !root.returns
        text: (FriendGame.fairPlayChecks ? qsTr("Bedenkzeit: %1. Mit Fair-Play-Prüfungen.") : qsTr("Bedenkzeit: %1. Ohne Fair-Play-Prüfungen."))
            .arg(FriendGame.timeControl)
    }
    HintText { text: qsTr("Einladung und Antwort enthalten die Internetadressen eurer Geräte. Schicke sie nur deinem Freund.") }
    AppButton {
        Layout.fillWidth: true
        primary: FriendGame.problem
        text: qsTr("Neue Einladung erstellen")
        onClicked: FriendGame.renewInvitation()
    }
    AppButton {
        Layout.fillWidth: true
        visible: !root.returns
        text: qsTr("Raum schließen")
        onClicked: root.leaveRequested()
    }
}
