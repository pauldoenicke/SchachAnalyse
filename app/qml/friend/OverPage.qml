// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts

// After the game: how it ended, what to do now, and what the fair play checks have shown.
ScrollColumn {
    id: root

    required property Commands commands

    signal reconnectRequested

    AppText {
        Layout.fillWidth: true
        text: FriendGame.resultText
        font.pixelSize: Theme.px(20)
        font.weight: Font.ExtraBold
        Accessible.role: Accessible.Heading
        Accessible.name: text
    }
    AppText {
        Layout.fillWidth: true
        text: FriendGame.endText
        Accessible.role: Accessible.AlertMessage
        Accessible.name: text
    }
    HintText { text: FriendGame.problem }
    HintText {
        warns: true
        text: FriendGame.keepProblem
    }
    PresentationBar {
        Layout.fillWidth: true
        commands: root.commands
    }
    AppButton {
        Layout.fillWidth: true
        visible: FriendGame.hasMoves
        primary: !together.visible
        text: qsTr("Partie analysieren")
        onClicked: FriendGame.openInAnalysis()
    }
    AppButton {
        id: together

        Layout.fillWidth: true
        visible: Presentation.canStart
        primary: true
        action: root.commands.presentTogether
    }
    HintText {
        visible: together.visible
        text: qsTr("%1 ist noch im Raum. Schaut euch das Spiel zusammen an: Eine Person führt, die andere sieht dasselbe Brett.").arg(FriendGame.friendName)
    }
    HintText {
        visible: FriendGame.friendWantsRematch && !FriendGame.wantsRematch
        text: qsTr("%1 möchte eine Revanche.").arg(FriendGame.friendName)
        color: Theme.ink
    }
    AppButton {
        Layout.fillWidth: true
        visible: FriendGame.friendPresent
        action: root.commands.rematch
    }
    HintText {
        visible: FriendGame.roomOpen && !FriendGame.friendPresent
        text: qsTr("%1 ist gerade nicht im Raum.").arg(FriendGame.friendName)
    }
    AppButton {
        Layout.fillWidth: true
        visible: FriendGame.canReconnect
        text: FriendGame.host ? qsTr("Neu einladen …") : qsTr("Neu verbinden …")
        onClicked: root.reconnectRequested()
    }
    AppButton {
        Layout.fillWidth: true
        // Later the board may show something else.
        visible: GameSession.live && GameSession.modified && root.commands.save.enabled
        action: root.commands.save
    }
    AppButton {
        Layout.fillWidth: true
        action: root.commands.leaveRoom
    }
    HintText {
        visible: FriendGame.keptAs
        text: qsTr("Automatisch gesichert als „%1“. Du findest die Partie unter „Zuletzt geöffnet“.").arg(FriendGame.keptAs)
        wrapMode: Text.Wrap
    }

    SectionHeading {
        visible: report.visible || unchecked.visible
        text: qsTr("Fair-Play-Prüfungen")
    }
    HintText {
        id: report

        visible: FriendGame.fairPlayReported
        text: FriendGame.fairPlayHints.length === 0
            ? qsTr("Alles stimmte überein: Züge, Uhren und die Sperre der Analyse. Beide Apps waren die ganze Zeit im Vordergrund.")
            : qsTr("Das ist den Apps aufgefallen. Dafür gibt es viele harmlose Gründe, zum Beispiel einen Anruf oder eine langsame Verbindung.")
    }
    Repeater {
        model: FriendGame.fairPlayHints

        AppText {
            required property string modelData

            Layout.fillWidth: true
            text: modelData
            font.pixelSize: Theme.px(14)
        }
    }
    HintText {
        id: unchecked

        visible: !FriendGame.fairPlayReported && !FriendGame.fairPlayChecks
        text: qsTr("In diesem Raum waren die Prüfungen ausgeschaltet.")
    }
}
