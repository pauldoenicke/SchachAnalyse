// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound
import QtQuick

// A text of the coach in which every move can be previewed and played.
Item {
    id: root

    required property string text
    required property list<coachWord> words
    property real pixelSize: Theme.px(15)

    // The move that a finger next to it meant
    function nearest(point: point): Item {
        let best = null;
        let shortest = Theme.touchSize / 2;
        for (let index = 0; index < repeater.count; ++index) {
            const link = (repeater.itemAt(index) as Word)?.link;
            if (!link)
                continue;
            const center = link.mapToItem(root, link.width / 2, link.height / 2);
            const distance = Math.max(Math.abs(center.y - point.y), Math.abs(center.x - point.x) - link.width / 2);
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
        required property coachWord word
        readonly property alias link: link

        MoveLink {
            id: link

            text: parent.word.move
            path: parent.word.path
            font.pixelSize: root.pixelSize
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
    TapHandler {
        acceptedDevices: PointerDevice.TouchScreen
        onTapped: event => (root.nearest(event.position) as MoveLink)?.click()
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
