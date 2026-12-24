// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic

// All moves of the game. Always keeps the current move in view.
ListView {
    id: root

    property string emptyText: qsTr("Noch keine Züge. Ziehe eine Figur auf dem Brett oder lade eine Partie.")

    function showCurrent() {
        // The rows may just have changed their height.
        forceLayout();
        const row = GameSession.moves.rowOf(GameSession.currentNode);
        if (row < 0) {
            positionViewAtBeginning();
            return;
        }
        positionViewAtIndex(row, ListView.Contain);
        // A long variation is higher than the list, so the row alone is not enough.
        const variation = (itemAtIndex(row) as Loader)?.item as VariationRow;
        const move = variation?.moveItem(GameSession.currentNode);
        if (!move)
            return;
        const top = move.mapToItem(contentItem, 0, 0).y;
        contentY = Math.max(top + move.height - height, Math.min(top, contentY));
    }

    model: GameSession.moves
    clip: true
    boundsBehavior: Flickable.StopAtBounds
    ScrollBar.vertical: ScrollBar {}
    Accessible.role: Accessible.List
    Accessible.name: qsTr("Züge")

    onHeightChanged: Qt.callLater(showCurrent)
    onWidthChanged: Qt.callLater(showCurrent)

    delegate: Loader {
        id: row

        required property int kind
        required property int number
        required property int whiteNode
        required property string whiteText
        required property int blackNode
        required property string blackText
        required property list<variationPart> parts
        required property int depth
        required property string text

        width: root.width - 10
        sourceComponent: [moves, variation, comment, result][kind]

        Component {
            id: moves

            MoveRow {
                number: row.number
                whiteNode: row.whiteNode
                whiteText: row.whiteText
                blackNode: row.blackNode
                blackText: row.blackText
            }
        }
        Component {
            id: variation

            VariationRow {
                parts: row.parts
                depth: row.depth
            }
        }
        Component {
            id: comment

            AppText {
                text: row.text
                color: Theme.dim
                font.pixelSize: Theme.px(14)
                topPadding: 4
                bottomPadding: 8
            }
        }
        Component {
            id: result

            AppText {
                text: row.text
                font.weight: Font.Bold
                topPadding: 8
                bottomPadding: 8
            }
        }
    }

    AppText {
        width: parent.width
        visible: root.count === 0
        text: root.emptyText
        color: Theme.dim
    }

    Connections {
        target: GameSession

        function onPositionChanged() {
            root.showCurrent();
        }
    }
}
