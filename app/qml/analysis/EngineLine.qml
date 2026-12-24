// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic

// One continuation from the position on the board. A click on a move plays the line and shows this move, a click on
// the rest shows the first one. With the keyboard, the arrow keys choose the move.
AbstractButton {
    id: root

    required property evaluationLine continuation
    // Where the line begins
    required property int node

    // Shows the moves for which one row is not enough
    property bool expanded: false
    // Move that the keyboard is on
    property int chosen: 0
    readonly property int rowHeight: Math.max(Theme.touchLayout ? Theme.touchSize : 34, Theme.px(14) * 1.5)

    function pathTo(index: int): movePath {
        return { node: node, moves: continuation.moves, count: index + 1 };
    }
    // Only adds or removes moves at the end, because the mouse, the keyboard or a finger may be on one of the others.
    function updateSteps() {
        const count = continuation.moves.length;
        while (steps.count < count)
            steps.append({});
        if (steps.count > count)
            steps.remove(count, steps.count - count);
        if (chosen < count)
            return;
        chosen = Math.max(0, count - 1);
        if (visualFocus)
            choose(chosen);
    }
    function choose(index: int) {
        chosen = Math.max(0, Math.min(continuation.moves.length - 1, index));
        const move = moves.itemAt(chosen) as Item;
        if (move && !move.enabled)
            expanded = true;
        MovePreview.show(move);
    }

    implicitHeight: expanded ? flow.implicitHeight : rowHeight
    enabled: continuation.text
    text: continuation.text
    Accessible.name: qsTr("Variante %1, %2").arg(continuation.scoreText).arg(continuation.text)
    Accessible.description: qsTr("Spielt die Züge auf dem Brett. Die Pfeiltasten wählen einen Zug der Variante.")
    onClicked: GameSession.follow(pathTo(visualFocus ? chosen : 0))
    onContinuationChanged: updateSteps()
    Component.onCompleted: updateSteps()
    onVisualFocusChanged: visualFocus ? choose(0) : MovePreview.leave(moves.itemAt(chosen) as Item)

    // Otherwise the arrow keys would step through the game.
    Keys.onShortcutOverride: event => event.accepted = [Qt.Key_Left, Qt.Key_Right].includes(event.key)
    Keys.onLeftPressed: choose(chosen - 1)
    Keys.onRightPressed: choose(chosen + 1)
    Keys.onReturnPressed: click()
    Keys.onEnterPressed: click()

    Connections {
        target: GameSession

        function onPositionChanged() {
            root.expanded = false;
            root.chosen = 0;
        }
    }

    contentItem: Item {
        AppText {
            id: score

            x: 4
            y: (root.rowHeight - height) / 2
            width: Theme.px(50)
            text: root.continuation.scoreText
            font.pixelSize: Theme.px(14)
            font.weight: Font.ExtraBold
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.NoWrap
            fontSizeMode: Text.HorizontalFit
            minimumPixelSize: 10
            padding: 2

            Rectangle {
                anchors.fill: parent
                z: -1
                visible: score.text
                radius: 4
                color: Theme.raised
            }
        }
        Item {
            anchors { left: score.right; leftMargin: 5; right: more.left; top: parent.top; bottom: parent.bottom }
            clip: true

            Flow {
                id: flow

                width: parent.width

                Repeater {
                    id: moves

                    model: ListModel { id: steps }

                    PreviewButton {
                        id: move

                        required property int index

                        implicitWidth: label.implicitWidth
                        implicitHeight: root.rowHeight
                        // Moves in the next rows are out of sight.
                        enabled: root.expanded || y === 0
                        focusPolicy: Qt.NoFocus
                        text: root.continuation.names[index] ?? ""
                        path: root.pathTo(index)
                        Accessible.ignored: !enabled
                        Accessible.description: qsTr("Spielt die Variante bis zu diesem Zug")
                        onClicked: GameSession.follow(path)

                        contentItem: AppText {
                            id: label

                            text: move.text
                            font.pixelSize: Theme.px(14)
                            leftPadding: 3
                            rightPadding: 3
                            verticalAlignment: Text.AlignVCenter
                            wrapMode: Text.NoWrap
                        }
                        background: Rectangle {
                            radius: 5
                            color: move.hovered || move.previewed ? Theme.raised : "transparent"
                            border.color: move.previewed ? Theme.accentLine : "transparent"
                            border.width: 2
                        }
                    }
                }
            }
        }
        IconButton {
            id: more

            anchors { right: parent.right; top: parent.top }
            implicitWidth: root.rowHeight
            implicitHeight: root.rowHeight
            visible: flow.implicitHeight > root.rowHeight
            text: root.expanded ? qsTr("Variante kürzen") : qsTr("Ganze Variante zeigen")
            icon.source: "qrc:/icons/controls/expand.svg"
            rotation: root.expanded ? 180 : 0
            background: null
            onClicked: root.expanded = !root.expanded

            FocusRing { target: more }
        }
    }
    background: Rectangle {
        radius: 5
        color: root.hovered && root.enabled ? Theme.hovered : "transparent"

        FocusRing { target: root }
    }
}
