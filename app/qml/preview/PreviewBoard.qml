// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound
import QtQuick

// Small board with the position after the move that the mouse, the focus or a finger is on. Lies over the window,
// close to the move, but never on it. Only a picture: screen readers get the name of the move.
Rectangle {
    id: root

    property bool flipped: false

    readonly property Item move: MovePreview.source
    // Reads the position of every ancestor, so that the board follows when something scrolls.
    readonly property rect moveArea: {
        let x = 0;
        let y = 0;
        for (let item = move; item && item !== parent; item = item.parent) {
            x += item.x;
            y += item.y;
        }
        const margin = (move as PreviewButton)?.fingerMargin ?? 0;
        return Qt.rect(x + margin, y + margin, (move?.width ?? 0) - 2 * margin, (move?.height ?? 0) - 2 * margin);
    }
    readonly property int gap: 8
    readonly property real spaceAbove: moveArea.top - 2 * gap
    readonly property real spaceBelow: parent.height - moveArea.bottom - 2 * gap
    readonly property real spaceBeside: Math.max(moveArea.left, parent.width - moveArea.right) - 2 * gap
    // Above, because what comes next is below. On a lying phone, there is only space beside the move.
    readonly property bool above: spaceAbove >= height
    readonly property bool below: !above && spaceBelow >= height
    // Smaller if it would not fit on any side, but never too small to recognize the pieces.
    readonly property real largest: Math.max(spaceAbove, spaceBelow, spaceBeside, 8 * 20 + 2 * border.width) - 2 * border.width
    readonly property int squareSize: Math.floor(Math.min(Math.max(26, Math.min(Theme.px(26), 40)) * 8, parent.width * 0.6, parent.height * 0.6, largest) / 8)

    x: {
        const right = parent.width - width - gap;
        if (above || below)
            return Math.max(gap, Math.min(right, moveArea.x + (moveArea.width - width) / 2));
        const left = moveArea.left - gap - width;
        return left >= gap ? left : Math.min(right, moveArea.right + gap);
    }
    y: above ? moveArea.top - gap - height : below ? moveArea.bottom + gap
        : Math.max(gap, Math.min(parent.height - height - gap, moveArea.y + (moveArea.height - height) / 2))
    width: 8 * squareSize + 2 * border.width
    height: width
    visible: move !== null
    color: Theme.panel
    border.color: Theme.dim
    border.width: 2
    Accessible.ignored: true

    function columnOf(square: int): int {
        return flipped ? 7 - square % 8 : square % 8;
    }
    function rowOf(square: int): int {
        return flipped ? Math.floor(square / 8) : 7 - Math.floor(square / 8);
    }

    // Only made when it is needed for the first time.
    Loader {
        property bool used: root.visible

        x: root.border.width
        y: root.border.width
        active: false
        onUsedChanged: active = true

        sourceComponent: Item {
            Repeater {
                model: MovePreview.board

                BoardSquare {
                    id: square

                    x: root.columnOf(index) * root.squareSize
                    y: root.rowOf(index) * root.squareSize
                    width: root.squareSize
                    height: root.squareSize
                    Accessible.ignored: true

                    BoardPiece {
                        anchors.centerIn: parent
                        code: square.piece
                        width: Math.round(root.squareSize * 0.94)
                        height: width
                    }
                }
            }
        }
    }
}
