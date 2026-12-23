// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Layouts

// What the coach says about the move on the board, or why he says nothing. Scrolls if the text is too long.
ScrollColumn {
    id: root

    readonly property bool ready: Coach.state === Coach.Ready

    function explanation(): string {
        switch (Coach.state) {
        case Coach.NotFinished:
            return GameAnalysis.positionCount === 1
                ? qsTr("Den Coach gibt es nur für beendete Partien. Das hier ist eine einzelne Stellung, dafür gibt es Bewertung und Varianten.")
                : qsTr("Den Coach gibt es nur für beendete Partien. Diese Partie ist noch offen, dafür gibt es Bewertung und Varianten.");
        case Coach.TriedOut:
            return qsTr("Dieser Zug kommt in der Partie nicht vor, deshalb gibt es dazu keine Erklärung. Bewertung und Varianten zeigen, was er wert ist.");
        case Coach.NoMove:
            return GameAnalysis.state === GameAnalysis.Idle
                ? qsTr("Diese Partie ist noch nicht analysiert. Nach der Analyse steht hier zu jedem Zug, was er bewirkt und was besser gewesen wäre.")
                : qsTr("Das ist der Anfang der Partie. Geh sie Zug für Zug durch, dann steht hier, was jeder Zug bewirkt.");
        case Coach.NotEvaluated:
            switch (GameAnalysis.state) {
            case GameAnalysis.Idle:
                return qsTr("Dieser Zug ist noch nicht analysiert. Nach der Analyse steht hier, was er bewirkt und was besser gewesen wäre.");
            case GameAnalysis.Running:
                return qsTr("Dieser Zug wird noch analysiert. Die Erklärung erscheint hier von selbst.");
            default:
                return qsTr("Dieser Zug ist noch nicht analysiert. Setze die Analyse fort, um die Erklärung zu sehen.");
            }
        }
        return "";
    }

    spacing: 8

    CoachText {
        Layout.fillWidth: true
        visible: root.ready
        text: Coach.comment.text
        words: visible ? Coach.comment.words : []
    }
    AppText {
        Layout.fillWidth: true
        visible: !root.ready
        text: root.explanation()
        color: Theme.dim
    }
    Connections {
        target: Coach

        function onChanged() {
            root.contentY = 0;
        }
    }
}
