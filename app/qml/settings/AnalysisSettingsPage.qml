// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts

// Level, display and engine of the analysis
ScrollPage {
    id: root

    required property Commands commands

    component Heading: AppText {
        Layout.fillWidth: true
        Layout.topMargin: 8
        font.weight: Font.Bold
        Accessible.role: Accessible.Heading
        Accessible.name: text
    }
    component Hint: AppText {
        Layout.fillWidth: true
        color: Theme.dim
        font.pixelSize: Theme.px(14)
    }
    // Numbers of which one applies
    component Numbers: Flow {
        id: numbers

        required property list<int> values
        required property int current
        property string unit: "%1"

        signal chosen(value: int)

        Layout.fillWidth: true
        spacing: 8

        Repeater {
            model: numbers.values

            ChoiceButton {
                required property int modelData

                text: numbers.unit.arg(modelData)
                chosen: numbers.current === modelData
                onClicked: numbers.chosen(modelData)
            }
        }
    }

    title: qsTr("Analyse einstellen")

    Heading { text: qsTr("Stufe") }
    LevelChoice { Layout.fillWidth: true }
    Hint {
        text: GameAnalysis.outdated ? qsTr("Die bisherigen Ergebnisse bleiben, bis du die Partie neu analysierst.")
                                    : qsTr("Die Zeit gilt für die geladene Partie. Eine laufende Analyse beginnt bei einer neuen Stufe von vorn.")
    }
    StartAgainButton {
        Layout.fillWidth: true
        commands: root.commands
    }

    Heading { text: qsTr("Anzeige") }
    SwitchRow {
        Layout.fillWidth: true
        text: qsTr("Bewertungsbalken")
        checked: AnalysisSettings.showsBar
        onToggled: root.commands.bar.trigger()
    }
    SwitchRow {
        Layout.fillWidth: true
        text: qsTr("Pfeil für den besten Zug")
        checked: BestMove.shown
        onToggled: root.commands.bestMove.trigger()
    }
    SwitchRow {
        Layout.fillWidth: true
        text: qsTr("Varianten")
        checked: GameAnalysis.followsBoard
        onToggled: root.commands.lines.trigger()
    }
    Hint { text: qsTr("Stockfish bewertet dann jede Stellung auf dem Brett, auch ohne Analyse der Partie.") }

    Heading { text: qsTr("Nächster Schlüsselzug") }
    Flow {
        Layout.fillWidth: true
        spacing: 8

        ChoiceButton {
            text: qsTr("Alle wichtigen Züge")
            chosen: !AnalysisSettings.onlyOwnMistakes
            onClicked: AnalysisSettings.onlyOwnMistakes = false
        }
        ChoiceButton {
            text: qsTr("Nur eigene Fehler")
            chosen: AnalysisSettings.onlyOwnMistakes
            onClicked: AnalysisSettings.onlyOwnMistakes = true
        }
    }
    Hint {
        text: AnalysisSettings.onlyOwnMistakes
            ? qsTr("Das sind Ungenauigkeiten, Fehler, verpasste Chancen und Patzer der Seite, die unten am Brett sitzt.")
            : qsTr("Das sind brillante und großartige Züge, Ungenauigkeiten, Fehler, verpasste Chancen und Patzer beider Seiten.")
    }

    Heading { text: qsTr("Zahl der Varianten") }
    Numbers {
        values: AnalysisSettings.lineCounts
        current: AnalysisSettings.lineCount
        onChosen: value => AnalysisSettings.lineCount = value
    }

    Heading {
        visible: AnalysisSettings.engines.length > 1
        text: qsTr("Stockfish")
    }
    Flow {
        Layout.fillWidth: true
        visible: AnalysisSettings.engines.length > 1
        spacing: 8

        Repeater {
            model: AnalysisSettings.engines

            ChoiceButton {
                required property engineChoice modelData

                text: modelData.text
                chosen: AnalysisSettings.engine === modelData.id
                onClicked: AnalysisSettings.engine = modelData.id
            }
        }
    }
    Hint {
        visible: GameAnalysis.download >= 0
        text: qsTr("Stockfish wird geladen, %1 %").arg(Math.floor(GameAnalysis.download * 100))
    }
    ProgressLine {
        Layout.fillWidth: true
        visible: GameAnalysis.download >= 0
        value: GameAnalysis.download
        Accessible.name: qsTr("Download von Stockfish")
    }

    Heading {
        visible: AnalysisSettings.threadChoices.length > 1
        text: qsTr("Rechenkerne")
    }
    Numbers {
        visible: AnalysisSettings.threadChoices.length > 1
        values: AnalysisSettings.threadChoices
        current: AnalysisSettings.threads
        onChosen: value => AnalysisSettings.threads = value
    }
    Heading { text: qsTr("Speicher") }
    Numbers {
        values: AnalysisSettings.memoryChoices
        current: AnalysisSettings.memory
        unit: qsTr("%1 MB")
        onChosen: value => AnalysisSettings.memory = value
    }
    Hint {
        text: (AnalysisSettings.gameEngines > 1
               ? qsTr("Damit bewertet die Analyse %1 Stellungen der Partie gleichzeitig.").arg(AnalysisSettings.gameEngines)
               : qsTr("Damit bewertet die Analyse eine Stellung der Partie nach der anderen."))
            + " " + qsTr("Das Ergebnis der Partie bleibt gleich, nur die Dauer ändert sich.")
    }

    // Only the desktop app contains this file.
    Loader {
        Layout.fillWidth: true
        active: root.commands.canAddEngines
        visible: active
        Component.onCompleted: if (active) setSource("../stockfish/StockfishLink.qml", { command: root.commands.stockfish })
    }
    AppButton {
        Layout.fillWidth: true
        Layout.topMargin: 8
        text: qsTr("Analyse zurücksetzen")
        onClicked: {
            AnalysisSettings.reset();
            GameAnalysis.followsBoard = false;
            BestMove.shown = true;
            GameAnalysis.level = GameAnalysis.Normal;
        }
    }
}
