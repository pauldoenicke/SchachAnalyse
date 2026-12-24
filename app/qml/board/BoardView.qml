// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick

// The board between the rows of both players, as large as the given space allows.
Item {
    id: root

    property alias flipped: board.flipped
    property alias drawingMode: board.drawingMode
    property alias drawingColor: board.drawingColor
    property alias showsCoach: board.showsCoach
    property alias explainsBestMove: board.explainsBestMove
    property bool compact: false
    property bool dense: false

    // Turned for a player, not by the user
    property bool turnedForPlayer: false

    function flip() {
        flipped = !flipped;
        turnedForPlayer = false;
    }
    // Puts the player whose game was opened at the lower side. Afterwards, other games start as usual again.
    function showFrom(side: int) {
        if (side !== GameLoader.UnknownSide)
            flipped = side === GameLoader.BlackSide;
        else if (turnedForPlayer)
            flipped = false;
        turnedForPlayer = side === GameLoader.BlackSide;
    }

    readonly property int rowHeight: Theme.px(dense ? 28 : compact ? 36 : 44)

    readonly property bool showsBar: AnalysisSettings.showsBar && !GameAnalysis.locked && !GameSession.live
    // On narrow windows the bar may lie above the board, if that leaves more space to the board.
    property bool barMayLie: false
    readonly property int boardBesideBar: sizeWithin(width - bar.implicitWidth - barGap, height - 2 * rowHeight)
    readonly property int boardBelowBar: sizeWithin(width, height - 2 * rowHeight - bar.implicitHeight - barGap)
    readonly property bool barLies: barMayLie && boardBelowBar > boardBesideBar
    readonly property int barGap: 6
    // Height that the bar needs if the board is as wide as the view
    readonly property int barSpace: showsBar ? bar.implicitHeight + barGap : 0
    readonly property int boardSize: !showsBar ? sizeWithin(width, height - 2 * rowHeight) : barLies ? boardBelowBar : boardBesideBar

    // Multiple of eight, so that all squares have the same size
    function sizeWithin(width: real, height: real): int {
        return Math.max(0, Math.floor(Math.min(width, height) / 8) * 8);
    }

    implicitHeight: boardSize + 2 * rowHeight + (barLies ? barSpace : 0)

    Column {
        id: column

        readonly property real barWidth: root.showsBar && !root.barLies ? bar.implicitWidth + root.barGap : 0

        anchors.horizontalCenter: parent.horizontalCenter
        // Large text needs more space than a small board offers.
        width: Math.min(root.width, Math.max(root.boardSize + barWidth, Theme.px(280)))

        PlayerRow {
            width: parent.width
            height: root.rowHeight
            compact: root.compact
            dense: root.dense
            white: root.flipped
            player: white ? GameSession.white : GameSession.black
            clock: GameSession.live ? white ? FriendGame.whiteClock : FriendGame.blackClock : undefined
        }
        Item {
            width: parent.width
            height: board.height + (root.showsBar && root.barLies ? root.barSpace : 0)
            z: 1

            EvaluationBar {
                id: bar

                visible: root.showsBar
                flipped: root.flipped
                horizontal: root.barLies
                x: root.barLies ? board.x : board.x - column.barWidth
                width: root.barLies ? board.width : implicitWidth
                height: root.barLies ? implicitHeight : board.height
            }
            Board {
                id: board

                x: (parent.width - width + column.barWidth) / 2
                y: parent.height - height
                width: root.boardSize
                height: width
            }
        }
        PlayerRow {
            width: parent.width
            height: root.rowHeight
            compact: root.compact
            dense: root.dense
            white: !root.flipped
            player: white ? GameSession.white : GameSession.black
            clock: GameSession.live ? white ? FriendGame.whiteClock : FriendGame.blackClock : undefined
        }
    }
}
