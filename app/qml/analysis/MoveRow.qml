// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick

// The moves of White and Black side by side.
Row {
    id: root

    required property int number
    required property int whiteNode
    required property string whiteText
    required property int blackNode
    required property string blackText

    readonly property real numberWidth: Theme.px(36)
    readonly property real moveWidth: (width - numberWidth) / 2

    function classOf(node: int): int {
        return GameAnalysis.evaluatedCount > 0 ? GameAnalysis.moves.ofNode(node).moveClass : MoveEvaluation.Unrated;
    }

    AppText {
        width: root.numberWidth
        height: whiteMove.implicitHeight
        verticalAlignment: Text.AlignVCenter
        text: root.number + "."
        color: Theme.dim
        wrapMode: Text.NoWrap
    }
    MoveButton {
        id: whiteMove

        visible: root.whiteNode >= 0
        width: root.moveWidth
        node: root.whiteNode
        moveClass: root.classOf(node)
        text: root.whiteText
        Accessible.description: qsTr("Zug %1, Weiß").arg(root.number)
    }
    AppText {
        visible: root.whiteNode < 0
        width: root.moveWidth
        height: whiteMove.implicitHeight
        leftPadding: 6
        verticalAlignment: Text.AlignVCenter
        text: "…"
        color: Theme.dim
    }
    MoveButton {
        visible: root.blackNode >= 0
        width: root.moveWidth
        node: root.blackNode
        moveClass: root.classOf(node)
        text: root.blackText
        Accessible.description: qsTr("Zug %1, Schwarz").arg(root.number)
    }
}
