// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Layouts

// Everything about the game next to or below the board: moves, controls and the results of the analysis.
// On narrow windows the controls are at the bottom, where the thumb is.
GridLayout {
    id: root

    required property Commands commands
    property bool controlsAtBottom: false
    property bool drawingMode: false
    // Way back to the results of the search
    property bool offersResults: false
    property alias drawingColor: tools.color
    // Only moves and controls fit below the board. The rest is shown instead of the board.
    property bool tight: false
    property bool coversBoard: false

    readonly property bool locked: GameAnalysis.locked
    // Graph, variations and moves fit below each other.
    readonly property bool roomy: !tight && height >= Theme.px(520)
    // Enough for the coach as well. Otherwise he has a tab.
    readonly property bool spacious: roomy && height >= Theme.px(640)
    readonly property bool showsCoach: !locked && (spacious || tab === "coach")
    // What the arrow for the best move means is in view.
    readonly property bool explainsBestMove: coachPanel.visible || verdict.visible || note.visible
    // Moves only on their own if the rest has no space
    readonly property bool movesOnly: locked || (tight && !coversBoard)
    property string chosenTab: "moves"
    readonly property string tab: movesOnly ? "moves"
        : tabs.some(entry => entry.name === chosenTab) ? chosenTab : coversBoard ? "overview" : "moves"
    readonly property var tabs: [
        { name: "coach", text: qsTr("Coach"), shown: !spacious },
        { name: "moves", text: qsTr("Züge"), shown: !coversBoard },
        { name: "lines", text: qsTr("Varianten"), shown: !roomy },
        { name: "overview", text: qsTr("Übersicht"), shown: true }
    ].filter(entry => entry.shown)

    // Space that the presentation takes above everything else
    readonly property real barHeight: bar.visible ? bar.implicitHeight + 10 : 0

    // A finger or the mouse is choosing a move in the graph.
    property bool choosing: false

    signal coverRequested
    signal back

    // coach, moves or overview. Does nothing if it is in view anyway.
    function show(tab: string) {
        if (tabs.some(entry => entry.name === tab))
            chosenTab = tab;
    }

    columns: 1
    rowSpacing: roomy ? 10 : 6

    // Always in view while it runs, also when the rest has no space
    PresentationBar {
        id: bar

        Layout.row: 0
        Layout.fillWidth: true
        commands: root.commands
    }
    MessageBox {
        Layout.row: 1
        Layout.fillWidth: true
        Layout.maximumHeight: Math.max(Theme.touchSize, root.height * 0.35)
        visible: text
        text: GameLoader.notice
        onDismissed: GameLoader.dismissMessages()
    }
    // Otherwise nobody would know why everything about the evaluation is missing.
    HintText {
        Layout.row: 2
        visible: FriendGame.state === FriendGame.Elsewhere && root.height >= Theme.px(230)
        text: qsTr("Solange du in einem anderen Fenster gegen einen Freund spielst, ist die Analyse auch hier gesperrt.")
    }
    AppButton {
        Layout.row: 2
        Layout.fillWidth: true
        visible: root.offersResults && root.height >= Theme.px(230)
        text: qsTr("Zurück zur Partieliste")
        onClicked: root.commands.results.trigger()
    }
    RowLayout {
        Layout.row: 3
        Layout.fillWidth: true
        visible: root.coversBoard
        spacing: 4

        IconButton {
            text: qsTr("Zurück zum Brett")
            icon.source: "qrc:/icons/navigation/previous.svg"
            onClicked: root.back()
        }
        AppText {
            Layout.fillWidth: true
            text: qsTr("Analyse")
            font.pixelSize: Theme.px(18)
            font.weight: Font.ExtraBold
            wrapMode: Text.NoWrap
            Accessible.role: Accessible.Heading
            Accessible.name: text
        }
        IconButton {
            action: root.commands.bestMove
            primary: BestMove.shown
        }
        IconButton {
            action: root.commands.analysisSettings
        }
    }
    CoachPanel {
        id: coachPanel

        Layout.row: 4
        Layout.fillWidth: true
        visible: root.spacious && !root.locked
    }
    RowLayout {
        Layout.row: 5
        Layout.fillWidth: true
        // With little space, overview and variations need it more.
        visible: !root.movesOnly && (root.roomy || root.coversBoard || status.needed || ["coach", "moves"].includes(root.tab))
        spacing: 8

        ColumnLayout {
            Layout.fillWidth: true
            Layout.alignment: Qt.AlignVCenter
            spacing: 10

            CoachButtons {
                Layout.fillWidth: true
                Layout.fillHeight: false
                visible: root.spacious && needed
                commands: root.commands
            }
            MoveVerdict {
                id: verdict

                Layout.fillWidth: true
                visible: !root.spacious && (!status.visible || (root.roomy && GameAnalysis.position.valid))
            }
            AnalysisStatus {
                id: status

                Layout.fillWidth: true
                visible: needed && !(root.spacious && idle && !failed)
                commands: root.commands
            }
        }
        IconButton {
            Layout.alignment: Qt.AlignTop
            visible: !root.coversBoard
            action: root.commands.bestMove
            primary: BestMove.shown
        }
        IconButton {
            Layout.alignment: Qt.AlignTop
            visible: !root.coversBoard
            action: root.commands.analysisSettings
        }
    }
    Loader {
        id: graph

        Layout.row: 6
        Layout.fillWidth: true
        // Only the graph that is shown calculates anything.
        active: root.visible && root.roomy && !root.locked && GameAnalysis.positionCount > 1 && GameAnalysis.evaluatedCount > 1
        visible: active
        sourceComponent: EvaluationGraph { onPressedChanged: root.choosing = pressed }
    }
    MoveControls {
        Layout.row: root.controlsAtBottom ? 12 : 7
        Layout.fillWidth: true
        visible: !root.coversBoard
        commands: root.commands
        offersAnalysis: root.tight && !root.locked
        onAnalysisRequested: root.coverRequested()
    }
    DrawingTools {
        id: tools

        Layout.row: root.controlsAtBottom ? 11 : 8
        Layout.fillWidth: true
        visible: root.drawingMode && !root.coversBoard
        showHint: root.roomy
    }
    PanelTabs {
        Layout.row: 9
        Layout.fillWidth: true
        visible: !root.movesOnly
        tabs: root.tabs
        current: root.tab
        onChosen: name => root.chosenTab = name
    }
    ColumnLayout {
        id: results

        Layout.row: 10
        Layout.fillWidth: true
        Layout.fillHeight: true
        spacing: 6

        BestMoveNote {
            id: note

            Layout.fillWidth: true
            // Nothing else says it, and there is still space for one move below.
            visible: BestMove.active && !root.coversBoard && !coachPanel.visible && !verdict.visible
                     && results.height >= implicitHeight + results.spacing + Math.max(Theme.touchSize, Theme.px(24))
        }

        // Above the moves only as high as necessary
        ScrollColumn {
            Layout.fillWidth: true
            Layout.fillHeight: root.tab === "lines"
            Layout.preferredHeight: root.tab === "lines" ? 0 : Math.min(contentHeight, root.height * 0.4)
            visible: !root.movesOnly && (root.tab === "lines" || (root.roomy && root.tab === "moves"))

            EngineLines {
                Layout.fillWidth: true
                commands: root.commands
                offersBestMove: !root.roomy && !root.coversBoard
            }
        }
        CoachBubble {
            Layout.fillWidth: true
            Layout.fillHeight: true
            visible: root.tab === "coach" && !root.locked
        }
        CoachButtons {
            Layout.fillWidth: true
            Layout.fillHeight: false
            // Always in view, while the text scrolls. Only the tools for drawing need the space more.
            visible: root.tab === "coach" && !root.locked && needed && (root.roomy || !tools.visible)
            compact: true
            commands: root.commands
        }
        MoveList {
            Layout.fillWidth: true
            Layout.fillHeight: true
            visible: root.tab === "moves"
        }
        GameOverview {
            Layout.fillWidth: true
            Layout.fillHeight: true
            visible: root.tab === "overview"
            commands: root.commands
            showsGraph: !root.roomy
            onChoosingChanged: root.choosing = choosing
        }
    }
    AppText {
        Layout.row: 13
        Layout.fillWidth: true
        visible: root.tab === "moves" && !root.controlsAtBottom && !root.drawingMode && !Theme.touchLayout && root.height >= Theme.px(740)
        text: qsTr("Rechtsklick markiert ein Feld, Rechtsklick und Ziehen zeichnet einen Pfeil. Umschalt, Alt oder Strg ändern die Farbe, ein Linksklick löscht alles.")
        color: Theme.dim
        font.pixelSize: Theme.px(14)
    }
}
