// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick

// Asks what to do with moves that would be lost.
QuestionBox {
    // Without a dialog for saving, the game goes to the clipboard.
    property bool canSave: true
    property bool leaving: false

    signal saveChosen
    signal discardChosen
    signal cancelChosen

    title: leaving ? qsTr("Vor dem Beenden speichern?") : qsTr("Eigene Züge speichern?")
    text: qsTr("Deine ausprobierten Züge sind noch nicht gespeichert und gehen sonst verloren.")
    answers: [
        !canSave ? qsTr("PGN kopieren und weiter")
            : GameSession.ownsFile ? qsTr("In „%1“ speichern").arg(GameSession.fileName) : qsTr("Speichern"),
        qsTr("Verwerfen"),
        qsTr("Abbrechen")
    ]
    onAnswered: index => [saveChosen, discardChosen, cancelChosen][index]()
}
