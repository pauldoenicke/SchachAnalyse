// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick

// Asks before saving destroys something in the file of the game. If the file holds more than this game, replacing it
// is not even offered.
QuestionBox {
    id: root

    signal saveAsChosen
    signal overwriteChosen

    function ask(reason: string) {
        text = reason;
        open();
    }

    title: qsTr("Unter anderem Namen speichern?")
    answers: GameSession.ownsFile ? [qsTr("Unter anderem Namen speichern"), qsTr("Überschreiben"), qsTr("Abbrechen")]
                                  : [qsTr("Unter anderem Namen speichern"), qsTr("Abbrechen")]
    onAnswered: index => {
        const last = index === answers.length - 1;
        close();
        if (index === 0)
            saveAsChosen();
        else if (!last)
            overwriteChosen();
    }
}
