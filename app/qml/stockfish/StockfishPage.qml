// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts

// Versions of Stockfish on this device, and the search for newer ones
ScrollPage {
    id: root

    required property Commands commands
    // A question is open, which has to be answered first.
    readonly property bool asking: installation.visible || removal.visible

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

    title: qsTr("Stockfish-Versionen")
    canGoBack: true
    backText: qsTr("Zurück zu den Einstellungen")
    // Another window may have added or removed a version.
    Component.onCompleted: StockfishVersions.refresh()

    DailyCheckQuestion {
        Layout.fillWidth: true
        visible: StockfishVersions.asksForChecks
    }
    UpdateStatus {
        Layout.fillWidth: true
        onInstallRequested: installation.open()
    }
    SwitchRow {
        Layout.fillWidth: true
        visible: !StockfishVersions.asksForChecks
        text: qsTr("Täglich nach neuen Versionen suchen")
        checked: StockfishVersions.checksDaily
        onToggled: StockfishVersions.checksDaily = checked
    }

    Heading { text: qsTr("Auf diesem Gerät") }
    Repeater {
        model: StockfishVersions.versions

        InstalledVersion {
            id: installed

            Layout.fillWidth: true
            onRemovalRequested: {
                removal.engine = modelData.id;
                removal.version = modelData.version;
                removal.open();
            }
        }
    }
    Hint {
        text: qsTr("Jede Version bewertet Züge etwas anders. Klassen und Genauigkeit einer Partie können sich nach einem Wechsel "
                   + "unterscheiden.")
    }
    Hint {
        visible: GameAnalysis.outdated
        text: qsTr("Die bisherigen Ergebnisse bleiben, bis du die Partie neu analysierst.")
    }
    StartAgainButton {
        Layout.fillWidth: true
        commands: root.commands
    }

    StockfishQuestion {
        id: installation

        title: qsTr("Stockfish %1 laden?").arg(StockfishVersions.offered)
        text: qsTr("Die Datei ist %1 groß und kommt von den Entwicklern von Stockfish auf GitHub.").arg(StockfishVersions.offeredSize)
        note: qsTr("SchachAnalyse prüft sie, lässt sie zur Probe rechnen und verwendet dann diese Version. Klassen und Genauigkeit können "
                   + "danach abweichen. Eine laufende Analyse beginnt von vorn.")
        linkText: qsTr("Neuerungen ansehen")
        link: StockfishVersions.offeredNews
        confirmText: qsTr("Laden")
        onConfirmed: StockfishVersions.install()
    }
    StockfishQuestion {
        id: removal

        property string engine
        property string version

        title: qsTr("Stockfish %1 entfernen?").arg(version)
        text: qsTr("Das Programm wird von diesem Gerät gelöscht. SchachAnalyse kann nur die jeweils neueste Version wieder laden.")
        confirmText: qsTr("Entfernen")
        onConfirmed: StockfishVersions.remove(engine)
    }
}
