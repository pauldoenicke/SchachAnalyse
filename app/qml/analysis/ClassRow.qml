// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// How often both players made moves of one class. A click leads to the next one.
RowLayout {
    id: root

    required property int moveClass
    property real sideWidth: 60

    readonly property int rowHeight: Math.max(Theme.touchLayout ? Theme.touchSize : 32, Theme.px(24))

    function countOf(side: int): int {
        // Counts again whenever a position has been evaluated.
        return GameAnalysis.evaluatedCount > 0 ? GameAnalysis.moves.count(side, moveClass) : 0;
    }
    function jump(side: int) {
        GameSession.goTo(GameAnalysis.moves.next(GameSession.lastPlayedNode, side, [moveClass]));
    }

    component Cell: AbstractButton {
        id: cell

        property alias alignment: label.horizontalAlignment

        implicitHeight: root.rowHeight
        contentItem: AppText {
            id: label

            text: cell.text
            color: cell.enabled ? Theme.ink : Theme.dim
            font.weight: Font.DemiBold
            verticalAlignment: Text.AlignVCenter
            wrapMode: Text.NoWrap
            fontSizeMode: Text.HorizontalFit
            minimumPixelSize: 11
        }
        background: Rectangle {
            radius: 5
            color: cell.enabled && cell.hovered ? Theme.hovered : "transparent"

            FocusRing { target: cell }
        }
    }
    component Count: Cell {
        required property int side

        readonly property int count: root.countOf(side)

        Layout.preferredWidth: root.sideWidth
        alignment: Text.AlignHCenter
        enabled: count > 0
        text: count
        Accessible.name: (side === 0 ? qsTr("Weiß, %1: %2") : qsTr("Schwarz, %1: %2")).arg(MoveClasses.names[root.moveClass]).arg(count)
        Accessible.description: qsTr("Springt zum nächsten dieser Züge")
        onClicked: root.jump(side)
    }

    spacing: 4

    Cell {
        Layout.fillWidth: true
        enabled: white.enabled || black.enabled
        text: MoveClasses.names[root.moveClass]
        leftPadding: 4
        Accessible.description: qsTr("Springt zum nächsten dieser Züge")
        onClicked: root.jump(-1)
    }
    Count {
        id: white

        side: 0
    }
    ClassIcon {
        moveClass: root.moveClass
        size: Math.min(Theme.px(24), 34)
        Accessible.ignored: true
    }
    Count {
        id: black

        side: 1
    }
}
