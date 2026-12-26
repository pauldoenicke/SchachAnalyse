// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick

// Asks before the games that were put aside are gone for good. The answer that changes nothing comes first.
QuestionBox {
    id: root

    // Another one that is put aside while the question is open is not part of it.
    property list<string> files

    signal failed(reason: string)

    function ask() {
        files = SessionKeeper.filesAside;
        open();
    }

    title: qsTr("Aufgehobene Partien löschen?")
    text: qsTr("Alle aufgehobenen Partien werden gelöscht, auch die, die sich nicht öffnen lassen. Das lässt sich nicht rückgängig machen.")
    cancelIndex: 0
    answers: [qsTr("Behalten"), qsTr("Endgültig löschen")]
    onAnswered: index => {
        close();
        if (index === 1 && !SessionKeeper.deleteAside(files))
            failed(qsTr("Die aufgehobenen Partien ließen sich nicht alle löschen. Versuche es später noch einmal."));
    }
}
