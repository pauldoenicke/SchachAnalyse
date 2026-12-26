// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Layouts

// Starts the analysis, shows how far it is, and explains why it has stopped.
ColumnLayout {
    id: root

    required property Commands commands
    readonly property bool idle: GameAnalysis.state === GameAnalysis.Idle
    readonly property bool failed: GameAnalysis.errorText
    // There is something to start or to wait for. A single position needs no progress.
    readonly property bool needed: failed || (idle ? GameAnalysis.positionCount > 1 || !GameAnalysis.followsBoard
                                                   : GameAnalysis.state !== GameAnalysis.Finished)

    spacing: 8

    AppButton {
        Layout.fillWidth: true
        // For a single position, trying again is the same.
        visible: root.idle && enabled
        primary: true
        action: root.commands.analyze
    }
    AppText {
        Layout.fillWidth: true
        visible: root.failed
        text: GameAnalysis.errorText
        color: Theme.warning
        font.pixelSize: Theme.px(14)
        Accessible.role: Accessible.AlertMessage
        Accessible.name: text
    }
    AppButton {
        Layout.fillWidth: true
        visible: root.failed && GameAnalysis.possible
        text: qsTr("Erneut versuchen")
        onClicked: GameAnalysis.retry()
    }
    RowLayout {
        visible: [GameAnalysis.Running, GameAnalysis.Paused].includes(GameAnalysis.state)
        spacing: 10

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 5

            AppText {
                Layout.fillWidth: true
                text: GameAnalysis.download >= 0 ? qsTr("Stockfish wird geladen, %1 %").arg(Math.floor(GameAnalysis.download * 100))
                    : GameAnalysis.state === GameAnalysis.Paused
                        ? qsTr("Angehalten bei %1 von %2").arg(GameAnalysis.evaluatedCount).arg(GameAnalysis.positionCount)
                        : qsTr("%1 von %2 Stellungen").arg(GameAnalysis.evaluatedCount).arg(GameAnalysis.positionCount)
                font.pixelSize: Theme.px(14)
                font.weight: Font.DemiBold
                wrapMode: Text.NoWrap
                fontSizeMode: Text.HorizontalFit
                minimumPixelSize: 11
            }
            ProgressLine {
                Layout.fillWidth: true
                value: GameAnalysis.download >= 0 ? GameAnalysis.download : GameAnalysis.progress
                Accessible.name: qsTr("Fortschritt der Analyse")
            }
        }
        IconButton {
            action: root.commands.analyze
        }
    }
}
