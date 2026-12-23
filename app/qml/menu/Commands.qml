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

    signal openRequested
    signal saveRequested
    signal inputRequested
    signal resultsRequested
    signal filterRequested
    signal appearanceRequested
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
