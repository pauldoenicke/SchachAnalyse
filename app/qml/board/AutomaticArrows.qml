// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound
import QtQuick

// Arrows that the app shows by itself, at most two: the best move, and what the coach explains. White with a colored
// frame means that the move should have been played instead, filled with color that it is the next one.
Item {
    id: root

    required property bool showsCoach
    // A text says what the arrow for the best move means.
    required property bool explainsBestMove
    required property real squareSize

    // Without a text, only the color would tell both meanings apart. Then there is only the next move.
    readonly property bool showsBestMove: BestMove.active && (explainsBestMove || BestMove.kind === BestMove.Continuation)

    // The better move already has its arrow, or the user does not want to see it.
    readonly property var explained: !showsCoach ? [] : Coach.comment.arrows
        .filter(arrow => arrow.kind !== CoachArrow.Better
                         && !(showsBestMove && arrow.from === BestMove.from && arrow.to === BestMove.to))
        // The answer of the opponent says more than what the piece attacks.
        .sort((a, b) => (b.kind === CoachArrow.Reply) - (a.kind === CoachArrow.Reply))
        .slice(0, showsBestMove ? 1 : 2)

    Repeater {
        model: root.explained

        BoardArrow {
            required property var modelData

            outline: GameSession.drawing.shape(modelData.from, modelData.to, 0).slimOutline
            color: Theme.coach
            line: Theme.coachLine
            opacity: 0.7
            squareSize: root.squareSize
        }
    }
    BoardArrow {
        readonly property bool instead: BestMove.kind === BestMove.Instead

        visible: root.showsBestMove
        outline: root.showsBestMove ? GameSession.drawing.shape(BestMove.from, BestMove.to, 0).outline : []
        color: instead ? Theme.bestMoveLine : Theme.bestMove
        line: instead ? Theme.bestMove : Theme.bestMoveLine
        opacity: 1
        squareSize: root.squareSize
        Accessible.role: Accessible.Graphic
        Accessible.name: qsTr("Pfeil: %1").arg(BestMove.text)
    }
}
