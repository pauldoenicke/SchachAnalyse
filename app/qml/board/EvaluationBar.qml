// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick

// Who stands better: the share of White is as large as the points White can expect. Turns with the board.
Rectangle {
    id: root

    required property bool flipped
    // Lying below the players instead of standing beside the board
    property bool horizontal: false

    readonly property positionEvaluation position: GameAnalysis.position
    // The engine will answer soon. Until then, the bar stays where it is.
    readonly property bool waiting: willAnswer()
    property bool known: false
    property real white: 0.5
    readonly property bool whiteIsBetter: white >= 0.5
    // The number is at the end of the better side.
    readonly property bool numberAtStart: horizontal ? whiteIsBetter !== flipped : whiteIsBetter === flipped

    function willAnswer(): bool {
        return !GameAnalysis.position.valid && !GameAnalysis.errorText
            && (GameAnalysis.followsBoard || [GameAnalysis.Running, GameAnalysis.Finished].includes(GameAnalysis.state));
    }
    function update() {
        if (position.valid) {
            // A small rest stays visible, only a mate fills the bar.
            white = position.scoreText.includes("M") ? Math.round(position.whitePoints) : Math.max(0.04, Math.min(0.96, position.whitePoints));
            known = true;
        } else if (!willAnswer()) {
            // Not the property, which may not have followed the position yet.
            white = 0.5;
            known = false;
        }
    }

    onPositionChanged: update()
    onWaitingChanged: update()
    Component.onCompleted: update()

    implicitWidth: Math.min(Theme.px(26), 40)
    implicitHeight: Math.min(Theme.px(18), 28)
    radius: 4
    color: known ? Theme.barBlack : Theme.raised
    border.color: Theme.dim
    Accessible.role: Accessible.Indicator
    Accessible.name: position.valid ? position.scoreName : qsTr("Noch keine Bewertung")

    Behavior on white {
        NumberAnimation { duration: Theme.duration; easing.type: Easing.OutCubic }
    }

    Rectangle {
        id: fill

        readonly property real share: root.white

        visible: root.known
        x: 1 + (root.horizontal && root.flipped ? (root.width - 2) * (1 - share) : 0)
        y: 1 + (!root.horizontal && !root.flipped ? (root.height - 2) * (1 - share) : 0)
        width: root.horizontal ? (root.width - 2) * share : root.width - 2
        height: root.horizontal ? root.height - 2 : (root.height - 2) * share
        radius: 3
        color: Theme.barWhite
    }
    AppText {
        // Without a sign, because the side of the number says the same.
        text: !root.position.valid ? ""
            : root.position.scoreText.endsWith("M0") ? (root.whiteIsBetter ? "1-0" : "0-1") : root.position.scoreText.replace(/^[+-]/, "")
        x: root.horizontal ? (root.numberAtStart ? 6 : root.width - width - 6) : 1
        y: root.horizontal ? 0 : (root.numberAtStart ? 4 : root.height - height - 4)
        width: root.horizontal ? Math.min(implicitWidth, root.width / 2) : root.width - 2
        height: root.horizontal ? root.height : implicitHeight
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        color: root.whiteIsBetter ? Theme.barBlackInk : Theme.barWhite
        font.pixelSize: Math.min(Theme.px(12), 18)
        font.weight: Font.ExtraBold
        wrapMode: Text.NoWrap
        fontSizeMode: Text.HorizontalFit
        minimumPixelSize: 8
        Accessible.ignored: true
    }
}
