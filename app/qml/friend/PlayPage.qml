// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Layouts

// Next to or below the board during a game against a friend: whose turn it is, the moves, and how to end the game.
GridLayout {
    id: root

    required property Commands commands
    property bool controlsAtBottom: false
    property bool drawingMode: false
    property alias drawingColor: tools.color
    // Without space for text, the two buttons for the end of the game are icons beside the first line.
    readonly property bool compact: height < Theme.px(230)
    // The first line, and below it the notice or the controls. Both together need more.
    readonly property real smallestHeight: Theme.touchSize + 6 + (notice.kind ? notice.smallestHeight : Theme.touchSize)

    signal reconnectRequested

    columns: 1
    rowSpacing: compact ? 6 : 10

    RowLayout {
        Layout.row: 0
        Layout.fillWidth: true
        spacing: 6

        AppText {
            Layout.fillWidth: true
            // Exactly as high as smallestHeight expects, however high the lines of the font are
            Layout.preferredHeight: root.compact ? Theme.touchSize : implicitHeight
            text: FriendGame.ownTurn ? qsTr("Du bist am Zug") : qsTr("%1 ist am Zug").arg(FriendGame.friendName)
            font.pixelSize: Theme.px(17)
            font.weight: Font.ExtraBold
            verticalAlignment: Text.AlignVCenter
            wrapMode: root.compact ? Text.NoWrap : Text.Wrap
            fontSizeMode: root.compact ? Text.Fit : Text.FixedSize
            minimumPixelSize: 11
            elide: root.compact ? Text.ElideRight : Text.ElideNone
            Accessible.role: Accessible.AlertMessage
            Accessible.name: text
        }
        IconButton {
            visible: root.compact
            action: root.commands.offerDraw
        }
        IconButton {
            visible: root.compact
            action: root.commands.resign
        }
    }
    GameNotice {
        id: notice

        Layout.row: 1
        Layout.fillWidth: true
        Layout.fillHeight: true
        Layout.minimumHeight: smallestHeight
        Layout.preferredHeight: implicitHeight
        Layout.maximumHeight: implicitHeight
        commands: root.commands
        onReconnectRequested: root.reconnectRequested()
    }
    MoveControls {
        Layout.row: root.controlsAtBottom ? 6 : 2
        Layout.fillWidth: true
        visible: !notice.kind || root.height >= notice.smallestHeight + 2 * Theme.touchSize + 2 * root.rowSpacing
        commands: root.commands
    }
    DrawingTools {
        id: tools

        Layout.row: root.controlsAtBottom ? 5 : 3
        Layout.fillWidth: true
        visible: root.drawingMode
        showHint: false
    }
    MoveList {
        id: moves

        Layout.row: 4
        Layout.fillWidth: true
        Layout.fillHeight: true
        Layout.minimumHeight: 0
        emptyText: qsTr("Noch keine Züge. Weiß beginnt.")
        // Less than one move helps nobody.
        opacity: height >= Theme.px(24) ? 1 : 0
    }
    AppButton {
        Layout.row: root.controlsAtBottom ? 7 : 8
        Layout.fillWidth: true
        visible: !GameSession.atEnd && !root.compact
        primary: true
        text: qsTr("Zurück zur aktuellen Stellung")
        onClicked: root.commands.toEnd.trigger()
    }
    RowLayout {
        Layout.row: 9
        Layout.fillWidth: true
        visible: !root.compact
        uniformCellSizes: true
        spacing: 8

        AppButton {
            Layout.fillWidth: true
            action: root.commands.offerDraw
            singleLine: true
        }
        AppButton {
            Layout.fillWidth: true
            action: root.commands.resign
            singleLine: true
        }
    }
    AppText {
        Layout.row: 10
        Layout.fillWidth: true
        visible: root.height >= Theme.px(420)
        text: qsTr("Analyse, Coach und andere Partien sind gesperrt, bis die Partie zu Ende ist.")
        color: Theme.dim
        font.pixelSize: Theme.px(14)
    }
}
