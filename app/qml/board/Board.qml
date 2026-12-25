// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound
import QtQuick

// The board with everything on it. Takes moves by click, touch, drag and keyboard, and drawings by right
// mouse button or in drawing mode.
Item {
    id: root

    property bool flipped: false
    property bool drawingMode: false
    property int drawingColor: 0
    // For EdgeSwipe: a drag here moves a piece or draws.
    readonly property bool ownsSideDrags: true
    // The text of the coach is in view, so the squares and arrows that belong to it help.
    property bool showsCoach: false
    property bool explainsBestMove: false
    // Asked for once and not by every square. While moving a piece, its possible squares matter more.
    readonly property list<int> hints: showsCoach && GameSession.board.selected < 0 ? Coach.comment.squares : []
    // Class of the last move
    readonly property int moveClass: GameAnalysis.evaluatedCount > 0
        ? GameAnalysis.moves.ofNode(GameSession.currentNode).moveClass : MoveEvaluation.Unrated
    readonly property int squareSize: Math.floor(width / 8)

    // -1 outside of the board
    function squareAt(x: real, y: real): int {
        const column = Math.floor(x / squareSize);
        const row = Math.floor(y / squareSize);
        if (column < 0 || column > 7 || row < 0 || row > 7)
            return -1;
        return flipped ? row * 8 + 7 - column : (7 - row) * 8 + column;
    }

    function columnOf(square: int): int {
        return flipped ? 7 - square % 8 : square % 8;
    }

    function rowOf(square: int): int {
        return flipped ? Math.floor(square / 8) : 7 - Math.floor(square / 8);
    }

    // The same as a click on the square
    function activate(square: int) {
        const board = GameSession.board;
        if (board.isTarget(square))
            GameSession.moveSelectedTo(square);
        else
            board.select(square === board.selected ? -1 : square);
    }

    implicitWidth: 360
    implicitHeight: width
    activeFocusOnTab: true

    Accessible.role: Accessible.Grouping
    Accessible.name: qsTr("Schachbrett")
    Accessible.description: qsTr("Mit den Pfeiltasten ein Feld wählen, mit der Eingabetaste ziehen, mit Escape verlassen.")

    // While the board has the keyboard focus, the arrow keys choose a square instead of a move.
    Keys.onShortcutOverride: event => event.accepted = [Qt.Key_Left, Qt.Key_Right, Qt.Key_Escape].includes(event.key)
    Keys.onPressed: event => {
        const steps = { [Qt.Key_Left]: [-1, 0], [Qt.Key_Right]: [1, 0], [Qt.Key_Up]: [0, -1], [Qt.Key_Down]: [0, 1] };
        const step = steps[event.key];
        if (step) {
            keyboard.column = Math.max(0, Math.min(7, keyboard.column + step[0]));
            keyboard.row = Math.max(0, Math.min(7, keyboard.row + step[1]));
        } else if ([Qt.Key_Return, Qt.Key_Enter, Qt.Key_Space].includes(event.key)) {
            activate(keyboard.square);
        } else if (event.key === Qt.Key_Escape) {
            GameSession.board.select(-1);
            focus = false;
        } else {
            return;
        }
        event.accepted = true;
    }

    QtObject {
        id: keyboard

        property int column: 4
        property int row: 6
        readonly property int square: root.flipped ? row * 8 + 7 - column : (7 - row) * 8 + column
    }

    Repeater {
        model: GameSession.board

        BoardSquare {
            x: root.columnOf(index) * root.squareSize
            y: root.rowOf(index) * root.squareSize
            width: root.squareSize
            height: root.squareSize
            dropTarget: mouse.dragging && mouse.over === index && target
            hint: !lastMove && root.hints.includes(index)
            keyboardFocus: root.activeFocus && keyboard.square === index
            rankLabel: Appearance.coordinates && root.columnOf(index) === 0 ? Math.floor(index / 8) + 1 : ""
            fileLabel: Appearance.coordinates && root.rowOf(index) === 7 ? "abcdefgh"[index % 8] : ""
            mark: {
                const drawn = GameSession.drawing.squares.find(shape => shape.from === index);
                return drawn ? Qt.alpha(Theme.drawing[drawn.color], Theme.drawingOpacity) : "transparent";
            }
            lastMoveColor: root.moveClass < 0 ? Theme.lastMove : Theme.moveClassSquares[root.moveClass]
            lastMoveLine: root.moveClass < 0 ? "transparent" : Theme.moveClassLines[root.moveClass]
            onActivated: root.activate(index)
        }
    }

    Repeater {
        id: pieces

        model: GameSession.board

        BoardPiece {
            required property int index
            required property string piece

            code: piece
            x: (root.columnOf(index) + 0.03) * root.squareSize
            y: (root.rowOf(index) + 0.03) * root.squareSize
            width: root.squareSize * 0.94
            height: width
            opacity: mouse.dragging && mouse.pressedSquare === index ? 0.35 : 1
        }
    }

    ClassIcon {
        id: badge

        readonly property int square: GameSession.board.lastMoveTarget

        visible: moveClass >= 0 && square >= 0
        moveClass: root.moveClass
        size: Math.max(16, Math.round(root.squareSize * 0.42))
        x: (root.columnOf(Math.max(0, square)) + 1.12) * root.squareSize - width
        y: (root.rowOf(Math.max(0, square)) - 0.12) * root.squareSize
    }

    Item {
        anchors.centerIn: parent
        width: root.squareSize * 8
        height: width
        rotation: root.flipped ? 180 : 0

        AutomaticArrows {
            showsCoach: root.showsCoach
            explainsBestMove: root.explainsBestMove
            squareSize: root.squareSize
        }
        Repeater {
            model: GameSession.drawing.arrows

            BoardArrow {
                required property var modelData

                outline: modelData.outline
                color: Theme.drawing[modelData.color]
                squareSize: root.squareSize
            }
        }
        BoardArrow {
            readonly property bool active: mouse.drawingFrom >= 0 && mouse.over >= 0 && mouse.over !== mouse.drawingFrom

            visible: active
            outline: active ? GameSession.drawing.shape(mouse.drawingFrom, mouse.over, 0).outline : []
            color: Theme.drawing[mouse.colorFor(true)]
            squareSize: root.squareSize
        }
    }

    Connections {
        target: GameSession.board

        function onPositionReplaced() {
            for (let square = 0; square < pieces.count; ++square)
                (pieces.itemAt(square) as BoardPiece).settle();
        }
        function onRelocated(from: int, to: int) {
            // A piece that was dragged is already there.
            if (!mouse.dropping)
                (pieces.itemAt(to) as BoardPiece).slideFrom((root.columnOf(from) - root.columnOf(to)) * root.squareSize,
                                                              (root.rowOf(from) - root.rowOf(to)) * root.squareSize);
        }
    }

    MouseArea {
        id: mouse

        property int pressedSquare: -1
        property bool wasSelected: false
        property bool touch: false
        property bool dragging: false
        property bool dropping: false
        property int drawingFrom: -1
        property int modifiers: 0
        property point pressPoint
        readonly property int over: pressed ? root.squareAt(mouseX, mouseY) : -1

        // Right mouse button: red squares and orange arrows, other colors with Shift, Alt and Ctrl
        function colorFor(arrow: bool): int {
            if (root.drawingMode)
                return root.drawingColor;
            if (modifiers & Qt.ShiftModifier)
                return 1;
            if (modifiers & Qt.AltModifier)
                return 2;
            return Boolean(modifiers & Qt.ControlModifier) === arrow ? 0 : 3;
        }

        function end() {
            // First, because the dragged piece is that of the pressed square.
            dragging = false;
            pressedSquare = -1;
            drawingFrom = -1;
        }

        anchors.fill: parent
        acceptedButtons: Qt.LeftButton | Qt.RightButton
        // Otherwise the page would scroll along with the piece.
        preventStealing: true

        onPressed: event => {
            // A second button cancels what the first one started.
            if (pressedSquare >= 0 || drawingFrom >= 0) {
                end();
                return;
            }
            const square = root.squareAt(event.x, event.y);
            touch = event.source !== Qt.MouseEventNotSynthesized;
            modifiers = event.modifiers;
            pressPoint = Qt.point(event.x, event.y);
            if (event.button === Qt.RightButton || root.drawingMode) {
                drawingFrom = square;
                return;
            }
            const board = GameSession.board;
            GameSession.drawing.clear();
            pressedSquare = square;
            wasSelected = square === board.selected;
            if (!board.isTarget(square))
                board.select(square);
        }
        onPositionChanged: event => {
            modifiers = event.modifiers;
            const distance = Math.hypot(event.x - pressPoint.x, event.y - pressPoint.y);
            if (pressedSquare >= 0 && pressedSquare === GameSession.board.selected
                    && distance >= Application.styleHints.startDragDistance)
                dragging = true;
        }
        onReleased: event => {
            const square = root.squareAt(event.x, event.y);
            const board = GameSession.board;
            modifiers = event.modifiers;
            if (drawingFrom >= 0) {
                if (square >= 0)
                    GameSession.drawing.toggle(drawingFrom, square, colorFor(square !== drawingFrom));
            } else if (dragging) {
                dropping = true;
                GameSession.moveSelectedTo(square);
                dropping = false;
            } else if (square >= 0 && square === pressedSquare) {
                if (board.isTarget(square))
                    GameSession.moveSelectedTo(square);
                else if (wasSelected)
                    board.select(-1);
            }
            end();
        }
        onCanceled: end()
    }

    BoardPiece {
        // Next to the finger instead of below it
        readonly property real lift: mouse.touch ? root.squareSize : 0

        visible: mouse.dragging
        z: 1
        code: mouse.dragging ? (pieces.itemAt(mouse.pressedSquare) as BoardPiece).code : ""
        width: root.squareSize * (mouse.touch ? 1.6 : 1.1)
        height: width
        x: mouse.mouseX - width / 2
        y: mouse.mouseY - height / 2 - lift
    }

    PromotionChooser {
        id: promotion

        readonly property int square: GameSession.promotionSquare

        squareSize: root.squareSize
        x: Math.min(root.columnOf(Math.max(0, square)) * root.squareSize - padding, root.width - width)
        y: root.rowOf(Math.max(0, square)) === 0 ? 0 : root.height - height
        onSquareChanged: square >= 0 ? open() : close()
        onClosed: GameSession.cancelPromotion()
        onChosen: piece => GameSession.promote(piece)
    }
}
