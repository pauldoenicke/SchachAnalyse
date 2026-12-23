// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// The best continuations from the position on the board. A click tries one out.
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
            primary: root.commands.showsBestMove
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
        // Keeps its height while the engine starts to search, so that the moves below do not jump.
        model: !GameAnalysis.followsBoard || problem.visible ? 0
            : root.position.complete ? root.position.lines.length : AnalysisSettings.lineCount

        AbstractButton {
            id: line

            required property int index
            readonly property evaluationLine continuation: root.position.lines[index] ?? empty
            property evaluationLine empty

            Layout.fillWidth: true
            implicitHeight: Math.max(Theme.touchLayout ? Theme.touchSize : 34, moves.implicitHeight + 6)
            enabled: continuation.text
            text: continuation.text
            Accessible.name: qsTr("Variante %1, %2").arg(continuation.scoreText).arg(continuation.text)
            Accessible.description: qsTr("Spielt die Züge auf dem Brett")
            onClicked: GameSession.exploreLine(continuation.moves)

            contentItem: Item {
                AppText {
                    id: score

                    x: 4
                    anchors.verticalCenter: parent.verticalCenter
                    width: Theme.px(50)
                    text: line.continuation.scoreText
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
                AppText {
                    id: moves

                    anchors { left: score.right; leftMargin: 8; right: parent.right; rightMargin: 4; verticalCenter: parent.verticalCenter }
                    text: line.continuation.text
                    font.pixelSize: Theme.px(14)
                    wrapMode: Text.NoWrap
                    elide: Text.ElideRight
                }
            }
            background: Rectangle {
                radius: 5
                color: line.hovered && line.enabled ? Theme.hovered : "transparent"

                FocusRing { target: line }
            }
        }
    }
    RowLayout {
        id: problem

        // The analysis of the whole game shows its error itself.
        visible: GameAnalysis.followsBoard && GameAnalysis.errorText && GameAnalysis.state !== GameAnalysis.Failed

        AppText {
            Layout.fillWidth: true
            text: GameAnalysis.errorText
            color: Theme.warning
            font.pixelSize: Theme.px(14)
            Accessible.role: Accessible.AlertMessage
            Accessible.name: text
        }
        IconButton {
            text: qsTr("Erneut versuchen")
            icon.source: "qrc:/icons/analysis/retry.svg"
            onClicked: GameAnalysis.retry()
        }
    }
}
