// SPDX-License-Identifier: GPL-3.0-or-later
pragma Singleton
import QtQuick

// Name and symbol of every class. Together with Theme.moveClasses, this is the only place that defines them.
QtObject {
    // In the order of MoveEvaluation.Class
    readonly property list<string> names: [qsTr("Theorie"), qsTr("Brillant"), qsTr("Großartig"), qsTr("Bester Zug"),
        qsTr("Exzellent"), qsTr("Gut"), qsTr("Ungenauigkeit"), qsTr("Fehler"), qsTr("Verpasst"), qsTr("Patzer")]
    readonly property list<string> files: ["book", "brilliant", "great", "best", "excellent", "good", "inaccuracy",
        "mistake", "miss", "blunder"]

    // From the best to the worst, for lists
    readonly property list<int> sorted: [MoveEvaluation.Brilliant, MoveEvaluation.Great, MoveEvaluation.Best,
        MoveEvaluation.Excellent, MoveEvaluation.Good, MoveEvaluation.Theory, MoveEvaluation.Inaccuracy,
        MoveEvaluation.Mistake, MoveEvaluation.Miss, MoveEvaluation.Blunder]
    // Moves for which there was something clearly better
    readonly property list<int> weak: [MoveEvaluation.Inaccuracy, MoveEvaluation.Mistake, MoveEvaluation.Miss,
        MoveEvaluation.Blunder]
    // Moves that decide a game: marked in the graph, and what "next key move" looks for
    readonly property list<int> important: [MoveEvaluation.Brilliant, MoveEvaluation.Great, ...weak]
}
