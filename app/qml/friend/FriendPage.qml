// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick

// Everything about a game against a friend, from the lobby to the end of the game. The board belongs to the window.
Item {
    id: root

    required property Commands commands
    property bool canGoBack: false
    property bool controlsAtBottom: false
    property bool drawingMode: false
    property alias drawingColor: play.drawingColor
    // Margin around what is next to the board. The other pages have their own.
    property real inset: 16

    // The player wants to see invitation or answer, although there is a game.
    property bool reconnecting: false
    // The player wants to present the game on the board instead of playing.
    property bool presenting: false
    readonly property bool hasGame: [FriendGame.Playing, FriendGame.Over].includes(FriendGame.state)
    // The board is part of the view. Everything else needs the space for texts and the keyboard.
    readonly property bool showsBoard: hasGame && !reconnecting
    // There is a field for an invitation or an answer, and next to it what is wrong with it.
    readonly property bool takesText: FriendGame.state === FriendGame.Lobby
        || (connect.visible && FriendGame.steps.some(step => step.kind === RoomStep.Enter))
    // What the page next to the board needs at least
    readonly property real smallestHeight: play.smallestHeight

    signal back
    signal leaveRequested


    Connections {
        target: FriendGame

        function onChanged() {
            if (!root.hasGame || !FriendGame.canReconnect)
                root.reconnecting = false;
            if (FriendGame.state !== FriendGame.Lobby)
                root.presenting = false;
        }
    }

    LobbyPage {
        anchors.fill: parent
        visible: FriendGame.state === FriendGame.Lobby && !root.presenting
        canGoBack: root.canGoBack
        commands: root.commands
        onBack: root.back()
    }
    PresentPage {
        anchors.fill: parent
        visible: FriendGame.state === FriendGame.Lobby && root.presenting
        canGoBack: true
        backText: qsTr("Zurück zur Analyse")
        onBack: {
            root.presenting = false;
            root.back();
        }
    }
    ConnectPage {
        id: connect

        anchors.fill: parent
        visible: [FriendGame.Inviting, FriendGame.Connecting, FriendGame.Answering, FriendGame.Returning].includes(FriendGame.state) || root.reconnecting
        returns: root.reconnecting || FriendGame.state === FriendGame.Returning
        canGoBack: root.reconnecting || (root.canGoBack && FriendGame.state !== FriendGame.Returning)
        backText: root.reconnecting ? qsTr("Zurück zur Partie") : qsTr("Zurück zum Brett")
        onBack: root.back()
        onLeaveRequested: root.leaveRequested()
    }
    JoinPage {
        anchors.fill: parent
        visible: FriendGame.state === FriendGame.Invited
        canGoBack: root.canGoBack
        onBack: root.back()
        onLeaveRequested: root.leaveRequested()
    }
    NoticePage {
        anchors.fill: parent
        visible: FriendGame.state === FriendGame.Waiting
        canGoBack: root.canGoBack
        title: FriendGame.retrying ? qsTr("Einen Moment noch") : qsTr("Ihr seid verbunden")
        text: FriendGame.retrying ? qsTr("Der Raum hält deinen alten Platz noch für besetzt. Die App versucht es von selbst weiter, höchstens 20 Sekunden lang.")
            : FriendGame.presentationRoom && Presentation.active ? qsTr("Die Präsentation läuft in der Analyse.")
            : FriendGame.presentationRoom && FriendGame.host ? qsTr("Dein Freund sieht sich gerade an, was du präsentierst. Sobald er beitritt, beginnt die Präsentation.")
            : FriendGame.presentationRoom ? qsTr("Gleich kommt die Partie auf dein Brett.")
            : FriendGame.host ? qsTr("Dein Freund sieht sich gerade den Raum an. Sobald er beitritt, beginnt die Partie.")
            : FriendGame.friendPresent ? qsTr("Du bist im Raum von %1. Die nächste Partie beginnt, sobald ihr beide wollt.").arg(FriendGame.friendName)
            : qsTr("Du bist im Raum. Die Partie beginnt, sobald dein Freund bereit ist.")
        action: FriendGame.presentationRoom ? "" : !FriendGame.host && FriendGame.friendPresent ? FriendGame.wantsRematch ? qsTr("Warte auf deinen Freund …") : qsTr("Partie beginnen") : ""
        otherAction: FriendGame.presentationRoom ? qsTr("Präsentation verlassen") : FriendGame.host ? qsTr("Raum schließen") : qsTr("Raum verlassen")
        onChosen: FriendGame.agreeToRematch()
        onOtherChosen: root.leaveRequested()
        onBack: root.back()
    }
    NoticePage {
        anchors.fill: parent
        visible: FriendGame.state === FriendGame.RoomLost
        title: qsTr("Unterbrochene Partie")
        text: qsTr("SchachAnalyse wurde während deiner Partie gegen %1 beendet. Der Raum war in dieser App, deshalb gibt es keinen Weg zurück. Beende die Partie, dann sind Analyse und andere Partien wieder frei.").arg(FriendGame.friendName)
        action: qsTr("Partie beenden")
        onChosen: FriendGame.leave()
    }
    NoticePage {
        anchors.fill: parent
        visible: FriendGame.state === FriendGame.Elsewhere
        canGoBack: root.canGoBack
        title: qsTr("Mit einem Freund spielen")
        text: qsTr("In einem anderen Fenster läuft gerade deine Partie gegen einen Freund. Bis sie zu Ende ist, sind Analyse, Coach und andere Partien auch hier gesperrt.")
        onBack: root.back()
    }
    PlayPage {
        id: play

        anchors { fill: parent; margins: root.inset }
        visible: FriendGame.state === FriendGame.Playing && !root.reconnecting
        commands: root.commands
        controlsAtBottom: root.controlsAtBottom
        drawingMode: root.drawingMode
        onReconnectRequested: root.reconnecting = true
    }
    OverPage {
        anchors { fill: parent; margins: root.inset }
        visible: FriendGame.state === FriendGame.Over && !root.reconnecting
        commands: root.commands
        onReconnectRequested: root.reconnecting = true
    }
}
