// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts

// The best continuations from the position on the board. A click plays one of them.
ColumnLayout {
    id: root

    required property Commands commands
    readonly property positionEvaluation position: GameAnalysis.position

    // Button for the arrow, if there is no other one in view
    property bool offersBestMove: false

    spacing: 2

    RowLayout {
        spacing: 10

        SwitchRow {
            Layout.fillWidth: true
            text: GameAnalysis.followsBoard && root.position.lines.length > 0 ? qsTr("Varianten, Tiefe %1").arg(root.position.depth) : qsTr("Varianten")
            checked: GameAnalysis.followsBoard
            onToggled: root.commands.lines.trigger()
        }
        IconButton {
            visible: root.offersBestMove && enabled
            action: root.commands.bestMove
            primary: BestMove.shown
        }
    }
    AppText {
        Layout.fillWidth: true
        visible: GameAnalysis.followsBoard && root.position.complete && root.position.lines.length === 0
        text: qsTr("Die Partie ist in dieser Stellung zu Ende.")
        color: Theme.dim
        font.pixelSize: Theme.px(14)
    }
    Repeater {
        model: GameAnalysis.followsBoard && !GameAnalysis.errorText ? AnalysisSettings.lineCount : 0

        EngineLine {
            required property int index
            property evaluationLine empty

            Layout.fillWidth: true
            // Keeps its height while the engine starts to search, so that the moves below do not jump.
            visible: !root.position.complete || index < root.position.lines.length
            continuation: root.position.lines[index] ?? empty
            node: root.position.node
        }
    }
}
