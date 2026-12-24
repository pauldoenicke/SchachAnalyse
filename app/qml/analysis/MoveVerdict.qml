// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Layouts

// The move that led to the position on the board: class, evaluation, and what the arrow for the best move means.
RowLayout {
    id: root

    readonly property moveEvaluation move: GameAnalysis.evaluatedCount > 0
        ? GameAnalysis.moves.ofNode(GameSession.currentNode) : none
    property moveEvaluation none

    // Behind the score
    property color plate: Theme.raised

    spacing: 10

    ClassIcon {
        moveClass: root.move.moveClass
        size: Theme.px(26)
    }
    ColumnLayout {
        Layout.fillWidth: true
        spacing: 0

        AppText {
            Layout.fillWidth: true
            text: !GameSession.lastMove ? qsTr("Stellung am Anfang")
                : root.move.moveClass >= 0 ? qsTr("%1 – %2").arg(GameSession.lastMove).arg(MoveClasses.names[root.move.moveClass])
                : GameSession.lastMove
            font.weight: Font.ExtraBold
            wrapMode: Text.NoWrap
            fontSizeMode: Text.HorizontalFit
            minimumPixelSize: 11
        }
        BestMoveNote {
            Layout.fillWidth: true
            visible: BestMove.active
        }
        AppText {
            Layout.fillWidth: true
            visible: text && !BestMove.active
            text: GameAnalysis.openingName
            color: Theme.dim
            font.pixelSize: Theme.px(14)
            wrapMode: Text.NoWrap
            // Names of openings can be too long even for the smallest size. The overview shows them completely.
            fontSizeMode: Text.HorizontalFit
            minimumPixelSize: 11
            elide: Text.ElideRight
        }
    }
    AppText {
        // With little space, the name of the class is more important. The bar shows the number as well.
        visible: text && root.width >= Theme.px(250)
        text: GameAnalysis.position.scoreText
        font.weight: Font.ExtraBold
        padding: 3
        leftPadding: 8
        rightPadding: 8
        wrapMode: Text.NoWrap
        Accessible.name: GameAnalysis.position.scoreName

        Rectangle {
            anchors.fill: parent
            z: -1
            radius: 5
            color: root.plate
        }
    }
}
