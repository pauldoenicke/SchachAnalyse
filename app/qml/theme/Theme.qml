// SPDX-License-Identifier: GPL-3.0-or-later
pragma Singleton
import QtQuick

// All colors, sizes and durations of the user interface.
QtObject {
    readonly property bool dark: Appearance.dark

    readonly property color window: Appearance.surfaces.window
    readonly property color side: Appearance.surfaces.side
    readonly property color panel: Appearance.surfaces.panel
    readonly property color raised: Appearance.surfaces.raised
    readonly property color hovered: Appearance.surfaces.hovered
    readonly property color ink: Appearance.surfaces.ink
    readonly property color dim: Appearance.surfaces.dim
    readonly property color line: Appearance.surfaces.line
    readonly property color warning: dark ? "#ffb4a8" : "#a3261c"
    readonly property color focus: dark ? "#6db3f2" : "#1f6fb5"
    readonly property color veil: "#aa000000"
    readonly property color veilInk: "#ffffff"

    readonly property color accent: Appearance.accent
    readonly property color accentInk: Appearance.inkOn(accent)
    // For thin lines, which need more contrast than areas
    readonly property color accentLine: Appearance.withContrast(Appearance.withContrast(accent, panel, 3), raised, 3)

    // Outcomes in lists. An icon and a text say the same.
    readonly property color win: Appearance.withContrast(Appearance.withContrast("#5f8f2f", panel, 3), raised, 3)
    readonly property color loss: Appearance.withContrast(Appearance.withContrast("#c4504a", panel, 3), raised, 3)

    // Evaluation bar, graph and accuracy show the sides in the same colors in every theme.
    readonly property color barWhite: "#ffffff"
    readonly property color barBlack: "#403d39"
    readonly property color barBlackInk: "#23211f"
    readonly property color barMiddle: "#8a8680"

    // In the order of MoveEvaluation.Class. The same colors as in assets/icons/classification
    readonly property list<color> moveClasses: ["#9a7350", "#1b8f87", "#4a7fb5", "#5f8f2f", "#5f8f2f", "#6c8f5e",
        "#b57a06", "#cf6a1a", "#c4504a", "#b92f29"]
    // Squares of the last move
    readonly property list<color> moveClassSquares: moveClasses.map((color, index) => [MoveEvaluation.Best,
        MoveEvaluation.Excellent, MoveEvaluation.Good].includes(index) ? "#adb0de30" : Qt.alpha(color, 0.6))
    // Frame around them, because the color of a class can be similar to that of the board
    readonly property list<color> moveClassLines: moveClasses.map(color => Qt.darker(color, 2.2))
    readonly property color bestMove: "#7a3fc0"
    readonly property color bestMoveLine: "#ffffff"
    // Squares and arrows that belong to the text of the coach
    readonly property color coach: "#1d3f5e"
    readonly property color coachLine: "#e6ffffff"

    readonly property color lightSquare: Appearance.lightSquares
    readonly property color darkSquare: Appearance.darkSquares
    readonly property color lastMove: "#7af5eb46"
    readonly property color selection: "#a6f5eb46"
    readonly property color selectionLine: "#8a7a00"
    readonly property color check: "#d9e01818"
    readonly property color checkLine: "#7d0000"
    readonly property color target: "#59000000"
    readonly property color targetLine: "#8cffffff"
    readonly property color boardFocus: "#10131a"
    readonly property color boardFocusLine: "#ffffff"
    readonly property color whitePlayer: "#fafaf8"
    readonly property color blackPlayer: "#3b3835"

    // Choices for the color of the squares
    readonly property var boards: [
        { text: qsTr("Grün"), light: "#ebecd3", dark: "#769455" },
        { text: qsTr("Holz"), light: "#ecd3ab", dark: "#ad7a50" },
        { text: qsTr("Blau"), light: "#e6ebef", dark: "#5b84a8" },
        { text: qsTr("Schiefer"), light: "#c9ccd0", dark: "#7b828c" },
        { text: qsTr("Violett"), light: "#ece6f3", dark: "#8672ae" },
        { text: qsTr("Koralle"), light: "#f6e2d8", dark: "#c9705c" }
    ]

    readonly property list<color> drawing: ["#eb6150", "#9fc13f", "#52b0dc", "#f0a53c"]
    readonly property list<string> drawingNames: [qsTr("Rot"), qsTr("Grün"), qsTr("Blau"), qsTr("Orange")]
    readonly property real drawingOpacity: 0.82
    // Frame of a marked square, because its color can be similar to that of the board or the last move
    readonly property color markLine: "#e6ffffff"

    readonly property int radius: 8
    // Smallest side of anything that can be tapped
    readonly property int touchSize: 44

    // Set by the window: operated with a finger, so dense lists get more space.
    property bool touchLayout: false

    readonly property real scale: Appearance.textSize / 100
    readonly property int duration: Application.styleHints.accessibility.motionPreference === Qt.MotionPreference.ReducedMotion ? 0 : 160

    function px(size: real): int {
        return Math.round(size * scale);
    }

    function piece(code: string): string {
        return "image://pieces/" + Appearance.pieceSet + "/" + code + "?" + PieceSets.revision;
    }
}
