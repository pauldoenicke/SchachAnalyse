// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// The next steps from the move on the board: what fits the text of the coach, and the way to the next key move.
GridLayout {
    id: root

    required property Commands commands
    // Shows the button of the coach even while it is disabled, so that nothing moves from one move to the next.
    property bool steady: false
    readonly property bool needed: coachButton.wanted || keyMove.available
    readonly property Command keyMove: commands.keyMove

    // Long words need half of the width at least.
    columns: width >= Theme.px(300) ? 2 : 1
    columnSpacing: 8
    rowSpacing: 8

    CoachButton {
        id: coachButton

        readonly property bool wanted: root.steady ? enabled || Coach.state !== Coach.NotFinished : enabled && !analyzes

        // Both have the same size, no matter what they say.
        Layout.preferredWidth: 1
        Layout.fillWidth: true
        Layout.fillHeight: true
        visible: wanted
        commands: root.commands
    }
    AppButton {
        Layout.columnSpan: coachButton.visible ? 1 : root.columns
        Layout.preferredWidth: 1
        Layout.fillWidth: true
        Layout.fillHeight: true
        visible: root.keyMove.available
        action: root.keyMove
        Accessible.description: root.keyMove.problem || root.keyMove.explanation
        ToolTip.visible: hover.hovered && ToolTip.text && contains(mapFromItem(root, hover.point.position))
        ToolTip.delay: 600
        ToolTip.text: root.keyMove.problem
    }
    AppText {
        Layout.columnSpan: root.columns
        Layout.fillWidth: true
        // A finger gets no tooltip.
        visible: root.keyMove.available && Theme.touchLayout && text
        text: root.keyMove.problem
        color: Theme.dim
        font.pixelSize: Theme.px(14)
        Accessible.ignored: true
    }

    // Not in the button, because it does not notice the mouse while it is disabled.
    HoverHandler { id: hover }
}
