// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic

// Asks for the new piece when a pawn reaches the last rank.
Popup {
    id: root

    required property real squareSize

    signal chosen(piece: string)

    modal: true
    focus: true
    padding: 4
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
    onOpened: choices.itemAt(0).forceActiveFocus(Qt.TabFocusReason)

    background: Rectangle {
        color: Theme.panel
        border.color: Theme.line
        radius: Theme.radius
    }

    contentItem: Column {
        Repeater {
            id: choices

            model: [
                { letter: "Q", name: qsTr("Dame") },
                { letter: "R", name: qsTr("Turm") },
                { letter: "B", name: qsTr("Läufer") },
                { letter: "N", name: qsTr("Springer") }
            ]

            IconButton {
                id: choice

                required property var modelData

                width: Math.max(Theme.touchSize, root.squareSize)
                height: width
                text: modelData.name
                // Not the picture itself, because its natural size depends on the size it is drawn in.
                contentItem: Item {
                    BoardPiece {
                        anchors.fill: parent
                        code: (GameSession.whiteToMove ? "w" : "b") + choice.modelData.letter
                    }
                }
                Keys.onUpPressed: nextItemInFocusChain(false).forceActiveFocus(Qt.TabFocusReason)
                Keys.onDownPressed: nextItemInFocusChain(true).forceActiveFocus(Qt.TabFocusReason)
                onClicked: root.chosen(modelData.letter)
            }
        }
        // A tap beside it does the same, but nothing says so.
        IconButton {
            visible: Theme.touchLayout
            width: Math.max(Theme.touchSize, root.squareSize)
            height: Theme.touchSize
            text: qsTr("Zug nicht ausführen")
            icon.source: "qrc:/icons/controls/close.svg"
            onClicked: root.close()
        }
    }
}
