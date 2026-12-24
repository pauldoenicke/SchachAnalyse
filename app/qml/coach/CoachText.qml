// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound
import QtQuick

// A text of the coach in which every move can be previewed and played.
Item {
    id: root

    required property string text
    required property list<coachWord> words
    property real pixelSize: Theme.px(15)

    // The move that a finger at this point means, also next to it
    function nearest(point: point): Item {
        let best = null;
        let shortest = Theme.touchSize / 2;
        for (let index = 0; index < repeater.count; ++index) {
            const link = (repeater.itemAt(index) as Word)?.link;
            if (!link)
                continue;
            const center = link.mapToItem(root, link.width / 2, link.height / 2);
            const distance = Math.max(Math.abs(center.y - point.y), Math.abs(center.x - point.x) - link.width / 2 + link.fingerMargin);
            if (distance < shortest) {
                shortest = distance;
                best = link;
            }
        }
        return best;
    }

    component Word: Row {
        id: item

        required property coachWord modelData
        readonly property MoveLink link: (move.item as LinkedMove)?.link ?? null

        rightPadding: space.advanceWidth

        AppText {
            width: Math.min(implicitWidth, root.width)
            text: item.modelData.before
            font.pixelSize: root.pixelSize
            Accessible.ignored: true
        }
        // Most words have none.
        Loader {
            id: move

            active: item.modelData.move
            visible: active

            sourceComponent: LinkedMove { word: item.modelData }
        }
    }
    component LinkedMove: Row {
        id: linkedMove

        required property coachWord word
        readonly property alias link: link

        Item {
            implicitWidth: link.implicitWidth - 2 * link.fingerMargin
            implicitHeight: link.implicitHeight - 2 * link.fingerMargin

            MoveLink {
                id: link

                x: -fingerMargin
                y: -fingerMargin
                fingerMargin: Theme.touchSize / 2
                text: linkedMove.word.move
                path: linkedMove.word.path
                font.pixelSize: root.pixelSize
                // The moves are too small and too close to each other for a finger, so the nearest one counts.
                containmentMask: QtObject {
                    function contains(point: point): bool {
                        if (MovePreview.touched) {
                            const inText = link.mapToItem(root, point.x, point.y);
                            return root.contains(inText) && root.nearest(inText) === link;
                        }
                        return point.x >= link.fingerMargin && point.x < link.width - link.fingerMargin
                            && point.y >= link.fingerMargin && point.y < link.height - link.fingerMargin;
                    }
                }
            }
        }
        AppText {
            text: parent.word.after
            font.pixelSize: root.pixelSize
            Accessible.ignored: true
        }
    }

    implicitHeight: flow.implicitHeight
    Accessible.role: Accessible.StaticText
    Accessible.name: text

    TextMetrics {
        id: space

        text: " "
        font.pixelSize: root.pixelSize
    }
    Flow {
        id: flow

        width: root.width

        Repeater {
            id: repeater

            // Texts out of sight need no words.
            model: root.visible ? root.words : []

            Word {}
        }
    }
}
