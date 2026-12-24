// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick

// Asks before the player gives up a running game. The answer that changes nothing comes first.
QuestionBox {
    id: root

    // resign, leave or quit
    property string about

    signal confirmed(about: string)

    function ask(what: string) {
        about = what;
        open();
    }

    title: about === "resign" ? qsTr("Partie aufgeben?") : about === "leave" ? qsTr("Partie verlassen?") : qsTr("Während der Partie schließen?")
    text: {
        if (!FriendGame.counts) {
            return about === "resign" ? qsTr("Ihr habt noch nicht beide gezogen, deshalb endet die Partie ohne Ergebnis.")
                : about === "leave" ? qsTr("Ihr habt noch nicht beide gezogen, deshalb endet die Partie ohne Ergebnis. Du kannst danach nicht zurückkommen.")
                : FriendGame.host ? qsTr("Ihr habt noch nicht beide gezogen, deshalb endet die Partie gegen %1 ohne Ergebnis. Dein Raum wird geschlossen.").arg(FriendGame.friendName)
                : qsTr("Ihr habt noch nicht beide gezogen, deshalb endet die Partie gegen %1 ohne Ergebnis. Du verlässt den Raum.").arg(FriendGame.friendName);
        }
        if (about === "resign")
            return qsTr("Damit gewinnt %1. Das lässt sich nicht zurücknehmen.").arg(FriendGame.friendName);
        if (about === "leave")
            return qsTr("Du kannst danach nicht zurückkommen. Für %1 zählt die Partie als aufgegeben. Dafür sind Analyse und andere Partien wieder frei.").arg(FriendGame.friendName);
        return FriendGame.host
            ? qsTr("Du gibst die Partie gegen %1 damit auf, und dein Raum wird geschlossen.").arg(FriendGame.friendName)
            : qsTr("Du gibst die Partie gegen %1 damit auf und verlässt den Raum.").arg(FriendGame.friendName);
    }
    cancelIndex: 0
    answers: [
        qsTr("Weiterspielen"),
        about === "resign" ? qsTr("Aufgeben") : about === "leave" ? qsTr("Partie verlassen")
            : FriendGame.counts ? qsTr("Aufgeben und schließen") : qsTr("Partie beenden und schließen")
    ]
    onAnswered: index => {
        close();
        if (index === 1)
            confirmed(about);
    }

    Connections {
        target: FriendGame

        // It was about a game that is over now.
        function onChanged() {
            if (!FriendGame.playing)
                root.close();
        }
    }
}
