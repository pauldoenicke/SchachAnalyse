// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts

// Name, rating, captured pieces and clock of one player.
RowLayout {
    id: root

    required property player player
    required property bool white
    property bool compact: false
    // Only name and clock, if the board needs the height
    property bool dense: false

    readonly property int pieceSize: Theme.px(compact ? 14 : 16)

    spacing: 10

    Rectangle {
        Layout.preferredWidth: root.dense ? 20 : root.compact ? 26 : 32
        Layout.preferredHeight: Layout.preferredWidth
        radius: 6
        color: root.white ? Theme.whitePlayer : Theme.blackPlayer
        border.color: Theme.dim
    }

    ColumnLayout {
        Layout.fillWidth: true
        spacing: 1

        AppText {
            Layout.fillWidth: true
            text: root.player.name
            font.weight: Font.Bold
            wrapMode: Text.NoWrap
            elide: Text.ElideRight
        }
        Row {
            id: details

            Layout.fillWidth: true
            visible: !root.dense && (root.player.rating || root.player.captured.length > 0)
            spacing: 6

            AppText {
                visible: text
                width: Math.min(implicitWidth, details.width * 0.4)
                elide: Text.ElideRight
                height: root.pieceSize
                verticalAlignment: Text.AlignVCenter
                text: root.player.rating
                color: Theme.dim
                font.pixelSize: Theme.px(13)
                wrapMode: Text.NoWrap
                Accessible.name: qsTr("Elo %1").arg(text)
            }
            // Pieces of both colors are easy to see on the color of the squares.
            Rectangle {
                Accessible.role: Accessible.StaticText
                Accessible.name: qsTr("Geschlagen: %1").arg(root.player.capturedText)
                visible: root.player.captured.length > 0
                width: pieces.width + 4
                height: root.pieceSize
                radius: 3
                color: Theme.darkSquare

                Row {
                    id: pieces

                    x: 2
                    spacing: -root.pieceSize * 0.35

                    Repeater {
                        model: root.player.captured

                        BoardPiece {
                            required property string modelData

                            code: modelData
                            width: root.pieceSize
                            height: width
                        }
                    }
                }
            }
            AppText {
                height: root.pieceSize
                verticalAlignment: Text.AlignVCenter
                visible: root.player.advantage > 0
                text: "+" + root.player.advantage
                color: Theme.dim
                font.pixelSize: Theme.px(13)
                Accessible.name: qsTr("Materialvorteil %1").arg(root.player.advantage)
            }
        }
    }

    AppText {
        visible: text
        text: root.player.clock
        font.weight: Font.ExtraBold
        padding: 4
        leftPadding: 10
        rightPadding: 10
        wrapMode: Text.NoWrap
        Accessible.name: qsTr("Uhr %1").arg(text)

        Rectangle {
            anchors.fill: parent
            z: -1
            radius: 6
            color: Theme.raised
        }
    }
}
