// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Layouts

// Says what the arrow on the board means, next to a small one that looks the same.
RowLayout {
    spacing: 6

    Item {
        implicitWidth: arrow.squareSize * 1.75
        implicitHeight: arrow.squareSize
        Accessible.ignored: true

        BoardArrow {
            id: arrow

            readonly property bool instead: BestMove.kind === BestMove.Instead

            // From a8 to c8, it begins a bit to the right of the middle of a8.
            x: -squareSize * 0.75
            outline: GameSession.drawing.shape(56, 58, 0).outline
            color: instead ? Theme.bestMoveLine : Theme.bestMove
            line: instead ? Theme.bestMove : Theme.bestMoveLine
            opacity: 1
            squareSize: Math.min(Theme.px(16), 24)
        }
    }
    CoachText {
        Layout.fillWidth: true
        pixelSize: Theme.px(14)
        text: BestMove.text
        words: BestMove.words
    }
}
