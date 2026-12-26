// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// Loads a game from Chess.com, text or file, and saves the current one.
Item {
    id: root

    required property Commands commands
    property bool canSave: true
    property bool canGoBack: false
    property bool stacked: false
    // Height that the keyboard on the screen takes away
    property real covered: 0
    // The games of a player instead of the field for the input
    property bool showsResults: false
    // Shows itself that a game is being fetched
    readonly property bool showsInput: page.visible
    readonly property bool filterOpen: search.filterOpen

    signal back
    signal lostDeletionRequested

    function focusInput() {
        showsResults = false;
        input.forceActiveFocus(Qt.TabFocusReason);
    }
    function leaveResults() {
        GameLoader.cancel();
        showsResults = false;
    }
    function openFilter() {
        showsResults = true;
        search.openFilter();
    }
    function closeFilter() {
        search.closeFilter();
    }

    GameChoice {
        id: choice

        anchors { fill: parent; margins: 12 }
        visible: GameLoader.choices.count > 0
    }
    UsernameQuestion {
        id: question

        anchors.fill: parent
        visible: !choice.visible && GameLoader.usernameNeeded
    }
    SearchPage {
        id: search

        anchors { fill: parent; margins: 12 }
        visible: !choice.visible && !question.visible && root.showsResults
        stacked: root.stacked
        covered: root.covered
        onBack: root.leaveResults()
    }

    ScrollPage {
        id: page

        anchors.fill: parent
        visible: !choice.visible && !question.visible && !root.showsResults
        canGoBack: root.canGoBack
        title: qsTr("Partie laden")
        onBack: root.back()

        AppText {
            Layout.fillWidth: true
            text: qsTr("Benutzername, Partie-Link, PGN oder FEN")
            font.weight: Font.DemiBold
        }
        ScrollView {
            Layout.fillWidth: true
            Layout.preferredHeight: Theme.px(108)

            background: Rectangle {
                radius: Theme.radius
                color: Theme.window
                border.color: input.activeFocus ? Theme.focus : Theme.dim
                border.width: input.activeFocus ? 2 : 1
            }

            TextArea {
                id: input

                function submitLine(event: var) {
                    event.accepted = (event.modifiers & Qt.ControlModifier) || GameLoader.isSingleLine(text);
                    if (event.accepted)
                        GameLoader.loadText(text);
                }

                textFormat: TextEdit.PlainText
                color: Theme.ink
                selectionColor: Theme.accent
                selectedTextColor: Theme.accentInk
                placeholderText: "https://www.chess.com/game/live/…"
                placeholderTextColor: Theme.dim
                font.pixelSize: Theme.px(15)
                wrapMode: TextEdit.Wrap
                inputMethodHints: Qt.ImhNoPredictiveText | Qt.ImhNoAutoUppercase
                background: null
                // Otherwise the keyboard could never leave the field.
                KeyNavigation.priority: KeyNavigation.BeforeItem
                KeyNavigation.tab: load
                Keys.onReturnPressed: event => submitLine(event)
                Keys.onEnterPressed: event => submitLine(event)
                Accessible.name: qsTr("Benutzername, Partie-Link, PGN oder FEN")
                onTextChanged: GameLoader.dismissMessages()
            }
        }
        AppText {
            Layout.fillWidth: true
            text: GameLoader.busy ? GameLoader.waitText || GameLoader.busyText : GameLoader.error || GameLoader.describe(input.text)
            color: GameLoader.error ? Theme.warning : Theme.dim
            font.pixelSize: Theme.px(14)
            Accessible.role: GameLoader.error ? Accessible.AlertMessage : Accessible.StaticText
            Accessible.name: text
        }
        AppButton {
            id: load

            Layout.fillWidth: true
            primary: !GameLoader.busy
            text: GameLoader.busy ? qsTr("Abbrechen") : qsTr("Laden")
            onClicked: {
                if (GameLoader.busy)
                    GameLoader.cancel();
                else
                    GameLoader.loadText(input.text);
            }
        }
        RecentPlayers {
            Layout.fillWidth: true
            onChosen: name => GameLoader.loadText("@" + name)
        }
        AppButton {
            Layout.fillWidth: true
            visible: PlayerSearch.player && !PlayerSearch.wrongName
            text: qsTr("Zurück zu den Partien von %1").arg(PlayerSearch.player)
            onClicked: root.showsResults = true
        }
        AppButton {
            Layout.fillWidth: true
            Layout.topMargin: 10
            text: qsTr("PGN-Datei öffnen")
            enabled: root.commands.open.enabled
            onClicked: root.commands.open.trigger()
        }
        AppButton {
            Layout.fillWidth: true
            text: qsTr("Aus Zwischenablage laden")
            onClicked: GameLoader.loadClipboard()
        }
        AppButton {
            Layout.fillWidth: true
            text: qsTr("Beispielpartie laden")
            onClicked: GameLoader.loadExample()
        }
        LostGames {
            Layout.fillWidth: true
            Layout.topMargin: 10
            onDeletionRequested: root.lostDeletionRequested()
        }

        AppText {
            Layout.fillWidth: true
            Layout.topMargin: 10
            text: qsTr("Aktuelle Partie")
            font.pixelSize: Theme.px(18)
            font.weight: Font.ExtraBold
            Accessible.role: Accessible.Heading
            Accessible.name: text
        }
        AppButton {
            Layout.fillWidth: true
            visible: root.canSave
            text: GameSession.ownsFile ? qsTr("In „%1“ speichern").arg(GameSession.fileName) : qsTr("Als PGN speichern")
            onClicked: root.commands.save.trigger()
        }
        AppButton {
            Layout.fillWidth: true
            text: qsTr("PGN kopieren")
            onClicked: root.commands.copy.trigger()
        }
        AppButton {
            Layout.fillWidth: true
            text: qsTr("Neue Partie")
            enabled: root.commands.newGame.enabled
            onClicked: root.commands.newGame.trigger()
        }
    }
}
