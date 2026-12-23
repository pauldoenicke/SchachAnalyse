// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick

// One square with its highlights, below the pieces.
Rectangle {
    id: root

    required property int index
    required property string piece
    required property string name
    required property bool lastMove
    required property bool selected
    required property bool target
    required property bool check
    // Mentioned by the coach
    property bool hint: false
    property bool dropTarget: false
    property bool keyboardFocus: false
    property color mark: "transparent"
    property color lastMoveColor: Theme.lastMove
    property color lastMoveLine: "transparent"
    property string rankLabel
    property string fileLabel

    readonly property bool light: (index % 8 + Math.floor(index / 8)) % 2 === 1
    readonly property color labelColor: light ? Theme.darkSquare : Theme.lightSquare

    signal activated

    color: light ? Theme.lightSquare : Theme.darkSquare

    Accessible.role: Accessible.Button
    Accessible.name: name
    Accessible.onPressAction: activated()

    Rectangle {
        anchors.fill: parent
        color: root.selected ? Theme.selection : root.lastMove ? root.lastMoveColor : "transparent"
        border.color: root.selected ? Theme.selectionLine : root.lastMoveLine
        border.width: root.selected ? Math.max(2, root.width * 0.05)
            : root.lastMove && root.lastMoveLine.a > 0 ? Math.max(1.5, root.width * 0.035) : 0
    }
    Rectangle {
        anchors.fill: parent
        visible: root.check
        color: Theme.check
        border.color: Theme.checkLine
        border.width: Math.max(2, root.width * 0.06)
    }
    Rectangle {
        anchors.fill: parent
        visible: root.mark.a > 0
        color: root.mark
        border.color: Theme.markLine
        border.width: Math.max(2, root.width * 0.05)
    }

    Text {
        x: root.width * 0.05
        y: root.width * 0.04
        textFormat: Text.PlainText
        text: root.rankLabel
        color: root.labelColor
        font.pixelSize: Math.max(9, root.width * 0.19)
        font.weight: Font.ExtraBold
        Accessible.ignored: true
    }
    Text {
        anchors { right: parent.right; bottom: parent.bottom; rightMargin: root.width * 0.06; bottomMargin: root.width * 0.02 }
        textFormat: Text.PlainText
        text: root.fileLabel
        color: root.labelColor
        font.pixelSize: Math.max(9, root.width * 0.19)
        font.weight: Font.ExtraBold
        Accessible.ignored: true
    }

    // A thin ring, light and dark so that it is visible on every square
    Rectangle {
        anchors.centerIn: parent
        visible: root.hint
        width: root.width * 0.92
        height: width
        radius: width / 2
        color: "transparent"
        border.color: Theme.coachLine
        border.width: Math.max(3, root.width * 0.07)

        Rectangle {
            anchors { fill: parent; margins: parent.border.width / 4 }
            radius: width / 2
            color: "transparent"
            border.color: Theme.coach
            border.width: parent.border.width / 2
        }
    }

    // Possible move: a dot, or a ring around a piece that can be captured
    Rectangle {
        anchors.centerIn: parent
        visible: root.target
        width: root.width * (root.piece ? 0.94 : 0.32)
        height: width
        radius: width / 2
        color: root.piece ? "transparent" : Theme.target
        border.color: root.piece ? Theme.target : Theme.targetLine
        border.width: root.piece ? Math.max(3, root.width * 0.08) : 1
    }

    // Where the dragged piece would land. Larger than a finger, so that it stays visible.
    Rectangle {
        anchors.centerIn: parent
        visible: root.dropTarget
        width: root.width
        height: width
        color: "transparent"
        border.color: Theme.boardFocusLine
        border.width: Math.max(3, root.width * 0.07)
    }
    Rectangle {
        anchors.fill: parent
        visible: root.keyboardFocus
        color: "transparent"
        border.color: Theme.boardFocus
        border.width: 4

        Rectangle {
            anchors { fill: parent; margins: 4 }
            color: "transparent"
            border.color: Theme.boardFocusLine
            border.width: 2
        }
    }
}
