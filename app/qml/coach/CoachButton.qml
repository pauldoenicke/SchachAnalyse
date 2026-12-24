// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick

// The next step that fits what the coach says
AppButton {
    required property Commands commands
    // Shorter text for a narrow button
    property bool brief: false

    readonly property bool analyzes: GameAnalysis.state === GameAnalysis.Idle && commands.analyze.enabled
    readonly property bool returns: !analyzes && Coach.state === Coach.TriedOut

    primary: analyzes
    enabled: analyzes || returns || BestMove.kind === BestMove.Instead
    text: analyzes ? commands.analyze.text : returns ? qsTr("Zurück zur Partie") : brief ? qsTr("Besserer Zug") : qsTr("Besseren Zug zeigen")
    onClicked: {
        if (analyzes)
            commands.analyze.trigger();
        else if (returns)
            GameSession.returnToGame();
        else
            GameSession.follow(BestMove.path);
    }
}
