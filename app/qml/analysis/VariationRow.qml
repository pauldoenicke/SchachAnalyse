// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound
import QtQuick

// Moves and comments of a variation as running text. Deeper variations are indented further.
Item {
    id: root

    required property list<variationPart> parts
    required property int depth

    // More levels would leave no space on a phone.
    readonly property real indent: 12 * Math.min(depth, 5)

    // Button of a move in this row
    function moveItem(node: int): Item {
        flow.forceLayout();
        const index = parts.findIndex(part => part.node === node);
        return index < 0 ? null : repeater.itemAt(index);
    }

    implicitHeight: flow.implicitHeight + 8

    Rectangle {
        x: root.indent - 8
        y: 4
        width: 2
        height: root.height - 8
        color: Theme.line
    }
    Flow {
        id: flow

        x: root.indent
        y: 4
        width: root.width - x

        Repeater {
            id: repeater

            model: root.parts

            Loader {
                id: part

                required property variationPart modelData

                sourceComponent: modelData.node < 0 ? comment : move

                Component {
                    id: move

                    MoveButton {
                        node: part.modelData.node
                        path: ({ node: node })
                        text: part.modelData.text
                        font.weight: Font.Normal
                    }
                }
                Component {
                    id: comment

                    AppText {
                        width: Math.min(implicitWidth, flow.width)
                        text: part.modelData.text
                        color: Theme.dim
                        font.pixelSize: Theme.px(14)
                        padding: 6
                    }
                }
            }
        }
    }
}
