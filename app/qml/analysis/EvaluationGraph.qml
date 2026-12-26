// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Shapes
import QtQuick.Templates as T

// Course of the evaluation over the game, from White's point of view. Works like a slider through the moves.
T.Slider {
    id: control

    // For EdgeSwipe: a drag here leads through the moves.
    readonly property bool ownsSideDrags: true

    // Areas between the curve and the lower or upper edge. Positions that are not evaluated yet leave a gap.
    readonly property list<double> points: GameAnalysis.evaluatedCount > 0 ? GameAnalysis.moves.whitePoints() : []
    readonly property var whiteAreas: areasTo(height)
    readonly property var blackAreas: areasTo(0)

    function areasTo(edge: real): var {
        const result = [];
        const values = points;
        let area = [];
        const finish = x => {
            if (area.length > 2)
                result.push([...area, Qt.point(x, edge)]);
            area = [];
        };
        for (let row = 0; row < values.length; ++row) {
            if (values[row] < 0) {
                finish(xOf(row - 1));
                continue;
            }
            if (area.length === 0)
                area.push(Qt.point(xOf(row), edge));
            area.push(Qt.point(xOf(row), yOf(values[row])));
        }
        finish(width);
        return result;
    }
    // Leads from a variation back to the game, even if that is where it left the game.
    function show() {
        const node = GameAnalysis.moves.at(Math.round(value)).node;
        if (node !== GameSession.currentNode)
            GameSession.goTo(node);
    }

    function xOf(row: int): real {
        return row / to * width;
    }
    function yOf(whitePoints: real): real {
        return (1 - whitePoints) * height;
    }

    implicitWidth: 200
    implicitHeight: Theme.px(78)
    from: 0
    to: Math.max(1, GameAnalysis.positionCount - 1)
    stepSize: 1
    snapMode: T.Slider.SnapAlways
    value: GameAnalysis.moves.rowOf(GameSession.currentNode)
    // Without this, a drag that starts on the graph would scroll the page.
    touchDragThreshold: 0
    onMoved: show()
    onPressedChanged: {
        if (!pressed)
            show();
    }

    Accessible.name: qsTr("Bewertungsverlauf")
    Accessible.description: [GameSession.lastMove, GameAnalysis.position.scoreName].filter(text => text).join(", ")

    background: Rectangle {
        color: Theme.raised

        Shape {
            anchors.fill: parent

            ShapePath {
                fillColor: Theme.barWhite
                strokeWidth: -1

                PathMultiline { paths: control.whiteAreas }
            }
            ShapePath {
                fillColor: Theme.barBlack
                strokeWidth: -1

                PathMultiline { paths: control.blackAreas }
            }
        }
        Rectangle {
            y: Math.round(parent.height / 2)
            width: parent.width
            height: 1
            color: Theme.barMiddle
        }
        Rectangle {
            anchors.fill: parent
            color: "transparent"
            border.color: Theme.dim
        }
        FocusRing { target: control }
    }

    Repeater {
        model: GameAnalysis.moves

        ClassIcon {
            required property int index
            required property moveEvaluation evaluation

            moveClass: MoveClasses.important.includes(evaluation.moveClass) ? evaluation.moveClass : MoveEvaluation.Unrated
            size: Math.round(Math.min(Theme.px(15), 22))
            // The worst of several close to each other is on top.
            z: moveClass
            x: Math.max(1, Math.min(control.width - width - 1, control.xOf(index) - width / 2))
            y: Math.max(1, Math.min(control.height - height - 1, control.yOf(evaluation.whitePoints) - height / 2))
        }
    }

    handle: Rectangle {
        x: Math.max(0, Math.min(control.width - width, control.xOf(control.value) - width / 2))
        width: 5
        height: control.height
        color: Theme.accent
        // Visible on the white and on the black area
        border.color: Theme.barBlackInk
    }
}
