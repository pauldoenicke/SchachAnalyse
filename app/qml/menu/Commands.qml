// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Controls.Basic

// Everything the user can do, shared by menu, shortcuts and buttons.
QtObject {
    id: root

    // Single keys belong to an open menu or dialog.
    property bool listening: true
    // While a question is open, no shortcut works.
    property bool blocked: false
    // Who sits at the lower side of the board: 0 for White, 1 for Black
    property int bottomSide: 0
    // Only the desktop app can add versions of Stockfish.
    property bool canAddEngines: false

    signal openRequested
    signal saveRequested
    signal inputRequested
    signal resultsRequested
    signal filterRequested
    signal appearanceRequested
    signal analysisSettingsRequested
    signal stockfishRequested
    signal fullScreenRequested
    signal quitRequested
    signal flipRequested

    readonly property Command newGame: Command {
        text: qsTr("Neue Partie")
        keys: StandardKey.New
        listening: !root.blocked
        onTriggered: GameSession.newGame()
    }
    readonly property Command open: Command {
        text: qsTr("PGN öffnen …")
        keys: StandardKey.Open
        listening: !root.blocked
        onTriggered: root.openRequested()
    }
    readonly property Command input: Command {
        text: qsTr("Name, Link, PGN oder FEN eingeben …")
        keys: "Ctrl+L"
        listening: !root.blocked
        onTriggered: root.inputRequested()
    }
    readonly property Command paste: Command {
        text: qsTr("Aus Zwischenablage laden")
        keys: StandardKey.Paste
        listening: root.listening
        onTriggered: GameLoader.loadClipboard()
    }
    readonly property Command results: Command {
        text: qsTr("Gefundene Partien")
        keys: "Ctrl+G"
        listening: !root.blocked
        enabled: PlayerSearch.player
        onTriggered: root.resultsRequested()
    }
    readonly property Command filter: Command {
        text: qsTr("Partien filtern …")
        keys: StandardKey.Find
        listening: !root.blocked
        enabled: PlayerSearch.player
        onTriggered: root.filterRequested()
    }
    readonly property Command save: Command {
        text: qsTr("Als PGN speichern …")
        keys: StandardKey.Save
        listening: !root.blocked
        onTriggered: root.saveRequested()
    }
    readonly property Command copy: Command {
        text: qsTr("PGN kopieren")
        keys: "Ctrl+Shift+C"
        listening: !root.blocked
        onTriggered: GameSaver.copy()
    }
    readonly property Command quit: Command {
        text: qsTr("Beenden")
        keys: "Ctrl+Q"
        listening: !root.blocked
        onTriggered: root.quitRequested()
    }

    readonly property Command toStart: Command {
        text: qsTr("Zum Anfang")
        icon.source: "qrc:/icons/navigation/first.svg"
        keys: "Home"
        listening: root.listening
        enabled: !GameSession.atStart
        onTriggered: GameSession.goToStart()
    }
    readonly property Command back: Command {
        text: qsTr("Zug zurück")
        icon.source: "qrc:/icons/navigation/previous.svg"
        keys: "Left"
        listening: root.listening
        enabled: !GameSession.atStart
        onTriggered: GameSession.goBack()
    }
    readonly property Command forward: Command {
        text: qsTr("Zug vor")
        icon.source: "qrc:/icons/navigation/next.svg"
        keys: "Right"
        listening: root.listening
        enabled: !GameSession.atEnd
        onTriggered: GameSession.goForward()
    }
    readonly property Command toEnd: Command {
        text: qsTr("Zum Ende")
        icon.source: "qrc:/icons/navigation/last.svg"
        keys: "End"
        listening: root.listening
        enabled: !GameSession.atEnd
        onTriggered: GameSession.goToEnd()
    }

    // Nothing about the evaluation works while it is locked.
    readonly property bool canAnalyze: !GameAnalysis.locked

    readonly property Command analyze: Command {
        readonly property bool single: GameAnalysis.positionCount === 1

        text: GameAnalysis.state === GameAnalysis.Running ? qsTr("Analyse anhalten")
            : GameAnalysis.outdated ? qsTr("Neu analysieren")
            : GameAnalysis.state === GameAnalysis.Paused ? qsTr("Analyse fortsetzen")
            : GameAnalysis.state === GameAnalysis.Failed ? qsTr("Erneut versuchen")
            : single ? qsTr("Stellung bewerten") : qsTr("Partie analysieren")
        icon.source: "qrc:/icons/analysis/" + (GameAnalysis.state === GameAnalysis.Running ? "pause" : "start") + ".svg"
        keys: "A"
        listening: root.listening
        enabled: root.canAnalyze && (GameAnalysis.state !== GameAnalysis.Finished || GameAnalysis.outdated) && !(single && GameAnalysis.followsBoard)
        onTriggered: {
            if (GameAnalysis.state === GameAnalysis.Running) {
                GameAnalysis.pause();
                return;
            }
            // Without classes, the variations are what there is to see.
            if (!GameAnalysis.rated)
                GameAnalysis.followsBoard = true;
            if (!single)
                GameAnalysis.start();
        }
    }
    // Moves that decide the game, or only the weak ones of the lower side. Begins again after the last one.
    // From moves tried out, it continues behind the move of the game that was shown last.
    readonly property Command keyMove: Command {
        readonly property bool own: AnalysisSettings.onlyOwnMistakes
        // -1 if there is none. The one on the board if it is the only one.
        readonly property int node: available && GameAnalysis.evaluatedCount > 0
            ? GameAnalysis.moves.next(GameSession.lastPlayedNode, own ? root.bottomSide : -1, own ? MoveClasses.weak : MoveClasses.important) : -1
        readonly property string explanation: own ? qsTr("Springt zum nächsten schwachen Zug von %1.").arg(sideName)
                                                  : qsTr("Springt zum nächsten brillanten, großartigen oder schwachen Zug.")
        readonly property string sideName: root.bottomSide === 0 ? qsTr("Weiß") : qsTr("Schwarz")
        // Why it is disabled
        readonly property string problem: {
            if (enabled)
                return "";
            if (GameAnalysis.state === GameAnalysis.Idle)
                return qsTr("Schlüsselzüge gibt es erst nach der Analyse.");
            if (GameAnalysis.evaluatedCount < GameAnalysis.positionCount)
                return own ? qsTr("Noch ist kein weiterer schwacher Zug von %1 bekannt.").arg(sideName)
                           : qsTr("Noch ist kein weiterer Schlüsselzug bekannt.");
            if (node >= 0)
                return own ? qsTr("Das ist der einzige schwache Zug von %1.").arg(sideName)
                           : qsTr("Das ist der einzige Schlüsselzug dieser Partie.");
            return own ? qsTr("%1 hat keinen schwachen Zug gemacht.").arg(sideName)
                       : qsTr("Diese Partie hat keinen Schlüsselzug.");
        }
        // The same for a button on a phone, where two lines have to be enough
        readonly property string briefProblem: {
            if (!problem)
                return "";
            if (GameAnalysis.state === GameAnalysis.Idle)
                return qsTr("Erst nach der Analyse");
            if (GameAnalysis.evaluatedCount < GameAnalysis.positionCount)
                return own ? qsTr("Bisher kein schwacher Zug") : qsTr("Bisher kein Schlüsselzug");
            if (node >= 0)
                return own ? qsTr("Einziger schwacher Zug") : qsTr("Einziger Schlüsselzug");
            return own ? qsTr("Kein schwacher Zug von %1").arg(sideName) : qsTr("Kein Schlüsselzug");
        }

        text: qsTr("Nächster Schlüsselzug")
        keys: "N"
        listening: root.listening
        // Open games and plain positions have no classes.
        available: root.canAnalyze && GameAnalysis.rated
        enabled: node >= 0 && node !== GameSession.currentNode
        onTriggered: GameSession.goTo(node)
    }
    readonly property Command lines: Command {
        text: GameAnalysis.followsBoard ? qsTr("Varianten ausblenden") : qsTr("Varianten anzeigen")
        keys: "V"
        listening: root.listening
        enabled: root.canAnalyze
        onTriggered: GameAnalysis.followsBoard = !GameAnalysis.followsBoard
    }
    readonly property Command bestMove: Command {
        text: BestMove.shown ? qsTr("Besten Zug ausblenden") : qsTr("Besten Zug zeigen")
        icon.source: "qrc:/icons/analysis/best-move.svg"
        keys: "B"
        listening: root.listening
        enabled: root.canAnalyze
        onTriggered: BestMove.shown = !BestMove.shown
    }
    readonly property Command bar: Command {
        text: AnalysisSettings.showsBar ? qsTr("Bewertungsbalken ausblenden") : qsTr("Bewertungsbalken anzeigen")
        keys: "W"
        listening: root.listening
        enabled: root.canAnalyze
        onTriggered: AnalysisSettings.showsBar = !AnalysisSettings.showsBar
    }
    readonly property Command analysisSettings: Command {
        text: qsTr("Analyse einstellen …")
        icon.source: "qrc:/icons/analysis/settings.svg"
        keys: "Ctrl+Shift+A"
        listening: !root.blocked
        enabled: root.canAnalyze
        onTriggered: root.analysisSettingsRequested()
    }
    readonly property Command stockfish: Command {
        text: qsTr("Stockfish-Versionen …")
        keys: "Ctrl+E"
        listening: !root.blocked
        enabled: root.canAnalyze && root.canAddEngines
        onTriggered: root.stockfishRequested()
    }

    readonly property Command flip: Command {
        text: qsTr("Brett drehen")
        icon.source: "qrc:/icons/navigation/flip.svg"
        keys: "F"
        listening: root.listening
        onTriggered: root.flipRequested()
    }
    readonly property Command draw: Command {
        text: qsTr("Zeichenmodus")
        icon.source: "qrc:/icons/drawing/draw.svg"
        keys: "Z"
        listening: root.listening
        checkable: true
    }
    readonly property Command fullScreen: Command {
        text: qsTr("Vollbild")
        keys: StandardKey.FullScreen
        listening: !root.blocked
        onTriggered: root.fullScreenRequested()
    }
    readonly property Command appearance: Command {
        text: qsTr("Aussehen …")
        keys: "Ctrl+,"
        listening: !root.blocked
        onTriggered: root.appearanceRequested()
    }
}
