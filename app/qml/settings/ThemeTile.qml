// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound
import QtQuick

// Small picture of the app in the colors of a theme
ChoiceTile {
    id: root

    required property appTheme theme
    readonly property themeSurfaces surfaces: Appearance.dark ? theme.dark : theme.light

    text: theme.name
    previewWidth: width - 12
    implicitWidth: 120
    previewHeight: 72
    Accessible.name: chosen && Appearance.customized ? qsTr("%1, angepasst").arg(text) : text

    preview: Backdrop {
        anchors.fill: parent
        surfaces: root.surfaces
        motif: root.theme.motif
        clip: true

        Grid {
            id: board

            readonly property int size: 14

            x: 8
            y: 8
            columns: 4

            Repeater {
                model: 16

                Rectangle {
                    required property int index

                    width: board.size
                    height: board.size
                    color: (index + Math.floor(index / 4)) % 2 ? root.theme.darkSquares : root.theme.lightSquares
                }
            }
        }
        BoardPiece {
            x: board.x + board.size
            y: board.y + board.size
            width: board.size * 2
            height: width
            source: "image://pieces/" + root.theme.pieceSet + "/wN"
        }
        Rectangle {
            x: parent.width - width - 8
            y: 8
            width: 28
            height: 56
            radius: 4
            color: root.surfaces.panel

            Rectangle {
                x: 4
                y: 5
                width: 20
                height: 9
                radius: 3
                color: root.theme.accent
            }
            Repeater {
                model: 3

                Rectangle {
                    required property int index

                    x: 4
                    y: 22 + index * 9
                    width: index === 2 ? 12 : 20
                    height: 3
                    color: root.surfaces.dim
                }
            }
        }
    }
}
