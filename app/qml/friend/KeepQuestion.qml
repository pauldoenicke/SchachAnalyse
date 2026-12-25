// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick

// Asked once, before the first room: does the app keep the games against friends?
QuestionBox {
    id: root

    title: qsTr("Partien automatisch sichern?")
    text: qsTr("SchachAnalyse kann jede Partie gegen einen Freund nach ihrem Ende auf diesem Gerät sichern. Du findest sie dann unter „Zuletzt geöffnet“. Unter „Mit Freund einstellen“ kannst du das jederzeit ändern.")
    answers: [qsTr("Automatisch sichern"), qsTr("Nicht sichern"), qsTr("Abbrechen")]
    onAnswered: index => {
        if (index === 2)
            FriendGame.cancelDecision();
        else
            FriendGame.decide(index === 0);
    }

    Connections {
        target: FriendGame

        function onChanged() {
            if (FriendGame.decisionNeeded)
                root.open();
            else
                root.close();
        }
    }
}
