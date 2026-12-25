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
    // Phones and browsers neither have files that stay in their place nor further versions of Stockfish.
    property bool desktop: false

    signal openRequested
    signal saveRequested
    signal saveAsRequested
    signal inputRequested
    signal friendRequested
    // The finished game on the board shall be presented to a friend.
    signal presentRequested
    signal friendSettingsRequested
    // The finished game would be lost, because an earlier one with unsaved moves comes back.
    signal leavingRequested
    // resign or leave
    signal givingUpRequested(what: string)
    signal resultsRequested
    signal filterRequested
    signal appearanceRequested
    signal analysisSettingsRequested
    signal stockfishRequested
    // coach, moves or overview
    signal tabRequested(name: string)
    signal fullScreenRequested
    signal quitRequested
    signal flipRequested

    // During a game against a friend, no other one takes its place. While a question about the game is open, nothing
    // may change what it is about, also not from the menu of macOS, which stays usable.
    readonly property bool canLoad: !GameAnalysis.locked && !blocked

    readonly property Command newGame: Command {
        text: qsTr("Neue Partie")
        keys: StandardKey.New
        listening: !root.blocked
        enabled: root.canLoad
        onTriggered: GameSession.newGame()
    }
    readonly property Command open: Command {
        text: qsTr("PGN öffnen …")
        keys: StandardKey.Open
        listening: !root.blocked
        enabled: root.canLoad
        onTriggered: root.openRequested()
    }
    readonly property Command input: Command {
        text: qsTr("Name, Link, PGN oder FEN eingeben …")
        keys: "Ctrl+L"
        listening: !root.blocked
        enabled: root.canLoad
        onTriggered: root.inputRequested()
    }
    readonly property Command paste: Command {
        text: qsTr("Aus Zwischenablage laden")
        keys: StandardKey.Paste
        listening: root.listening
        // The friend may have sent another invitation during the game.
        enabled: root.canLoad || (FriendGame.expectsText && !root.blocked)
        onTriggered: GameLoader.loadClipboard()
    }
    readonly property Command example: Command {
        text: qsTr("Beispielpartie laden")
        keys: "Ctrl+B"
        listening: !root.blocked
        enabled: root.canLoad
        onTriggered: GameLoader.loadExample()
    }
    // Rarely needed and next to the list, so without a shortcut
    readonly property Command clearRecentGames: Command {
        text: qsTr("Liste leeren")
        enabled: !root.blocked
        keys: ""
        onTriggered: RecentGames.clear()
    }
    readonly property Command results: Command {
        text: qsTr("Gefundene Partien")
        keys: "Ctrl+G"
        listening: !root.blocked
        enabled: PlayerSearch.player && root.canLoad
        onTriggered: root.resultsRequested()
    }
    readonly property Command filter: Command {
        text: qsTr("Partien filtern …")
        keys: StandardKey.Find
        listening: !root.blocked
        enabled: PlayerSearch.player && root.canLoad
        onTriggered: root.filterRequested()
    }
    readonly property Command save: Command {
        text: GameSession.ownsFile ? qsTr("Speichern") : qsTr("Als PGN speichern …")
        keys: StandardKey.Save
        listening: !root.blocked
        onTriggered: root.saveRequested()
    }
    readonly property Command saveAs: Command {
        text: qsTr("Speichern unter …")
        keys: StandardKey.SaveAs
        listening: !root.blocked
        available: root.desktop
        enabled: available && !root.blocked
        onTriggered: root.saveAsRequested()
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
        available: root.desktop
        enabled: available && !root.blocked
        onTriggered: root.quitRequested()
    }

    readonly property Command toStart: Command {
        text: qsTr("Zum Anfang")
        icon.source: "qrc:/icons/navigation/first.svg"
        keys: "Home"
        listening: root.listening
        enabled: !GameSession.atStart && !GameSession.steered
        onTriggered: GameSession.goToStart()
    }
    readonly property Command back: Command {
        text: qsTr("Zug zurück")
        icon.source: "qrc:/icons/navigation/previous.svg"
        keys: "Left"
        listening: root.listening
        enabled: !GameSession.atStart && !GameSession.steered
        onTriggered: GameSession.goBack()
    }
    readonly property Command forward: Command {
        text: qsTr("Zug vor")
        icon.source: "qrc:/icons/navigation/next.svg"
        keys: "Right"
        listening: root.listening
        enabled: !GameSession.atEnd && !GameSession.steered
        onTriggered: GameSession.goForward()
    }
    readonly property Command toEnd: Command {
        text: qsTr("Zum Ende")
        icon.source: "qrc:/icons/navigation/last.svg"
        keys: "End"
        listening: root.listening
        enabled: !GameSession.atEnd && !GameSession.steered
        onTriggered: GameSession.goToEnd()
    }
    readonly property Command backToGame: Command {
        text: qsTr("Zurück zur Partie")
        keys: "P"
        listening: root.listening
        enabled: GameSession.currentNode !== GameSession.lastPlayedNode && !GameSession.steered
        onTriggered: GameSession.returnToGame()
    }

    readonly property Command playFriend: Command {
        text: qsTr("Mit Freund spielen …")
        keys: "Ctrl+R"
        listening: !root.blocked
        enabled: !root.blocked
        onTriggered: root.friendRequested()
    }
    readonly property Command copyInvitation: Command {
        text: FriendGame.copyAction || qsTr("Einladung kopieren")
        keys: "Ctrl+Shift+E"
        listening: !root.blocked
        enabled: FriendGame.outgoing && !root.blocked
        onTriggered: FriendGame.copyOutgoing()
    }
    readonly property bool canPlay: FriendGame.state === FriendGame.Playing && FriendGame.connected && !FriendGame.resigning && !blocked
    // Accepts one as well
    readonly property Command offerDraw: Command {
        text: FriendGame.friendOffersDraw ? qsTr("Remis annehmen") : qsTr("Remis anbieten")
        icon.source: "qrc:/icons/search/draw.svg"
        keys: "Ctrl+D"
        listening: !root.blocked
        enabled: root.canPlay && !FriendGame.drawOffered
        onTriggered: FriendGame.agreeToDraw()
    }
    readonly property Command declineDraw: Command {
        text: qsTr("Remis ablehnen")
        keys: "Ctrl+Shift+D"
        listening: !root.blocked
        enabled: root.canPlay && FriendGame.friendOffersDraw
        onTriggered: FriendGame.declineDraw()
    }
    readonly property Command claimDraw: Command {
        text: qsTr("Remis beanspruchen")
        keys: "Ctrl+Shift+B"
        listening: !root.blocked
        enabled: root.canPlay && FriendGame.canClaimDraw
        onTriggered: FriendGame.claimDraw()
    }
    readonly property Command resign: Command {
        text: qsTr("Aufgeben …")
        icon.source: "qrc:/icons/friend/resign.svg"
        keys: "Ctrl+Shift+G"
        listening: !root.blocked
        enabled: root.canPlay
        onTriggered: root.givingUpRequested("resign")
    }
    readonly property Command rematch: Command {
        text: FriendGame.wantsRematch ? qsTr("Warte auf deinen Freund …")
            : FriendGame.friendWantsRematch ? qsTr("Revanche annehmen") : qsTr("Revanche")
        keys: "Ctrl+Shift+R"
        listening: !root.blocked
        enabled: FriendGame.state === FriendGame.Over && FriendGame.friendPresent && !FriendGame.wantsRematch && !root.blocked
        onTriggered: FriendGame.agreeToRematch()
    }
    // While the connection works, a running game is resigned instead.
    readonly property Command leaveRoom: Command {
        text: FriendGame.playing ? qsTr("Partie verlassen …") : !FriendGame.roomOpen ? qsTr("Neue Partie mit einem Freund")
            : FriendGame.host ? qsTr("Raum schließen") : qsTr("Raum verlassen")
        keys: "Ctrl+Shift+L"
        listening: !root.blocked
        enabled: ![FriendGame.Lobby, FriendGame.Elsewhere].includes(FriendGame.state) && !root.canPlay && !FriendGame.takenOver && !root.blocked
        onTriggered: {
            if (FriendGame.playing)
                root.givingUpRequested("leave");
            else if (GameSession.coversMoves && GameSession.modified)
                root.leavingRequested();
            else
                FriendGame.leave();
        }
    }
    readonly property Command friendSettings: Command {
        text: qsTr("Mit Freund einstellen …")
        keys: "Ctrl+Shift+N"
        listening: !root.blocked
        enabled: !root.blocked
        onTriggered: root.friendSettingsRequested()
    }

    // Only finished games, and never during a game against a friend
    readonly property Command present: Command {
        text: qsTr("Präsentieren …")
        keys: "Ctrl+Shift+P"
        listening: !root.blocked
        enabled: !FriendGame.presentProblem && !root.blocked
        onTriggered: root.presentRequested()
    }
    // After a game, with the friend who is still in the room
    readonly property Command presentTogether: Command {
        text: qsTr("Gemeinsam analysieren")
        keys: "Ctrl+Shift+T"
        listening: !root.blocked
        enabled: Presentation.canStart && !root.blocked
        onTriggered: Presentation.start()
    }
    readonly property Command steer: Command {
        text: Presentation.role === Presentation.Leading ? qsTr("Steuerung übergeben") : qsTr("Steuerung übernehmen")
        keys: "Ctrl+Shift+U"
        listening: !root.blocked
        enabled: Presentation.active && Presentation.connected && !root.blocked
        onTriggered: {
            if (Presentation.role === Presentation.Leading)
                Presentation.handOver();
            else
                Presentation.takeControl();
        }
    }
    readonly property Command lookAround: Command {
        text: Presentation.role === Presentation.LookingAround ? qsTr("Wieder folgen") : qsTr("Frei umsehen")
        keys: "Ctrl+Shift+F"
        listening: !root.blocked
        enabled: [Presentation.Following, Presentation.LookingAround].includes(Presentation.role) && !root.blocked
        onTriggered: {
            if (Presentation.role === Presentation.LookingAround)
                Presentation.followAgain();
            else
                Presentation.lookAround();
        }
    }
    readonly property Command endPresentation: Command {
        text: qsTr("Präsentation beenden")
        keys: "Ctrl+Shift+X"
        listening: !root.blocked
        enabled: Presentation.active && !root.blocked
        onTriggered: Presentation.end()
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
        enabled: root.canAnalyze && GameAnalysis.possible && (GameAnalysis.state !== GameAnalysis.Finished || GameAnalysis.outdated) && !(single && GameAnalysis.followsBoard)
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
        enabled: node >= 0 && node !== GameSession.currentNode && !GameSession.steered
        onTriggered: GameSession.goTo(node)
    }
    // Tries out what would have been better.
    readonly property Command betterMove: Command {
        text: qsTr("Besseren Zug zeigen")
        keys: "Shift+B"
        listening: root.listening
        enabled: root.canAnalyze && !root.blocked && BestMove.kind === BestMove.Instead && !GameSession.steered
        onTriggered: GameSession.follow(BestMove.path)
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
    readonly property Command coach: Command {
        text: qsTr("Coach zeigen")
        keys: "C"
        listening: root.listening
        enabled: root.canAnalyze
        onTriggered: root.tabRequested("coach")
    }
    readonly property Command moves: Command {
        text: qsTr("Zugliste zeigen")
        keys: "L"
        listening: root.listening
        onTriggered: root.tabRequested("moves")
    }
    readonly property Command overview: Command {
        text: qsTr("Übersicht zeigen")
        keys: "U"
        listening: root.listening
        enabled: root.canAnalyze
        onTriggered: root.tabRequested("overview")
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
        available: root.desktop
        enabled: root.canAnalyze && available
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
        // While the board follows a presentation, the drawings are those of the leader.
        enabled: !GameSession.drawing.frozen
        onEnabledChanged: if (!enabled) checked = false
    }
    readonly property Command clearDrawing: Command {
        text: qsTr("Alle Markierungen löschen")
        keys: "Shift+Z"
        listening: root.listening
        enabled: !GameSession.drawing.empty && !GameSession.drawing.frozen
        onTriggered: GameSession.drawing.clear()
    }
    readonly property Command fullScreen: Command {
        text: qsTr("Vollbild")
        // Qt knows no key for it on every Linux desktop.
        keys: Qt.platform.os === "osx" ? StandardKey.FullScreen : "F11"
        listening: !root.blocked
        available: root.desktop
        enabled: available
        onTriggered: root.fullScreenRequested()
    }
    readonly property Command appearance: Command {
        text: qsTr("Aussehen …")
        keys: "Ctrl+,"
        listening: !root.blocked
        onTriggered: root.appearanceRequested()
    }
}
