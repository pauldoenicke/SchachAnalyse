// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts

// What the players have to do so that their apps find each other, for the first game and after an interruption. The
// steps come from the way into the room, so this page fits every way.
ScrollPage {
    id: root

    // There is a game, so somebody only has to come back.
    property bool returns: false

    signal leaveRequested

    title: returns ? (FriendGame.host ? qsTr("Neu verbinden") : qsTr("Zurück zur Partie"))
        : FriendGame.host && FriendGame.presentationRoom ? qsTr("Deine Präsentation ist offen")
        : FriendGame.host ? qsTr("Dein Raum ist offen") : qsTr("Einladung angenommen")

    HintText {
        visible: root.returns
        text: FriendGame.state === FriendGame.Returning
            ? qsTr("Deine Partie gegen %1 läuft noch, deshalb sind Analyse, Coach und andere Partien gesperrt. Dein Platz bleibt höchstens %2 frei.")
                .arg(FriendGame.friendName).arg(FriendGame.waitsFor)
            : FriendGame.host ? qsTr("Oft findet %1 von selbst zurück. Wenn nicht, hilft das hier.").arg(FriendGame.friendName)
            : qsTr("Oft findet die App von selbst zurück. Wenn nicht, hilft das hier.")
    }
    HintText {
        visible: root.returns && FriendGame.resigning
        text: qsTr("Du hast aufgegeben. %1 erfährt es, sobald die Verbindung wieder da ist.").arg(FriendGame.friendName)
    }
    HintText {
        warns: true
        text: FriendGame.problem
    }
    AppText {
        Layout.fillWidth: true
        visible: FriendGame.steps.length === 0 && !FriendGame.problem
        text: qsTr("Die Apps suchen einen Weg zueinander. Das dauert höchstens eine Minute.")
        Accessible.role: Accessible.AlertMessage
        Accessible.name: text
    }

    Repeater {
        model: FriendGame.problem && FriendGame.canRenew ? [] : FriendGame.steps

        StepRow {
            id: step

            required property int index
            required property roomStep modelData

            number: index + 1
            text: modelData.text

            Loader {
                Layout.fillWidth: true
                active: step.modelData.kind === RoomStep.PassOn
                visible: active
                sourceComponent: PassOnText {
                    label: step.modelData.label
                    action: step.modelData.action
                }
            }
            Loader {
                Layout.fillWidth: true
                active: step.modelData.kind === RoomStep.Enter
                visible: active
                sourceComponent: FriendText {
                    label: step.modelData.label
                    primary: false
                }
            }
        }
    }

    HintText {
        visible: !root.returns && FriendGame.host && FriendGame.presentationRoom
        text: qsTr("Du präsentierst %1 (%2). Niemand spielt, und nichts wird gesperrt.").arg(FriendGame.presentedPlayers).arg(FriendGame.presentedDetails)
    }
    HintText {
        visible: !root.returns && FriendGame.host && !FriendGame.presentationRoom
        text: (FriendGame.fairPlayChecks ? qsTr("Bedenkzeit: %1. Mit Fair-Play-Prüfungen.") : qsTr("Bedenkzeit: %1. Ohne Fair-Play-Prüfungen."))
            .arg(FriendGame.timeControl)
    }
    HintText { text: FriendGame.stepsHint }
    AppButton {
        Layout.fillWidth: true
        visible: FriendGame.canRenew
        primary: FriendGame.problem
        text: qsTr("Neue Einladung erstellen")
        onClicked: FriendGame.renewInvitation()
    }
    AppButton {
        Layout.fillWidth: true
        // The host gives up a running game next to the board.
        visible: !root.returns || !FriendGame.host
        text: FriendGame.playing ? qsTr("Partie verlassen …") : root.returns ? qsTr("Raum verlassen") : FriendGame.host ? qsTr("Raum schließen") : qsTr("Abbrechen")
        onClicked: root.leaveRequested()
    }
}
