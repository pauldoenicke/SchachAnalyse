// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick

// The board between the rows of both players, as large as the given space allows.
Item {
    id: root

    property alias flipped: board.flipped
    property alias drawingMode: board.drawingMode
    property alias drawingColor: board.drawingColor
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
    // Multiple of eight, so that all squares have the same size
    readonly property int boardSize: Math.max(0, Math.floor(Math.min(width, height - 2 * rowHeight) / 8) * 8)

    implicitHeight: boardSize + 2 * rowHeight

    Column {
        anchors.horizontalCenter: parent.horizontalCenter
        // Large text needs more space than a small board offers.
        width: Math.min(root.width, Math.max(root.boardSize, Theme.px(280)))

        PlayerRow {
            width: parent.width
            height: root.rowHeight
            compact: root.compact
            dense: root.dense
            white: root.flipped
            player: white ? GameSession.white : GameSession.black
        }
        Board {
            id: board

            anchors.horizontalCenter: parent.horizontalCenter
            width: root.boardSize
            height: width
            z: 1
        }
        PlayerRow {
            width: parent.width
            height: root.rowHeight
            compact: root.compact
            dense: root.dense
            white: !root.flipped
            player: white ? GameSession.white : GameSession.black
        }
    }
}
