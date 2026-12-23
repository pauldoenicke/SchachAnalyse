// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick

// The next step that fits what the coach says. Always there, so that nothing moves from one move to the next.
AppButton {
    required property Commands commands

    readonly property bool analyzes: GameAnalysis.state === GameAnalysis.Idle && commands.analyze.enabled
    readonly property bool returns: !analyzes && Coach.state === Coach.TriedOut

    primary: analyzes
    enabled: analyzes || returns || Coach.comment.betterNode >= 0
    text: analyzes ? commands.analyze.text : returns ? qsTr("Zurück zur Partie") : qsTr("Besseren Zug zeigen")
    onClicked: {
        if (analyzes)
            commands.analyze.trigger();
        else if (returns)
            GameSession.returnToGame();
        else
            GameSession.follow(Coach.comment.betterPath);
    }
}
